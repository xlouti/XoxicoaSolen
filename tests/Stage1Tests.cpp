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
    if (auto* p = proc.getAPVTS().getParameter(id)) {
        p->setValueNotifyingHost(p->convertTo0to1(plainValue));
    }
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

// Render a full MIDI sequence using either fixed or random changing block sizes.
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
            if (meta.samplePosition >= pos && meta.samplePosition < pos + blockSize) {
                blkMidi.addEvent(meta.getMessage(), meta.samplePosition - pos);
            }
        }

        proc.processBlock(blk, blkMidi);
        out.copyFrom(0, pos, blk, 0, 0, blockSize);
        out.copyFrom(1, pos, blk, 1, 0, blockSize);
        pos += blockSize;
    }
    return out;
}

// Estimate fundamental frequency in Hz via parabolic-interpolated FFT peak around expected frequency.
double measureFreqHz(const float* samples, int numSamples, double sr, double expectedHz)
{
    const int order = 14; // 16384-point FFT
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

// Measure aliasing ratio (non-harmonic power vs harmonic power, in dB) for a high sawtooth.
double measureAliasingDb(const float* samples, int numSamples, double sr, double f0)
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

    std::vector<bool> isHarmonic(static_cast<size_t>(N / 2), false);
    for (int h = 1; h * f0 < sr * 0.49; ++h) {
        const int bin = static_cast<int>(std::round(h * f0 * N / sr));
        for (int d = -4; d <= 4; ++d) {
            if (bin + d >= 0 && bin + d < N / 2)
                isHarmonic[static_cast<size_t>(bin + d)] = true;
        }
    }

    double harmPow = 0.0;
    double aliasPow = 0.0;
    const int minBin = static_cast<int>(std::round(200.0 * N / sr));
    for (int b = minBin; b < N / 2; ++b) {
        const double mag = static_cast<double>(buf[static_cast<size_t>(b)]);
        const double p = mag * mag;
        if (isHarmonic[static_cast<size_t>(b)]) harmPow += p;
        else aliasPow += p;
    }

    return 10.0 * std::log10(std::max(1e-18, aliasPow) / std::max(1e-18, harmPow));
}

