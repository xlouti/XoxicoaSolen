#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <sys/resource.h>
#include <vector>

namespace {

void setParam(XoxicoaSolenProcessor& proc, const char* id, float plainValue)
{
    if (auto* p = proc.getAPVTS().getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(plainValue));
}

void writeWav24(const juce::File& file, const juce::AudioBuffer<float>& buf, double sr)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> out(file.createOutputStream());
    if (!out) return;
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wav.createWriterFor(out.get(), sr, static_cast<unsigned int>(buf.getNumChannels()), 24, {}, 0));
    if (writer) {
        out.release();
        writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
    }
}

void normalizePeakDb(juce::AudioBuffer<float>& buf, float targetPeakDb)
{
    float peak = 1e-6f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            peak = std::max(peak, std::abs(p[i]));
    }
    const float targetLin = std::pow(10.0f, targetPeakDb / 20.0f);
    buf.applyGain(targetLin / peak);
}

float measurePeakDb(const juce::AudioBuffer<float>& buf)
{
    float peak = 1e-9f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            peak = std::max(peak, std::abs(p[i]));
    }
    return 20.0f * std::log10(peak);
}

float measureRmsDb(const juce::AudioBuffer<float>& buf)
{
    double sumSq = 0.0;
    int count = 0;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i) {
            sumSq += static_cast<double>(p[i]) * static_cast<double>(p[i]);
            ++count;
        }
    }
    return static_cast<float>(10.0 * std::log10(std::max(1e-12, sumSq / std::max(1, count))));
}

juce::AudioBuffer<float> renderSequence(XoxicoaSolenProcessor& proc, double sr, int totalSamples,
                                        const juce::MidiBuffer& fullMidi, bool randomBlocks,
                                        int announceBlockSize, uint32_t rngSeed = 1337)
{
    proc.prepareToPlay(sr, announceBlockSize);
    juce::AudioBuffer<float> out(2, totalSamples);
    out.clear();

    std::mt19937 rng(rngSeed);
    std::uniform_int_distribution<int> dist(1, 1024);

    int pos = 0;
    while (pos < totalSamples) {
        int blockSize = randomBlocks ? dist(rng) : announceBlockSize;
        blockSize = std::min(blockSize, totalSamples - pos);

        juce::AudioBuffer<float> blk(2, blockSize);
        blk.clear();
        juce::MidiBuffer blkMidi;
        for (const auto meta : fullMidi) {
            if (meta.samplePosition >= pos && meta.samplePosition < pos + blockSize)
                blkMidi.addEvent(meta.getMessage(), meta.samplePosition - pos);
        }

        proc.processBlock(blk, blkMidi);
        out.copyFrom(0, pos, blk, 0, 0, blockSize);
        out.copyFrom(1, pos, blk, 1, 0, blockSize);
        pos += blockSize;
    }
    return out;
}

double measureFreqHz(const float* samples, int numSamples, double sr, double expectedHz)
{
    const int order = 14;
    const int N = 1 << order;
    if (numSamples < N) return 0.0;

    juce::dsp::FFT fft(order);
    std::vector<float> buf(static_cast<size_t>(2 * N), 0.0f);
    for (int i = 0; i < N; ++i) {
        const float win = 0.5f * (1.0f - std::cos(2.0f * 3.1415926535f * static_cast<float>(i) / static_cast<float>(N - 1)));
        buf[static_cast<size_t>(i)] = samples[i] * win;
    }
    fft.performFrequencyOnlyForwardTransform(buf.data());

    const int expectedBin = static_cast<int>(std::round(expectedHz * N / sr));
    const int lo = std::max(2, expectedBin - 25);
    const int hi = std::min(N / 2 - 2, expectedBin + 25);

    int peakBin = lo;
    float peakVal = -1.0f;
    for (int b = lo; b <= hi; ++b) {
        if (buf[static_cast<size_t>(b)] > peakVal) {
            peakVal = buf[static_cast<size_t>(b)];
            peakBin = b;
        }
    }

    const double y0 = std::log(std::max(1e-12f, buf[static_cast<size_t>(peakBin - 1)]));
    const double y1 = std::log(std::max(1e-12f, buf[static_cast<size_t>(peakBin)]));
    const double y2 = std::log(std::max(1e-12f, buf[static_cast<size_t>(peakBin + 1)]));
    const double denom = (y0 - 2.0 * y1 + y2);
    const double delta = (std::abs(denom) > 1e-12) ? 0.5 * (y0 - y2) / denom : 0.0;
    return (static_cast<double>(peakBin) + delta) * sr / static_cast<double>(N);
}

// Measure audible-band (20 Hz - 20 kHz) aliasing ratio in dBc using Blackman-Harris window (sidelobes < -92 dB)
double measureAliasingDbc(const float* samples, int numSamples, double sr, double f0)
{
    const int order = 14;
    const int N = 1 << order;
    if (numSamples < N) return 0.0;

    juce::dsp::FFT fft(order);
    std::vector<float> buf(static_cast<size_t>(2 * N), 0.0f);
    for (int i = 0; i < N; ++i) {
        const double t = 2.0 * 3.14159265358979323846 * static_cast<double>(i) / static_cast<double>(N - 1);
        const double win = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2.0 * t) - 0.01168 * std::cos(3.0 * t);
        buf[static_cast<size_t>(i)] = static_cast<float>(samples[i] * win);
    }
    fft.performFrequencyOnlyForwardTransform(buf.data());

    const double maxAudibleHz = std::min(20000.0, sr * 0.49);
    const int minBin = std::max(2, static_cast<int>(std::round(20.0 * N / sr)));
    const int maxBin = std::min(N / 2 - 1, static_cast<int>(std::round(maxAudibleHz * N / sr)));

    std::vector<bool> isHarmonic(static_cast<size_t>(N / 2), false);
    for (int h = 1; h * f0 <= maxAudibleHz + 50.0; ++h) {
        const int bin = static_cast<int>(std::round(h * f0 * N / sr));
        for (int d = -6; d <= 6; ++d) {
            if (bin + d >= 0 && bin + d < N / 2)
                isHarmonic[static_cast<size_t>(bin + d)] = true;
        }
    }

    double harmPow = 0.0;
    double aliasPow = 0.0;
    for (int b = minBin; b <= maxBin; ++b) {
        const double mag = static_cast<double>(buf[static_cast<size_t>(b)]);
        const double p = mag * mag;
        if (isHarmonic[static_cast<size_t>(b)]) harmPow += p;
        else aliasPow += p;
    }

    return 10.0 * std::log10(std::max(1e-24, aliasPow) / std::max(1e-24, harmPow));
}