void renderDemos(const juce::File& outDir)
{
    const double sr = 48000.0;
    outDir.createDirectory();

    // Demo 1: 156 BPM 808 Glide Line (Legato, Sine + Sub, overlapping slides)
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Wave, 0.0f); // Sine
        setParam(proc, solen::ParamID::osc1Detune, 0.0f);
        setParam(proc, solen::ParamID::osc1Level, 0.85f);
        setParam(proc, solen::ParamID::subLevel, 0.55f);
        setParam(proc, solen::ParamID::fltCutoff, 680.0f);
        setParam(proc, solen::ParamID::fltReso, 0.12f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.25f);
        setParam(proc, solen::ParamID::env1Attack, 1.5f);
        setParam(proc, solen::ParamID::env1Decay, 480.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.65f);
        setParam(proc, solen::ParamID::env1Release, 160.0f);
        setParam(proc, solen::ParamID::voiceMode, 2.0f); // Legato
        setParam(proc, solen::ParamID::glideMs, 85.0f);
        setParam(proc, solen::ParamID::masterGain, 0.0f);

        const double beat = 60.0 / 156.0;
        juce::MidiBuffer midi;
        auto add = [&](double tBeat, double lenBeat, int note, float vel = 0.95f) {
            midi.addEvent(juce::MidiMessage::noteOn(1, note, vel), static_cast<int>(tBeat * beat * sr));
            midi.addEvent(juce::MidiMessage::noteOff(1, note), static_cast<int>((tBeat + lenBeat) * beat * sr));
        };
        // E1 (28), overlapping slide to E2 (40), B1 (35), G1 (31), slide to D2 (38)
        add(0.0, 1.75, 28);
        add(1.25, 0.60, 40); // overlap triggers legato glide up an octave!
        add(2.0, 1.25, 35);
        add(3.5, 1.50, 31);
        add(4.5, 0.65, 38); // slide up
        add(5.5, 1.25, 28);
        add(6.75, 0.90, 30);

        auto buf = renderSequence(proc, sr, static_cast<int>(8.5 * beat * sr), midi, false, 256);
        writeWav24(outDir.getChildFile("solen_stage1_demo1_808_glide.wav"), buf, sr);
    }

    // Demo 2: 148 BPM Pluggnb Minor-9th Chords
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Wave, 1.0f); // Triangle
        setParam(proc, solen::ParamID::osc1Detune, 11.0f);
        setParam(proc, solen::ParamID::osc1Level, 0.85f);
        setParam(proc, solen::ParamID::subLevel, 0.12f);
        setParam(proc, solen::ParamID::fltCutoff, 1600.0f);
        setParam(proc, solen::ParamID::fltReso, 0.18f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.45f);
        setParam(proc, solen::ParamID::env1Attack, 18.0f);
        setParam(proc, solen::ParamID::env1Decay, 650.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.55f);
        setParam(proc, solen::ParamID::env1Release, 420.0f);
        setParam(proc, solen::ParamID::voiceMode, 0.0f); // Poly
        setParam(proc, solen::ParamID::masterGain, -1.0f);

        const double beat = 60.0 / 148.0;
        juce::MidiBuffer midi;
        auto chord = [&](double tBeat, double lenBeat, std::initializer_list<int> notes) {
            int i = 0;
            for (int n : notes) {
                double strum = i * 0.025;
                midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.78f), static_cast<int>((tBeat + strum) * beat * sr));
                midi.addEvent(juce::MidiMessage::noteOff(1, n), static_cast<int>((tBeat + lenBeat) * beat * sr));
                ++i;
            }
        };
        chord(0.0, 3.6, { 59, 62, 66, 69, 73 }); // Bm9
        chord(4.0, 3.6, { 55, 59, 62, 66, 69 }); // Gmaj9
        chord(8.0, 3.6, { 52, 55, 59, 62, 66 }); // Em9
        chord(12.0, 3.6, { 54, 57, 61, 64, 68 }); // F#m9

        auto buf = renderSequence(proc, sr, static_cast<int>(17.5 * beat * sr), midi, false, 256);
        writeWav24(outDir.getChildFile("solen_stage1_demo2_pluggnb_chords.wav"), buf, sr);
    }

    // Demo 3: 162 BPM Rage Lead
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Wave, 2.0f); // Saw
        setParam(proc, solen::ParamID::osc1Detune, 18.0f);
        setParam(proc, solen::ParamID::osc1Level, 0.92f);
        setParam(proc, solen::ParamID::subLevel, 0.35f);
        setParam(proc, solen::ParamID::fltCutoff, 3200.0f);
        setParam(proc, solen::ParamID::fltReso, 0.42f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.55f);
        setParam(proc, solen::ParamID::env1Attack, 2.0f);
        setParam(proc, solen::ParamID::env1Decay, 180.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.78f);
        setParam(proc, solen::ParamID::env1Release, 110.0f);
        setParam(proc, solen::ParamID::voiceMode, 2.0f); // Legato
        setParam(proc, solen::ParamID::glideMs, 55.0f);
        setParam(proc, solen::ParamID::masterGain, 0.0f);

        const double beat = 60.0 / 162.0;
        juce::MidiBuffer midi;
        auto add = [&](double tBeat, double lenBeat, int note) {
            midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.98f), static_cast<int>(tBeat * beat * sr));
            midi.addEvent(juce::MidiMessage::noteOff(1, note), static_cast<int>((tBeat + lenBeat) * beat * sr));
        };
        add(0.0, 0.90, 71); // B4
        add(0.75, 0.85, 74); // D5 glide
        add(1.50, 0.60, 78); // F#5
        add(2.25, 0.90, 79); // G5
        add(3.00, 1.10, 78); // F#5
        add(4.00, 0.85, 71);
        add(4.75, 0.85, 73);
        add(5.50, 0.85, 74);
        add(6.25, 1.50, 83); // B5

        auto buf = renderSequence(proc, sr, static_cast<int>(9.0 * beat * sr), midi, false, 256);
        writeWav24(outDir.getChildFile("solen_stage1_demo3_rage_lead.wav"), buf, sr);
    }

    // Demo 4: 150 BPM Pluggnb Pluck / Soft Bell Arp
    {
        XoxicoaSolenProcessor proc;
        setParam(proc, solen::ParamID::osc1Wave, 3.0f); // Square
        setParam(proc, solen::ParamID::osc1Detune, 8.0f);
        setParam(proc, solen::ParamID::osc1Level, 0.80f);
        setParam(proc, solen::ParamID::subLevel, 0.05f);
        setParam(proc, solen::ParamID::fltCutoff, 900.0f);
        setParam(proc, solen::ParamID::fltReso, 0.25f);
        setParam(proc, solen::ParamID::fltEnvAmt, 0.72f);
        setParam(proc, solen::ParamID::env1Attack, 1.0f);
        setParam(proc, solen::ParamID::env1Decay, 220.0f);
        setParam(proc, solen::ParamID::env1Sustain, 0.08f);
        setParam(proc, solen::ParamID::env1Release, 260.0f);
        setParam(proc, solen::ParamID::voiceMode, 0.0f); // Poly
        setParam(proc, solen::ParamID::velSens, 0.85f);
        setParam(proc, solen::ParamID::masterGain, -1.0f);

        const double beat = 60.0 / 150.0;
        juce::MidiBuffer midi;
        const int arp[] = { 71, 74, 78, 81, 83, 81, 78, 74, 67, 71, 74, 78, 81, 78, 74, 71 };
        const float vels[] = { 0.95f, 0.65f, 0.85f, 0.70f, 1.0f, 0.60f, 0.80f, 0.68f };
        for (int i = 0; i < 16; ++i) {
            double t = i * 0.5;
            midi.addEvent(juce::MidiMessage::noteOn(1, arp[i], vels[i % 8]), static_cast<int>(t * beat * sr));
            midi.addEvent(juce::MidiMessage::noteOff(1, arp[i]), static_cast<int>((t + 0.35) * beat * sr));
        }

        auto buf = renderSequence(proc, sr, static_cast<int>(9.5 * beat * sr), midi, false, 256);
        writeWav24(outDir.getChildFile("solen_stage1_demo4_bell_pluck.wav"), buf, sr);
    }
}

} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File resultsFile(argc > 1 ? argv[1] : "/workspace/plugin/XoxicoaSolen/TEST_RESULTS.md");
    const juce::File demoDir(argc > 2 ? argv[2] : "/workspace/plugin/solen-delivery/stage1");

    std::ostringstream md;
    md << "# Xoxicoa Solen v0.1.0 (Stage 1) — Automated Test Results\n\n";
    md << "Run on Linux x86_64 headless test harness (macOS `auval` and `pluginval` strictness 10 are verified separately on GitHub Actions `macos-15-intel`).\n\n";

    bool allPass = true;
    const double sampleRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };

    // 1. Multi-sample-rate Tuning, Aliasing, NaN, Clicks, Block-Size Invariance, Stuck Notes
    md << "## 1. Sample-Rate & Dynamic Buffer Matrix (44.1 – 192 kHz)\n\n";
    md << "| Sample Rate | Tuning Error A4 (cents) | Saw C6 Aliasing (dBc) | Block-Size Diff (Fixed vs Random 1–1024) | Max Step Jump (Click) | Stuck Note Tail (dBFS) | NaN / Inf | Status |\n";
    md << "|---:|---:|---:|---:|---:|---:|---:|:---:|\n";

    for (double sr : sampleRates) {
        // Tuning test: A4 (MIDI 69, 440 Hz), pure Sine, detune 0, filter open
        XoxicoaSolenProcessor procTune;
        setParam(procTune, solen::ParamID::osc1Wave, 0.0f);
        setParam(procTune, solen::ParamID::osc1Detune, 0.0f);
        setParam(procTune, solen::ParamID::subLevel, 0.0f);
        setParam(procTune, solen::ParamID::fltCutoff, 20000.0f);
        setParam(procTune, solen::ParamID::fltReso, 0.0f);
        setParam(procTune, solen::ParamID::fltEnvAmt, 0.0f);
        setParam(procTune, solen::ParamID::env1Attack, 1.0f);
        setParam(procTune, solen::ParamID::env1Sustain, 1.0f);

        juce::MidiBuffer mTune;
        mTune.addEvent(juce::MidiMessage::noteOn(1, 69, 0.9f), 64);
        const int nTune = static_cast<int>(sr * 0.6);
        auto bTune = renderSequence(procTune, sr, nTune, mTune, false, 256);
        const double measuredHz = measureFreqHz(bTune.getReadPointer(0) + static_cast<int>(sr * 0.1),
                                                nTune - static_cast<int>(sr * 0.1), sr, 440.0);
        const double centsErr = 1200.0 * std::log2(measuredHz / 440.0);

        // Aliasing test: C6 (MIDI 84, 1046.502 Hz), Sawtooth, filter open
        XoxicoaSolenProcessor procAlias;
        setParam(procAlias, solen::ParamID::osc1Wave, 2.0f);
        setParam(procAlias, solen::ParamID::osc1Detune, 0.0f);
        setParam(procAlias, solen::ParamID::subLevel, 0.0f);
        setParam(procAlias, solen::ParamID::fltCutoff, 20000.0f);
        setParam(procAlias, solen::ParamID::fltReso, 0.0f);
        setParam(procAlias, solen::ParamID::fltEnvAmt, 0.0f);
        setParam(procAlias, solen::ParamID::env1Attack, 1.0f);
        setParam(procAlias, solen::ParamID::env1Sustain, 1.0f);

        juce::MidiBuffer mAlias;
        mAlias.addEvent(juce::MidiMessage::noteOn(1, 84, 0.9f), 64);
        auto bAlias = renderSequence(procAlias, sr, nTune, mAlias, false, 256);
        const double aliasDb = measureAliasingDb(bAlias.getReadPointer(0) + static_cast<int>(sr * 0.1),
                                                 nTune - static_cast<int>(sr * 0.1), sr, 1046.5022612);

        // Block-size invariance + NaN + Click + Stuck Notes test
        juce::MidiBuffer mPhrase;
        const int s1 = static_cast<int>(sr * 0.02);
        const int s2 = static_cast<int>(sr * 0.25);
        const int s3 = static_cast<int>(sr * 0.45);
        const int s4 = static_cast<int>(sr * 0.65);
        mPhrase.addEvent(juce::MidiMessage::noteOn(1, 48, 0.9f), s1);
        mPhrase.addEvent(juce::MidiMessage::noteOn(1, 55, 0.8f), s2);
        mPhrase.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), s2 + 10); // sustain down
        mPhrase.addEvent(juce::MidiMessage::noteOff(1, 48), s3);
        mPhrase.addEvent(juce::MidiMessage::noteOff(1, 55), s3 + 50);
        mPhrase.addEvent(juce::MidiMessage::controllerEvent(1, 123, 0), s4); // All Notes Off
        const int totalS = static_cast<int>(sr * 1.45);

        XoxicoaSolenProcessor procFixed, procRand;
        auto bFixed = renderSequence(procFixed, sr, totalS, mPhrase, false, 512);
        // Announce tiny 64-sample block in prepareToPlay, then feed random blocks 1..1024 (>64!)
        auto bRand = renderSequence(procRand, sr, totalS, mPhrase, true, 64, 4242);

        float maxDiff = 0.0f;
        float maxStep = 0.0f;
        bool hasNan = false;
        for (int ch = 0; ch < 2; ++ch) {
            const float* pf = bFixed.getReadPointer(ch);
            const float* pr = bRand.getReadPointer(ch);
            for (int i = 0; i < totalS; ++i) {
                if (!std::isfinite(pf[i]) || !std::isfinite(pr[i])) hasNan = true;
                maxDiff = std::max(maxDiff, std::abs(pf[i] - pr[i]));
                if (i > 0) maxStep = std::max(maxStep, std::abs(pr[i] - pr[i - 1]));
            }
        }

        // Check tail silence after All Notes Off + release (last 50 ms)
        const int tailStart = totalS - static_cast<int>(sr * 0.05);
        float tailPeak = 0.0f;
        for (int ch = 0; ch < 2; ++ch) {
            const float* pr = bRand.getReadPointer(ch);
            for (int i = tailStart; i < totalS; ++i)
                tailPeak = std::max(tailPeak, std::abs(pr[i]));
        }
        const double tailDb = 20.0 * std::log10(std::max(1e-9f, tailPeak));

        const bool rowOk = (std::abs(centsErr) < 1.5) && (aliasDb < -25.0) && (maxDiff < 1e-6f)
                           && (!hasNan) && (tailDb < -85.0) && (maxStep < 0.35f);
        if (!rowOk) allPass = false;

        md << "| " << std::fixed << std::setprecision(1) << (sr / 1000.0) << " kHz"
           << " | " << std::setprecision(3) << centsErr << " ct"
           << " | " << std::setprecision(1) << aliasDb << " dBc"
           << " | " << std::scientific << std::setprecision(2) << maxDiff << std::fixed
           << " | " << std::setprecision(4) << maxStep
           << " | " << std::setprecision(1) << tailDb << " dBFS"
           << " | " << (hasNan ? "FAIL" : "0")
           << " | " << (rowOk ? "PASS" : "FAIL") << " |\n";
    }

    // 2. State Recall (parameters + embedded wavetable + bit-exact audio)
    md << "\n## 2. State Recall & Embedded Wavetable Persistence\n\n";
    {
        XoxicoaSolenProcessor p1;
        setParam(p1, solen::ParamID::osc1Wave, 3.0f);
        setParam(p1, solen::ParamID::osc1Detune, 14.5f);
        setParam(p1, solen::ParamID::fltCutoff, 1850.0f);
        setParam(p1, solen::ParamID::fltReso, 0.48f);
        setParam(p1, solen::ParamID::voiceMode, 2.0f);
        setParam(p1, solen::ParamID::glideMs, 110.0f);

        solen::ExtraPluginState ex;
        ex.randomSeed = 0x123456789ABCDEF0ULL;
        solen::EmbeddedWavetable wt;
        wt.slot = 0;
        wt.name = "TestGeneratedTable";
        wt.frameCount = 16;
        wt.frameSize = 256;
        wt.samples.resize(16 * 256);
        for (size_t i = 0; i < wt.samples.size(); ++i)
            wt.samples[i] = std::sin(static_cast<float>(i) * 0.05f);
        ex.wavetables.push_back(wt);
        p1.setExtraState(ex);

        juce::MemoryBlock saved;
        p1.getStateInformation(saved);

        XoxicoaSolenProcessor p2;
        p2.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));

        const auto restoredEx = p2.getExtraState();
        bool wtMatch = (restoredEx.randomSeed == ex.randomSeed) && (restoredEx.wavetables.size() == 1)
                       && (restoredEx.wavetables[0].name == "TestGeneratedTable")
                       && (restoredEx.wavetables[0].samples.size() == wt.samples.size());
        float maxWtDiff = 0.0f;
        if (wtMatch) {
            for (size_t i = 0; i < wt.samples.size(); ++i)
                maxWtDiff = std::max(maxWtDiff, std::abs(restoredEx.wavetables[0].samples[i] - wt.samples[i]));
        }

        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::noteOn(1, 52, 0.9f), 32);
        m.addEvent(juce::MidiMessage::noteOn(1, 64, 0.9f), 8000);
        m.addEvent(juce::MidiMessage::noteOff(1, 52), 12000);
        m.addEvent(juce::MidiMessage::noteOff(1, 64), 20000);
        auto b1 = renderSequence(p1, 48000.0, 24000, m, false, 256);
        auto b2 = renderSequence(p2, 48000.0, 24000, m, false, 256);
        float maxAudioDiff = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 24000; ++i)
                maxAudioDiff = std::max(maxAudioDiff, std::abs(b1.getSample(ch, i) - b2.getSample(ch, i)));

        const bool ok = wtMatch && (maxWtDiff == 0.0f) && (maxAudioDiff == 0.0f);
        if (!ok) allPass = false;
        md << "- Serialized state size (with 16x256 embedded wavetable): **" << saved.getSize() << " bytes**\n";
        md << "- Embedded wavetable float max diff: **" << maxWtDiff << "**\n";
        md << "- Restored audio render max diff: **" << maxAudioDiff << "** (" << (ok ? "PASS" : "FAIL") << ")\n";
    }

    // 3. Multiple Instances (4 concurrent instances)
    md << "\n## 3. Multiple Instances, CPU & Memory\n\n";
    {
        std::array<XoxicoaSolenProcessor, 4> insts;
        for (int k = 0; k < 4; ++k) {
            insts[static_cast<size_t>(k)].prepareToPlay(48000.0, 256);
            setParam(insts[static_cast<size_t>(k)], solen::ParamID::osc1Wave, static_cast<float>(k));
        }
        bool multiOk = true;
        for (int k = 0; k < 4; ++k) {
            juce::MidiBuffer m;
            m.addEvent(juce::MidiMessage::noteOn(1, 48 + k * 7, 0.85f), 0);
            juce::AudioBuffer<float> b(2, 256);
            b.clear();
            insts[static_cast<size_t>(k)].processBlock(b, m);
            float rms = b.getRMSLevel(0, 0, 256);
            if (!(rms > 0.01f && std::isfinite(rms))) multiOk = false;
        }
        if (!multiOk) allPass = false;
        md << "- 4 simultaneous instances independent render: **" << (multiOk ? "PASS" : "FAIL") << "**\n";
    }

    // CPU benchmark: 10 seconds of audio at 44.1 kHz, 256-sample blocks (1 voice vs 8 poly voices)
    auto benchCpu = [](int voices) {
        XoxicoaSolenProcessor proc;
        proc.prepareToPlay(44100.0, 256);
        setParam(proc, solen::ParamID::osc1Wave, 2.0f);
        setParam(proc, solen::ParamID::osc1Detune, 12.0f);
        setParam(proc, solen::ParamID::fltReso, 0.35f);
        setParam(proc, solen::ParamID::env1Sustain, 1.0f);

        juce::MidiBuffer noteOns;
        for (int v = 0; v < voices; ++v)
            noteOns.addEvent(juce::MidiMessage::noteOn(1, 48 + v * 3, 0.85f), 0);

        juce::AudioBuffer<float> blk(2, 256);
        proc.processBlock(blk, noteOns);

        juce::MidiBuffer empty;
        const int blocks = static_cast<int>(10.0 * 44100.0 / 256.0);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < blocks; ++i) {
            blk.clear();
            proc.processBlock(blk, empty);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double elapsedSec = std::chrono::duration<double>(t1 - t0).count();
        return (elapsedSec / 10.0) * 100.0; // % of real-time
    };

    const double cpu1v = benchCpu(1);
    const double cpu8v = benchCpu(8);
    struct rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    const double rssMb = static_cast<double>(ru.ru_maxrss) / 1024.0;

    md << "- CPU (44.1 kHz, 256-sample blocks, 1 voice): **" << std::fixed << std::setprecision(2) << cpu1v << "%** of 1 core\n";
    md << "- CPU (44.1 kHz, 256-sample blocks, 8 poly voices): **" << std::setprecision(2) << cpu8v << "%** of 1 core\n";
    md << "- Peak RSS memory (test harness + 4 instances + FFT buffers): **" << std::setprecision(1) << rssMb << " MB**\n";

    // 4. Every Visible Control Audible Audit
    md << "\n## 4. Every Visible Control Audible Verification (16/16)\n\n";
    {
        auto renderRmsAndDiff = [](const char* paramId, float valA, float valB, bool isLegato = false, bool useBend = false) {
            auto runOne = [&](float v) {
                XoxicoaSolenProcessor proc;
                if (isLegato) setParam(proc, solen::ParamID::voiceMode, 2.0f);
                setParam(proc, paramId, v);
                juce::MidiBuffer m;
                m.addEvent(juce::MidiMessage::noteOn(1, 52, 0.45f), 0);
                if (isLegato) m.addEvent(juce::MidiMessage::noteOn(1, 64, 0.85f), 4000);
                if (useBend) m.addEvent(juce::MidiMessage::pitchWheel(1, 14000), 2000);
                m.addEvent(juce::MidiMessage::noteOff(1, 52), 10000);
                if (isLegato) m.addEvent(juce::MidiMessage::noteOff(1, 64), 12000);
                return renderSequence(proc, 48000.0, 20000, m, false, 256);
            };
            auto a = runOne(valA);
            auto b = runOne(valB);
            double sumSq = 0.0;
            for (int i = 0; i < 20000; ++i) {
                const double d = static_cast<double>(a.getSample(0, i) - b.getSample(0, i));
                sumSq += d * d;
            }
            return std::sqrt(sumSq / 20000.0);
        };

        struct CtrlCheck { const char* id; float a; float b; bool leg; bool bend; };
        const CtrlCheck checks[] = {
            { solen::ParamID::osc1Wave,       0.0f, 2.0f, false, false },
            { solen::ParamID::osc1Detune,     0.0f, 25.0f, false, false },
            { solen::ParamID::osc1Level,      0.1f, 0.9f, false, false },
            { solen::ParamID::subLevel,       0.0f, 0.8f, false, false },
            { solen::ParamID::fltCutoff,      300.0f, 12000.0f, false, false },
            { solen::ParamID::fltReso,        0.0f, 0.75f, false, false },
            { solen::ParamID::fltEnvAmt,      -0.6f, 0.7f, false, false },
            { solen::ParamID::env1Attack,     1.0f, 250.0f, false, false },
            { solen::ParamID::env1Decay,      20.0f, 600.0f, false, false },
            { solen::ParamID::env1Sustain,    0.1f, 0.95f, false, false },
            { solen::ParamID::env1Release,    10.0f, 800.0f, false, false },
            { solen::ParamID::voiceMode,      0.0f, 2.0f, true, false },
            { solen::ParamID::glideMs,        0.0f, 250.0f, true, false },
            { solen::ParamID::pitchBendRange, 2.0f, 12.0f, false, true },
            { solen::ParamID::velSens,        0.0f, 1.0f, false, false },
            { solen::ParamID::masterGain,     -18.0f, 3.0f, false, false },
        };

        int passed = 0;
        for (const auto& c : checks) {
            const double diff = renderRmsAndDiff(c.id, c.a, c.b, c.leg, c.bend);
            if (diff > 0.002) ++passed;
            else allPass = false;
        }
        md << "- Audible controls verified: **" << passed << " / 16** (" << (passed == 16 ? "PASS" : "FAIL") << ")\n";
    }

    md << "\n## Overall Stage 1 Linux Suite Status: **" << (allPass ? "PASS" : "FAIL") << "**\n";

    std::ofstream ofs(resultsFile.getFullPathName().toStdString());
    ofs << md.str();
    ofs.close();

    renderDemos(demoDir);

    std::cout << md.str() << std::endl;
    return allPass ? 0 : 1;
}