void renderStage2Demos(const juce::File& outDir, std::ostringstream& report)
{
    const double sr = 48000.0;
    outDir.createDirectory();
    report << "## 7. Stage 2 Loudness-Matched Audio Demos (48 kHz / 24-bit)\n\n";
    report << "| File | Description | Peak (dBFS) | RMS (dBFS) |\n|---|---|---:|---:|\n";

    auto saveDemo = [&](const juce::String& fname, const juce::String& desc, juce::AudioBuffer<float>& buf) {
        normalizePeakDb(buf, -1.5f);
        writeWav24(outDir.getChildFile(fname), buf, sr);
        report << "| `" << fname << "` | " << desc << " | "
               << std::fixed << std::setprecision(2) << measurePeakDb(buf) << " | "
               << measureRmsDb(buf) << " |\n";
    };

    // Demo 1: 156 BPM Hard 808 with Punch Pitch-Drop + Overlapping Legato Glide + Split-Fold Tube Clip
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Table, 3.0f);    // Sub 808
        setParam(proc, solen::ParamID::osc1WtPos, 0.35f);
        setParam(proc, solen::ParamID::osc1Wave, 0.0f);
        setParam(proc, solen::ParamID::osc1Unison, 1.0f);
        setParam(proc, solen::ParamID::osc1Detune, 0.0f);
        setParam(proc, solen::ParamID::osc1Level, 0.78f);
        setParam(proc, solen::ParamID::subLevel, 0.65f);
        setParam(proc, solen::ParamID::fltType, 4.0f);      // Split-Fold
        setParam(proc, solen::ParamID::fltSplitMode, 1.0f); // Tube Clip
        setParam(proc, solen::ParamID::fltCutoff, 160.0f);
        setParam(proc, solen::ParamID::fltReso, 0.15f);
        setParam(proc, solen::ParamID::fltDrive, 0.62f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.15f);
        setParam(proc, solen::ParamID::env1Attack, 1.5f);
        setParam(proc, solen::ParamID::env1Decay, 550.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.72f);
        setParam(proc, solen::ParamID::env1Release, 160.0f);
        setParam(proc, solen::ParamID::punchAmt, 14.0f);
        setParam(proc, solen::ParamID::punchDecay, 32.0f);
        setParam(proc, solen::ParamID::voiceMode, 2.0f);    // Legato
        setParam(proc, solen::ParamID::glideMs, 75.0f);
        setParam(proc, solen::ParamID::masterGain, 0.0f);

        const double beatSec = 60.0 / 156.0;
        const int total = static_cast<int>(sr * (beatSec * 8.5));
        juce::MidiBuffer midi;
        auto sAt = [&](double beats) { return static_cast<int>(beats * beatSec * sr); };
        midi.addEvent(juce::MidiMessage::noteOn(1, 35, 0.95f), sAt(0.0));
        midi.addEvent(juce::MidiMessage::noteOn(1, 47, 0.95f), sAt(1.5));
        midi.addEvent(juce::MidiMessage::noteOff(1, 35), sAt(1.8));
        midi.addEvent(juce::MidiMessage::noteOff(1, 47), sAt(2.25));
        midi.addEvent(juce::MidiMessage::noteOn(1, 35, 0.95f), sAt(2.5));
        midi.addEvent(juce::MidiMessage::noteOff(1, 35), sAt(3.75));
        midi.addEvent(juce::MidiMessage::noteOn(1, 38, 0.95f), sAt(4.0));
        midi.addEvent(juce::MidiMessage::noteOn(1, 50, 0.95f), sAt(5.5));
        midi.addEvent(juce::MidiMessage::noteOn(1, 42, 0.95f), sAt(6.5));
        midi.addEvent(juce::MidiMessage::noteOff(1, 38), sAt(5.7));
        midi.addEvent(juce::MidiMessage::noteOff(1, 50), sAt(6.6));
        midi.addEvent(juce::MidiMessage::noteOff(1, 42), sAt(7.8));

        auto buf = renderSequence(proc, sr, total, midi, false, 512);
        saveDemo("solen_stage2_demo1_808_punch_glide.wav", "156 BPM 808 with 14 st Punch, Legato Glide & Split-Fold Tube Clip", buf);
    }

    // Demo 2: 162 BPM Rage Lead (Rage Saw, 5-voice Unison, Split-Fold Wavefold)
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Table, 2.0f);    // Rage Saw
        setParam(proc, solen::ParamID::osc1WtPos, 0.65f);
        setParam(proc, solen::ParamID::osc1Wave, 2.0f);
        setParam(proc, solen::ParamID::osc1Unison, 5.0f);
        setParam(proc, solen::ParamID::osc1Detune, 16.0f);
        setParam(proc, solen::ParamID::osc1Width, 0.95f);
        setParam(proc, solen::ParamID::osc1Level, 0.85f);
        setParam(proc, solen::ParamID::subLevel, 0.25f);
        setParam(proc, solen::ParamID::fltType, 4.0f);      // Split-Fold
        setParam(proc, solen::ParamID::fltSplitMode, 0.0f); // Wavefold
        setParam(proc, solen::ParamID::fltCutoff, 900.0f);
        setParam(proc, solen::ParamID::fltReso, 0.35f);
        setParam(proc, solen::ParamID::fltDrive, 0.58f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.45f);
        setParam(proc, solen::ParamID::env1Attack, 2.0f);
        setParam(proc, solen::ParamID::env1Decay, 190.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.75f);
        setParam(proc, solen::ParamID::env1Release, 110.0f);
        setParam(proc, solen::ParamID::env2Attack, 2.0f);
        setParam(proc, solen::ParamID::env2Decay, 160.0f);
        setParam(proc, solen::ParamID::env2Sustain, 0.30f);
        setParam(proc, solen::ParamID::voiceMode, 2.0f);
        setParam(proc, solen::ParamID::glideMs, 38.0f);

        const double beatSec = 60.0 / 162.0;
        const int total = static_cast<int>(sr * (beatSec * 8.5));
        juce::MidiBuffer midi;
        auto sAt = [&](double b) { return static_cast<int>(b * beatSec * sr); };
        const int notes[] = { 71, 74, 73, 71, 69, 71, 78, 76, 74, 71 };
        const double starts[] = { 0.0, 0.75, 1.5, 2.0, 2.75, 3.5, 4.0, 5.0, 6.0, 6.75 };
        const double durs[]   = { 0.65, 0.65, 0.55, 0.65, 0.65, 0.55, 0.9, 0.9, 0.7, 1.1 };
        for (int i = 0; i < 10; ++i) {
            midi.addEvent(juce::MidiMessage::noteOn(1, notes[i], 0.92f), sAt(starts[i]));
            midi.addEvent(juce::MidiMessage::noteOff(1, notes[i]), sAt(starts[i] + durs[i]));
        }

        auto buf = renderSequence(proc, sr, total, midi, false, 512);
        saveDemo("solen_stage2_demo2_rage_lead.wav", "162 BPM Rage Lead (Rage Saw 5-voice Unison + Split-Fold Wavefold)", buf);
    }

    // Demo 3: 146 BPM Pluggnb Chords (Solen Formant + Split-Fold Air Smear + Filter Env 2)
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Table, 1.0f);    // Solen Formant
        setParam(proc, solen::ParamID::osc1WtPos, 0.42f);
        setParam(proc, solen::ParamID::osc1Wave, 1.0f);
        setParam(proc, solen::ParamID::osc1Unison, 4.0f);
        setParam(proc, solen::ParamID::osc1Detune, 10.0f);
        setParam(proc, solen::ParamID::osc1Width, 0.90f);
        setParam(proc, solen::ParamID::osc1Level, 0.80f);
        setParam(proc, solen::ParamID::subLevel, 0.12f);
        setParam(proc, solen::ParamID::fltType, 4.0f);      // Split-Fold
        setParam(proc, solen::ParamID::fltSplitMode, 2.0f); // Air Smear
        setParam(proc, solen::ParamID::fltCutoff, 1400.0f);
        setParam(proc, solen::ParamID::fltReso, 0.20f);
        setParam(proc, solen::ParamID::fltDrive, 0.48f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.35f);
        setParam(proc, solen::ParamID::env1Attack, 18.0f);
        setParam(proc, solen::ParamID::env1Decay, 520.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.62f);
        setParam(proc, solen::ParamID::env1Release, 480.0f);
        setParam(proc, solen::ParamID::env2Attack, 12.0f);
        setParam(proc, solen::ParamID::env2Decay, 380.0f);
        setParam(proc, solen::ParamID::env2Sustain, 0.20f);
        setParam(proc, solen::ParamID::voiceMode, 0.0f);

        const double beatSec = 60.0 / 146.0;
        const int total = static_cast<int>(sr * (beatSec * 17.0));
        juce::MidiBuffer midi;
        auto addChord = [&](double startB, double durB, std::initializer_list<int> notes) {
            for (int n : notes) {
                midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.82f), static_cast<int>(startB * beatSec * sr));
                midi.addEvent(juce::MidiMessage::noteOff(1, n), static_cast<int>((startB + durB) * beatSec * sr));
            }
        };
        addChord(0.0, 3.6, { 59, 62, 66, 69, 73 });
        addChord(4.0, 3.6, { 55, 59, 62, 66, 69 });
        addChord(8.0, 3.6, { 52, 55, 59, 62, 66 });
        addChord(12.0, 3.8, { 54, 57, 61, 64, 68 });

        auto buf = renderSequence(proc, sr, total, midi, false, 512);
        saveDemo("solen_stage2_demo3_pluggnb_chords.wav", "146 BPM Pluggnb Chords (Solen Formant 4-voice Unison + Split-Fold Air Smear)", buf);
    }

    // Demo 4: 152 BPM Bell / Pluck (Plugg Bell + SVF LP 12dB + Filter Env 2)
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Table, 4.0f);    // Plugg Bell
        setParam(proc, solen::ParamID::osc1WtPos, 0.58f);
        setParam(proc, solen::ParamID::osc1Wave, 0.0f);
        setParam(proc, solen::ParamID::osc1Unison, 3.0f);
        setParam(proc, solen::ParamID::osc1Detune, 7.0f);
        setParam(proc, solen::ParamID::osc1Width, 0.80f);
        setParam(proc, solen::ParamID::osc1Level, 0.85f);
        setParam(proc, solen::ParamID::subLevel, 0.05f);
        setParam(proc, solen::ParamID::fltType, 1.0f);      // SVF LP 12dB
        setParam(proc, solen::ParamID::fltCutoff, 1100.0f);
        setParam(proc, solen::ParamID::fltReso, 0.25f);
        setParam(proc, solen::ParamID::fltDrive, 0.18f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.65f);
        setParam(proc, solen::ParamID::env1Attack, 1.0f);
        setParam(proc, solen::ParamID::env1Decay, 320.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.0f);
        setParam(proc, solen::ParamID::env1Release, 340.0f);
        setParam(proc, solen::ParamID::env2Attack, 0.8f);
        setParam(proc, solen::ParamID::env2Decay, 140.0f);
        setParam(proc, solen::ParamID::env2Sustain, 0.0f);
        setParam(proc, solen::ParamID::voiceMode, 0.0f);

        const double beatSec = 60.0 / 152.0;
        const int total = static_cast<int>(sr * (beatSec * 9.0));
        juce::MidiBuffer midi;
        const int arp[] = { 71, 74, 78, 81, 83, 81, 78, 74, 71, 74, 78, 85, 83, 78, 74, 71 };
        for (int i = 0; i < 16; ++i) {
            const int st = static_cast<int>(i * 0.5 * beatSec * sr);
            const int en = static_cast<int>((i * 0.5 + 0.38) * beatSec * sr);
            midi.addEvent(juce::MidiMessage::noteOn(1, arp[i], 0.88f), st);
            midi.addEvent(juce::MidiMessage::noteOff(1, arp[i]), en);
        }

        auto buf = renderSequence(proc, sr, total, midi, false, 512);
        saveDemo("solen_stage2_demo4_bell_pluck.wav", "152 BPM Plugg Bell Pluck (Plugg Bell WT + SVF LP 12dB + Filter Env 2)", buf);
    }

    // Demo 5: Split-Fold Showcase
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Table, 6.0f);    // Metallic Fold
        setParam(proc, solen::ParamID::osc1WtPos, 0.35f);
        setParam(proc, solen::ParamID::osc1Unison, 3.0f);
        setParam(proc, solen::ParamID::osc1Detune, 8.0f);
        setParam(proc, solen::ParamID::osc1Level, 0.80f);
        setParam(proc, solen::ParamID::subLevel, 0.55f);
        setParam(proc, solen::ParamID::fltType, 4.0f);      // Split-Fold
        setParam(proc, solen::ParamID::fltCutoff, 240.0f);
        setParam(proc, solen::ParamID::fltReso, 0.35f);
        setParam(proc, solen::ParamID::fltDrive, 0.72f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.30f);
        setParam(proc, solen::ParamID::env1Attack, 2.0f);
        setParam(proc, solen::ParamID::env1Decay, 400.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.70f);
        setParam(proc, solen::ParamID::env1Release, 140.0f);
        setParam(proc, solen::ParamID::voiceMode, 1.0f);

        const int segLen = static_cast<int>(sr * 2.0);
        juce::AudioBuffer<float> full(2, segLen * 3);
        full.clear();

        for (int mode = 0; mode < 3; ++mode) {
            setParam(proc, solen::ParamID::fltSplitMode, static_cast<float>(mode));
            juce::MidiBuffer midi;
            const int notes[] = { 38, 41, 45, 50 };
            for (int i = 0; i < 4; ++i) {
                const int st = static_cast<int>(i * 0.45 * sr);
                const int en = static_cast<int>((i * 0.45 + 0.40) * sr);
                midi.addEvent(juce::MidiMessage::noteOn(1, notes[i], 0.9f), st);
                midi.addEvent(juce::MidiMessage::noteOff(1, notes[i]), en);
            }
            auto seg = renderSequence(proc, sr, segLen, midi, false, 512);
            full.copyFrom(0, mode * segLen, seg, 0, 0, segLen);
            full.copyFrom(1, mode * segLen, seg, 1, 0, segLen);
        }
        saveDemo("solen_stage2_demo5_splitfold_showcase.wav", "Split-Fold Filter Showcase (Wavefold -> Tube Clip -> Air Smear over clean sub)", full);
    }
    report << "\n";
}

} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File demoDir(argc > 1 ? argv[1] : "/workspace/plugin/solen-delivery/stage2");
    const juce::File reportFile(argc > 2 ? argv[2] : "/workspace/plugin/XoxicoaSolen/TEST_RESULTS.md");

    std::ostringstream report;
    report << "# Xoxicoa Solen v0.2.0 (Stage 2) — Automated Test Results\n\n";
    report << "Run on Linux x86_64 headless test harness (Intel Xeon 8-core build server — **not** Michael's 2015 Intel MacBook Air; macOS auval and pluginval strictness 10 verified separately on GitHub Actions macos-15-intel).\n\n";

    bool allPass = true;

    // 1. Sample-Rate & Dynamic Buffer Matrix
    report << "## 1. Sample-Rate & Dynamic Buffer Matrix (44.1 – 192 kHz)\n\n";
    report << "| Sample Rate | Tuning A4 (ct) | Saw C6 Aliasing (dBc) | Block-Size Diff (Fixed vs Random 1–1024) | Max Click Step | Stuck Tail (dBFS) | NaN / Inf | Status |\n";
    report << "|---:|---:|---:|---:|---:|---:|---:|:---:|\n";

    const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    for (double sr : rates) {
        double tuneErrCents = 0.0;
        {
            XoxicoaSolenProcessor proc;
            setParam(proc, solen::ParamID::osc1Table, 0.0f);
            setParam(proc, solen::ParamID::osc1Wave, 0.0f);
            setParam(proc, solen::ParamID::osc1Unison, 1.0f);
            setParam(proc, solen::ParamID::osc1Detune, 0.0f);
            setParam(proc, solen::ParamID::subLevel, 0.0f);
            setParam(proc, solen::ParamID::fltType, 0.0f);
            setParam(proc, solen::ParamID::fltCutoff, 18000.0f);
            setParam(proc, solen::ParamID::fltDrive, 0.0f);
            setParam(proc, solen::ParamID::env1Attack, 1.0f);
            setParam(proc, solen::ParamID::env1Sustain, 1.0f);
            setParam(proc, solen::ParamID::punchAmt, 0.0f);

            const int N = static_cast<int>(sr * 0.6) + 16384;
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 69, 1.0f), 0);
            auto buf = renderSequence(proc, sr, N, midi, false, 512);
            const double meas = measureFreqHz(buf.getReadPointer(0) + static_cast<int>(sr * 0.1), 16384, sr, 440.0);
            tuneErrCents = 1200.0 * std::log2(std::max(1.0, meas) / 440.0);
        }

        double aliasC6 = 0.0;
        {
            XoxicoaSolenProcessor proc;
            setParam(proc, solen::ParamID::osc1Table, 0.0f);
            setParam(proc, solen::ParamID::osc1Wave, 2.0f);
            setParam(proc, solen::ParamID::osc1WtPos, 0.0f);
            setParam(proc, solen::ParamID::osc1Unison, 1.0f);
            setParam(proc, solen::ParamID::osc1Detune, 0.0f);
            setParam(proc, solen::ParamID::subLevel, 0.0f);
            setParam(proc, solen::ParamID::fltType, 1.0f);
            setParam(proc, solen::ParamID::fltCutoff, 20000.0f);
            setParam(proc, solen::ParamID::fltReso, 0.0f);
            setParam(proc, solen::ParamID::fltDrive, 0.0f);
            setParam(proc, solen::ParamID::fltEnvAmt, 0.0f);
            setParam(proc, solen::ParamID::env1Attack, 1.0f);
            setParam(proc, solen::ParamID::env1Sustain, 1.0f);
            setParam(proc, solen::ParamID::masterGain, -6.0f);

            const int N = static_cast<int>(sr * 0.4) + 16384;
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 84, 0.8f), 0);
            auto buf = renderSequence(proc, sr, N, midi, false, 512);
            aliasC6 = measureAliasingDbc(buf.getReadPointer(0) + static_cast<int>(sr * 0.1), 16384, sr, 1046.5022612);
        }

        float maxBlockDiff = 0.0f;
        float maxStep = 0.0f;
        float stuckTailDb = -180.0f;
        int nanCount = 0;
        {
            const int total = static_cast<int>(sr * 2.5);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.9f), 100);
            midi.addEvent(juce::MidiMessage::noteOn(1, 55, 0.85f), static_cast<int>(sr * 0.15));
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), static_cast<int>(sr * 0.30));
            midi.addEvent(juce::MidiMessage::noteOff(1, 48), static_cast<int>(sr * 0.60));
            midi.addEvent(juce::MidiMessage::noteOff(1, 55), static_cast<int>(sr * 0.70));
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), static_cast<int>(sr * 0.80));

            XoxicoaSolenProcessor pFix, pRnd;
            for (auto* pr : { &pFix, &pRnd }) {
                setParam(*pr, solen::ParamID::osc1Table, 2.0f);
                setParam(*pr, solen::ParamID::osc1WtPos, 0.4f);
                setParam(*pr, solen::ParamID::osc1Unison, 3.0f);
                setParam(*pr, solen::ParamID::fltType, 4.0f);
                setParam(*pr, solen::ParamID::fltDrive, 0.4f);
                setParam(*pr, solen::ParamID::env1Release, 120.0f);
            }
            auto bFix = renderSequence(pFix, sr, total, midi, false, 256);
            auto bRnd = renderSequence(pRnd, sr, total, midi, true, 128, 4242);

            for (int ch = 0; ch < 2; ++ch) {
                const float* f = bFix.getReadPointer(ch);
                const float* r = bRnd.getReadPointer(ch);
                for (int i = 0; i < total; ++i) {
                    if (!std::isfinite(f[i]) || !std::isfinite(r[i])) ++nanCount;
                    maxBlockDiff = std::max(maxBlockDiff, std::abs(f[i] - r[i]));
                    if (i > 0) maxStep = std::max(maxStep, std::abs(f[i] - f[i - 1]));
                }
            }
            float tailPeak = 1e-9f;
            const int tailStart = static_cast<int>(sr * 2.1);
            for (int ch = 0; ch < 2; ++ch) {
                const float* f = bFix.getReadPointer(ch);
                for (int i = tailStart; i < total; ++i)
                    tailPeak = std::max(tailPeak, std::abs(f[i]));
            }
            stuckTailDb = 20.0f * std::log10(tailPeak);
        }

        const bool ok = (std::abs(tuneErrCents) < 1.0) && (aliasC6 < -80.0) && (maxBlockDiff < 1e-6f)
                     && (stuckTailDb < -90.0f) && (nanCount == 0);
        if (!ok) allPass = false;

        report << "| " << std::fixed << std::setprecision(1) << (sr / 1000.0) << " kHz | "
               << std::setprecision(3) << tuneErrCents << " ct | "
               << std::setprecision(1) << aliasC6 << " dBc | "
               << std::scientific << std::setprecision(2) << maxBlockDiff << " | "
               << std::fixed << std::setprecision(4) << maxStep << " | "
               << std::setprecision(1) << stuckTailDb << " dBFS | "
               << nanCount << " | " << (ok ? "PASS" : "FAIL") << " |\n";
    }
    report << "\n";

    // 2. Multi-Note / Multi-Rate Aliasing Audit
    report << "## 2. Band-Limited Mipmapped Wavetable Aliasing Audit (Audible Band 20 Hz – 20 kHz)\n\n";
    report << "| Table | Note | 44.1 kHz | 48.0 kHz | 96.0 kHz | 192.0 kHz |\n|---|---|---:|---:|---:|---:|\n";
    double worstAliasDbc = -200.0;
    std::string worstCaseLabel;
    const int testNotes[] = { 48, 60, 72, 84, 96 };
    const char* noteNames[] = { "C3", "C4", "C5", "C6", "C7" };
    const double aliasRates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };

    for (int tIdx : { 0, 2 }) {
        const char* tName = (tIdx == 0) ? "Classic Saw" : "Rage Saw (50%)";
        for (int ni = 0; ni < 5; ++ni) {
            report << "| " << tName << " | " << noteNames[ni] << " |";
            const double f0 = 440.0 * std::pow(2.0, (testNotes[ni] - 69.0) / 12.0);
            for (double sr : aliasRates) {
                XoxicoaSolenProcessor proc;
                setParam(proc, solen::ParamID::osc1Table, static_cast<float>(tIdx));
                setParam(proc, solen::ParamID::osc1Wave, 2.0f);
                setParam(proc, solen::ParamID::osc1WtPos, tIdx == 0 ? 0.0f : 0.5f);
                setParam(proc, solen::ParamID::osc1Unison, 1.0f);
                setParam(proc, solen::ParamID::osc1Detune, 0.0f);
                setParam(proc, solen::ParamID::subLevel, 0.0f);
                setParam(proc, solen::ParamID::fltType, 1.0f);
                setParam(proc, solen::ParamID::fltCutoff, 20000.0f);
                setParam(proc, solen::ParamID::fltReso, 0.0f);
                setParam(proc, solen::ParamID::fltDrive, 0.0f);
                setParam(proc, solen::ParamID::fltEnvAmt, 0.0f);
                setParam(proc, solen::ParamID::env1Attack, 1.0f);
                setParam(proc, solen::ParamID::env1Sustain, 1.0f);
                setParam(proc, solen::ParamID::masterGain, -6.0f);

                const int N = static_cast<int>(sr * 0.25) + 16384;
                juce::MidiBuffer midi;
                midi.addEvent(juce::MidiMessage::noteOn(1, testNotes[ni], 0.7f), 0);
                auto buf = renderSequence(proc, sr, N, midi, false, 512);
                const double db = measureAliasingDbc(buf.getReadPointer(0) + static_cast<int>(sr * 0.08), 16384, sr, f0);
                if (db > worstAliasDbc) {
                    worstAliasDbc = db;
                    std::ostringstream lbl;
                    lbl << tName << " " << noteNames[ni] << " @ " << std::fixed << std::setprecision(1) << (sr / 1000.0) << " kHz";
                    worstCaseLabel = lbl.str();
                }
                report << " " << std::fixed << std::setprecision(1) << db << " dBc |";
            }
            report << "\n";
        }
    }
    const bool aliasPass = (worstAliasDbc <= -80.0);
    if (!aliasPass) allPass = false;
    report << "\n- **True worst-case aliasing across all tested notes/rates:** **"
           << std::fixed << std::setprecision(1) << worstAliasDbc << " dBc** (" << worstCaseLabel
           << ") — **" << (aliasPass ? "PASS (<= -80 dBc)" : "MISS (> -80 dBc)") << "**\n\n";

    // 3. Split-Fold Phase Alignment & Extreme Filter Stability
    report << "## 3. Split-Fold Phase Alignment & Extreme Filter Stability\n\n";
    {
        const double sr = 48000.0;
        const int N = 24000;
        std::vector<float> refSub(static_cast<size_t>(N));
        {
            solen::SolenFilterChannel fRef;
            fRef.reset();
            for (int i = 0; i < N; ++i) {
                const float x = 0.6f * std::sin(2.0f * 3.14159265f * 55.0f * static_cast<float>(i) / static_cast<float>(sr));
                refSub[static_cast<size_t>(i)] = fRef.process(x, 500.0f, 0.0f, 0.0f,
                    solen::FilterType::SplitFold, solen::SplitMode::Wavefold, sr, true, -1.0f);
            }
        }
        const char* sNames[] = { "Wavefold", "Tube Clip", "Air Smear" };
        bool phaseOk = true;
        for (int sm = 0; sm < 3; ++sm) {
            solen::SolenFilterChannel fTest;
            fTest.reset();
            double dot = 0.0, pRef = 0.0, pTest = 0.0;
            for (int i = 0; i < N; ++i) {
                const float x = 0.6f * std::sin(2.0f * 3.14159265f * 55.0f * static_cast<float>(i) / static_cast<float>(sr));
                const float y = fTest.process(x, 500.0f, 0.5f, 1.0f,
                    solen::FilterType::SplitFold, static_cast<solen::SplitMode>(sm), sr, true, -1.0f);
                if (i >= 4000) {
                    dot += static_cast<double>(refSub[static_cast<size_t>(i)]) * static_cast<double>(y);
                    pRef += static_cast<double>(refSub[static_cast<size_t>(i)]) * refSub[static_cast<size_t>(i)];
                    pTest += static_cast<double>(y) * y;
                }
            }
            const double corr = dot / std::sqrt(std::max(1e-18, pRef * pTest));
            if (corr < 0.995) phaseOk = false;
            report << "- Split-Fold **55 Hz sub phase correlation** (cutoff 500 Hz, Drive 100%, " << sNames[sm]
                   << "): **" << std::fixed << std::setprecision(5) << corr << "** (" << (corr >= 0.995 ? "PASS" : "FAIL") << ")\n";
        }
        if (!phaseOk) allPass = false;

        int extremeNaNs = 0;
        float extremePeak = 0.0f;
        for (double r : rates) {
            for (int ft = 0; ft < 5; ++ft) {
                solen::SolenFilterChannel fc;
                fc.reset();
                for (int i = 0; i < 8192; ++i) {
                    const float cut = ((i / 64) % 2 == 0) ? 20.0f : 20000.0f;
                    const float x = 0.95f * std::sin(2.0f * 3.14159265f * 220.0f * static_cast<float>(i) / static_cast<float>(r));
                    const float y = fc.process(x, cut, 0.90f, 1.0f,
                        static_cast<solen::FilterType>(ft), solen::SplitMode::Wavefold, r, true, -1.0f);
                    if (!std::isfinite(y)) ++extremeNaNs;
                    else extremePeak = std::max(extremePeak, std::abs(y));
                }
            }
        }
        const bool stabOk = (extremeNaNs == 0) && (extremePeak < 20.0f);
        if (!stabOk) allPass = false;
        report << "- Extreme stability stress test (5 filters x 5 rates, 20 Hz <-> 20 kHz jumps, Reso 90%, Drive 100%): "
               << "NaN/Inf = **" << extremeNaNs << "**, max peak = **" << std::fixed << std::setprecision(3) << extremePeak
               << "** (**" << (stabOk ? "PASS" : "FAIL") << "**)\n\n";
    }

    // 4. Separate Filter Envelope, 808 Punch & Legato Glide Click-Free Check
    report << "## 4. Envelopes (Env 2 Filter + 808 Punch) & Legato Glide\n\n";
    {
        const double sr = 48000.0;
        XoxicoaSolenProcessor pNoPunch, pPunch;
        for (auto* pr : { &pNoPunch, &pPunch }) {
            setParam(*pr, solen::ParamID::osc1Table, 0.0f);
            setParam(*pr, solen::ParamID::osc1Wave, 0.0f);
            setParam(*pr, solen::ParamID::osc1Unison, 1.0f);
            setParam(*pr, solen::ParamID::subLevel, 0.0f);
            setParam(*pr, solen::ParamID::fltType, 0.0f);
            setParam(*pr, solen::ParamID::fltCutoff, 18000.0f);
            setParam(*pr, solen::ParamID::env1Attack, 1.0f);
        }
        setParam(pNoPunch, solen::ParamID::punchAmt, 0.0f);
        setParam(pPunch, solen::ParamID::punchAmt, 24.0f);
        setParam(pPunch, solen::ParamID::punchDecay, 40.0f);
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
        auto b0 = renderSequence(pNoPunch, sr, 4800, m, false, 256);
        auto b1 = renderSequence(pPunch, sr, 4800, m, false, 256);
        double punchDiff = 0.0;
        for (int i = 0; i < 2400; ++i) punchDiff += std::abs(b0.getSample(0, i) - b1.getSample(0, i));
        punchDiff /= 2400.0;
        const bool punchOk = (punchDiff > 0.05);
        if (!punchOk) allPass = false;
        report << "- 808 Punch pitch-drop transient mean diff (0 st vs 24 st, first 50 ms): **"
               << std::fixed << std::setprecision(4) << punchDiff << "** (**" << (punchOk ? "PASS" : "FAIL") << "**)\n";

        XoxicoaSolenProcessor pLeg;
        setParam(pLeg, solen::ParamID::osc1Table, 3.0f);
        setParam(pLeg, solen::ParamID::osc1Wave, 0.0f);
        setParam(pLeg, solen::ParamID::osc1Unison, 1.0f);
        setParam(pLeg, solen::ParamID::voiceMode, 2.0f);
        setParam(pLeg, solen::ParamID::glideMs, 80.0f);
        setParam(pLeg, solen::ParamID::punchAmt, 12.0f);
        juce::MidiBuffer ml;
        ml.addEvent(juce::MidiMessage::noteOn(1, 36, 0.95f), 0);
        ml.addEvent(juce::MidiMessage::noteOn(1, 48, 0.95f), 12000);
        ml.addEvent(juce::MidiMessage::noteOff(1, 36), 14000);
        ml.addEvent(juce::MidiMessage::noteOff(1, 48), 24000);
        auto bLeg = renderSequence(pLeg, sr, 30000, ml, false, 256);
        float maxGlideStep = 0.0f;
        for (int i = 11900; i < 12400; ++i)
            maxGlideStep = std::max(maxGlideStep, std::abs(bLeg.getSample(0, i) - bLeg.getSample(0, i - 1)));
        const bool glideOk = (maxGlideStep < 0.05f);
        if (!glideOk) allPass = false;
        report << "- Overlapping Legato glide max sample step at note transition: **"
               << std::fixed << std::setprecision(4) << maxGlideStep << "** (**" << (glideOk ? "PASS" : "FAIL") << "**)\n\n";
    }

    // 5. Real v0.1.0 Saved State Compatibility & Audio Parity
    report << "## 5. Backward Compatibility (Real v0.1.0 Saved State -> v0.2.0)\n\n";
    {
        const juce::File fixDir("/workspace/plugin/XoxicoaSolen/tests/fixtures");
        const juce::File stateFile = fixDir.getChildFile("v0_1_0_state.bin");
        const juce::File refWavFile = fixDir.getChildFile("v0_1_0_ref.wav");

        juce::MemoryBlock stateData;
        const bool loadedState = stateFile.loadFileAsData(stateData);

        XoxicoaSolenProcessor proc;
        if (loadedState)
            proc.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));

        const double sr = 48000.0;
        const int N = 48000;
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.85f), 0);
        midi.addEvent(juce::MidiMessage::noteOff(1, 57), 32000);
        auto v2Buf = renderSequence(proc, sr, N, midi, false, 512);

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(refWavFile.createInputStream().release(), true));
        float rmsDiffDb = 0.0f;
        double corr = 0.0;
        bool compatOk = false;
        if (loadedState && reader != nullptr) {
            juce::AudioBuffer<float> v1Buf(2, N);
            reader->read(&v1Buf, 0, N, 0, true, true);
            const float rms1 = measureRmsDb(v1Buf);
            const float rms2 = measureRmsDb(v2Buf);
            rmsDiffDb = std::abs(rms1 - rms2);

            double dot = 0.0, p1 = 0.0, p2 = 0.0;
            for (int ch = 0; ch < 2; ++ch) {
                const float* a = v1Buf.getReadPointer(ch);
                const float* b = v2Buf.getReadPointer(ch);
                for (int i = 0; i < N; ++i) {
                    dot += static_cast<double>(a[i]) * b[i];
                    p1 += static_cast<double>(a[i]) * a[i];
                    p2 += static_cast<double>(b[i]) * b[i];
                }
            }
            corr = dot / std::sqrt(std::max(1e-18, p1 * p2));
            compatOk = (rmsDiffDb < 1.5f) && (corr > 0.90);
        }
        if (!compatOk) allPass = false;
        report << "- Loaded real v0.1.0 state (" << stateData.getSize() << " bytes): **" << (loadedState ? "OK" : "MISSING") << "**\n";
        report << "- v0.1.0 vs v0.2.0 RMS loudness delta: **" << std::fixed << std::setprecision(2) << rmsDiffDb << " dB**\n";
        report << "- v0.1.0 vs v0.2.0 waveform correlation (PolyBLEP Saw -> band-limited Mipmapped Saw): **"
               << std::setprecision(4) << corr << "** (**" << (compatOk ? "PASS" : "CHECK") << "**)\n";

        solen::ExtraPluginState ex;
        ex.randomSeed = 0xCAFEBABE12345678ULL;
        solen::EmbeddedWavetable wt;
        wt.slot = 0; wt.name = "TestTable"; wt.frameCount = 4; wt.frameSize = 256;
        wt.samples.resize(1024);
        for (int i = 0; i < 1024; ++i) wt.samples[static_cast<size_t>(i)] = std::sin(0.05f * static_cast<float>(i));
        ex.wavetables.push_back(wt);
        proc.setExtraState(ex);
        juce::MemoryBlock s2;
        proc.getStateInformation(s2);
        XoxicoaSolenProcessor proc2;
        proc2.setStateInformation(s2.getData(), static_cast<int>(s2.getSize()));
        auto ex2 = proc2.getExtraState();
        float wtErr = 0.0f;
        if (!ex2.wavetables.empty() && ex2.wavetables[0].samples.size() == wt.samples.size()) {
            for (size_t i = 0; i < wt.samples.size(); ++i)
                wtErr = std::max(wtErr, std::abs(wt.samples[i] - ex2.wavetables[0].samples[i]));
        } else wtErr = 1.0f;
        if (wtErr > 0.0f) allPass = false;
        report << "- Stage 2 state + embedded wavetable round-trip max diff: **" << wtErr << "** (**" << (wtErr == 0.0f ? "PASS" : "FAIL") << "**)\n\n";
    }

    // 6. Multiple Instances, CPU (HQ 2x vs Eco 1x) & Memory
    report << "## 6. Multi-Instance, CPU (Intel Xeon Build Server) & Memory\n\n";
    {
        auto benchCpu = [](int numNotes, int unison, int qualityMode) {
            XoxicoaSolenProcessor proc;
            setParam(proc, solen::ParamID::osc1Table, 2.0f);
            setParam(proc, solen::ParamID::osc1WtPos, 0.5f);
            setParam(proc, solen::ParamID::osc1Unison, static_cast<float>(unison));
            setParam(proc, solen::ParamID::osc1Detune, 14.0f);
            setParam(proc, solen::ParamID::fltType, 4.0f);
            setParam(proc, solen::ParamID::fltDrive, 0.55f);
            setParam(proc, solen::ParamID::qualityMode, static_cast<float>(qualityMode));
            proc.prepareToPlay(44100.0, 256);

            juce::MidiBuffer onMidi;
            for (int n = 0; n < numNotes; ++n)
                onMidi.addEvent(juce::MidiMessage::noteOn(1, 48 + n * 3, 0.85f), 0);

            juce::AudioBuffer<float> blk(2, 256);
            juce::MidiBuffer empty;
            proc.processBlock(blk, onMidi);

            const int blocks = 1723;
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b) {
                blk.clear();
                proc.processBlock(blk, empty);
            }
            const auto t1 = std::chrono::steady_clock::now();
            const double wallSec = std::chrono::duration<double>(t1 - t0).count();
            const double audioSec = static_cast<double>(blocks * 256) / 44100.0;
            return (wallSec / audioSec) * 100.0;
        };

        const double cpu1vHQ   = benchCpu(1, 1, 0);
        const double cpu1vEco  = benchCpu(1, 1, 1);
        const double cpu8vHQ   = benchCpu(8, 1, 0);
        const double cpu8vEco  = benchCpu(8, 1, 1);
        const double cpu4v5uHQ = benchCpu(4, 5, 0);
        const double cpu4v5uEc = benchCpu(4, 5, 1);

        std::array<XoxicoaSolenProcessor, 4> inst;
        bool multiOk = true;
        for (int i = 0; i < 4; ++i) {
            setParam(inst[static_cast<size_t>(i)], solen::ParamID::osc1Table, static_cast<float>(i));
            inst[static_cast<size_t>(i)].prepareToPlay(48000.0, 256);
            juce::AudioBuffer<float> b(2, 256);
            juce::MidiBuffer m;
            m.addEvent(juce::MidiMessage::noteOn(1, 48 + i * 7, 0.85f), 0);
            inst[static_cast<size_t>(i)].processBlock(b, m);
            if (b.getMagnitude(0, 256) < 1e-4f) multiOk = false;
        }
        if (!multiOk) allPass = false;

        struct rusage ru{};
        getrusage(RUSAGE_SELF, &ru);
        const double rssMb = static_cast<double>(ru.ru_maxrss) / 1024.0;

        report << "- 4 simultaneous instances independent render: **" << (multiOk ? "PASS" : "FAIL") << "**\n";
        report << "- CPU 1 voice (1x unison, 44.1 kHz, 256 blk): **HQ (2x OS): " << std::fixed << std::setprecision(2) << cpu1vHQ
               << "%** | **Eco (1x): " << cpu1vEco << "%** of 1 core\n";
        report << "- CPU 8 poly voices (1x unison, 44.1 kHz, 256 blk): **HQ (2x OS): " << cpu8vHQ
               << "%** | **Eco (1x): " << cpu8vEco << "%** of 1 core\n";
        report << "- CPU 4 poly voices x 5 unison = 20 oscs (44.1 kHz, 256 blk): **HQ (2x OS): " << cpu4v5uHQ
               << "%** | **Eco (1x): " << cpu4v5uEc << "%** of 1 core\n";
        report << "- Peak RSS memory (shared mipmap bank + 4 instances + FFT buffers): **" << std::setprecision(1) << rssMb << " MB**\n\n";
    }

    // 7. Render Stage 2 Demos
    renderStage2Demos(demoDir, report);

    // 8. Every Visible Control (30/30) Audible Verification
    report << "## 8. Every Visible Control Audible Verification (30/30)\n\n";
    {
        struct ControlTest {
            const char* id;
            float valA;
            float valB;
            bool needPitchBend;
            bool needLegato;
            bool needNonZeroPunch;
            bool needClassicTable;
            bool needHighDrive;
        };
        using namespace solen::ParamID;
        const ControlTest tests[] = {
            { osc1Wave,       0.0f, 3.0f,   false, false, false, true,  false },
            { osc1Detune,     0.0f, 30.0f,  false, false, false, false, false },
            { osc1Level,      0.0f, 0.9f,   false, false, false, false, false },
            { subLevel,       0.0f, 0.9f,   false, false, false, false, false },
            { fltCutoff,      220.0f, 8500.0f, false, false, false, false, false },
            { fltReso,        0.0f, 0.80f,  false, false, false, false, false },
            { fltEnvAmt,     -0.8f, 0.8f,   false, false, false, false, false },
            { env1Attack,     1.0f, 300.0f, false, false, false, false, false },
            { env1Decay,      20.0f, 900.0f,false, false, false, false, false },
            { env1Sustain,    0.0f, 1.0f,   false, false, false, false, false },
            { env1Release,    10.0f, 900.0f,false, false, false, false, false },
            { voiceMode,      0.0f, 2.0f,   false, true,  false, false, false },
            { glideMs,        0.0f, 250.0f, false, true,  false, false, false },
            { pitchBendRange, 2.0f, 12.0f,  true,  false, false, false, false },
            { velSens,        0.0f, 1.0f,   false, false, false, false, false },
            { masterGain,    -18.0f, 3.0f,  false, false, false, false, false },
            { osc1Table,      1.0f, 4.0f,   false, false, false, false, false },
            { osc1WtPos,      0.0f, 1.0f,   false, false, false, false, false },
            { osc1Unison,     1.0f, 5.0f,   false, false, false, false, false },
            { osc1Width,      0.0f, 1.0f,   false, false, false, false, false },
            { fltType,        0.0f, 4.0f,   false, false, false, false, false },
            { fltSplitMode,   0.0f, 2.0f,   false, false, false, false, true  },
            { fltDrive,       0.0f, 0.90f,  false, false, false, false, false },
            { env2Attack,     1.0f, 250.0f, false, false, false, false, false },
            { env2Decay,      20.0f, 800.0f,false, false, false, false, false },
            { env2Sustain,    0.0f, 1.0f,   false, false, false, false, false },
            { env2Release,    10.0f, 800.0f,false, false, false, false, false },
            { punchAmt,       0.0f, 24.0f,  false, false, false, false, false },
            { punchDecay,     8.0f, 180.0f, false, false, true,  false, false },
            { qualityMode,    0.0f, 1.0f,   false, false, false, false, true  },
        };

        int passed = 0;
        const int totalControls = static_cast<int>(std::size(tests));
        for (const auto& t : tests) {
            auto renderFor = [&](float val) {
                XoxicoaSolenProcessor proc;
                setParam(proc, osc1Table, t.needClassicTable ? 0.0f : 2.0f);
                setParam(proc, osc1Unison, 3.0f);
                setParam(proc, osc1Detune, 14.0f);
                setParam(proc, fltType, 4.0f);
                setParam(proc, fltCutoff, 1200.0f);
                setParam(proc, fltDrive, t.needHighDrive ? 0.80f : 0.35f);
                setParam(proc, fltEnvAmt, 0.55f);
                setParam(proc, env1Sustain, 0.45f);
                setParam(proc, env2Sustain, 0.25f);
                if (t.needNonZeroPunch) setParam(proc, punchAmt, 24.0f);
                if (t.needLegato) {
                    setParam(proc, voiceMode, 2.0f);
                    setParam(proc, glideMs, 120.0f);
                }
                setParam(proc, t.id, val);

                juce::MidiBuffer midi;
                midi.addEvent(juce::MidiMessage::noteOn(1, 52, 0.55f), 0);
                if (t.needLegato) {
                    midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.55f), 4000);
                    midi.addEvent(juce::MidiMessage::noteOff(1, 52), 8000);
                    midi.addEvent(juce::MidiMessage::noteOff(1, 64), 12000);
                } else {
                    if (t.needPitchBend)
                        midi.addEvent(juce::MidiMessage::pitchWheel(1, 14000), 2000);
                    midi.addEvent(juce::MidiMessage::noteOff(1, 52), 10000);
                }
                return renderSequence(proc, 48000.0, 20000, midi, false, 512);
            };

            auto a = renderFor(t.valA);
            auto b = renderFor(t.valB);
            double diff = 0.0;
            for (int ch = 0; ch < 2; ++ch) {
                const float* pa = a.getReadPointer(ch);
                const float* pb = b.getReadPointer(ch);
                for (int i = 0; i < 20000; ++i)
                    diff += std::abs(pa[i] - pb[i]);
            }
            diff /= 40000.0;
            if (diff > 1e-4) ++passed;
            else {
                allPass = false;
                report << "- **FAIL** control " << t.id << " diff = " << diff << "\n";
            }
        }
        report << "- Audible controls verified: **" << passed << " / " << totalControls << "** ("
               << (passed == totalControls ? "PASS" : "FAIL") << ")\n\n";
    }

    report << "## Overall Stage 2 Linux Suite Status: **" << (allPass ? "PASS" : "FAIL") << "**\n";

    reportFile.getParentDirectory().createDirectory();
    reportFile.replaceWithText(report.str());
    std::cout << report.str() << std::endl;
    return allPass ? 0 : 1;
}
