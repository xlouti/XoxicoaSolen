#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numeric>
#include <vector>

using namespace solen;

namespace {

int gPass = 0;
int gFail = 0;

void check(bool cond, const std::string& name, const std::string& detail = "")
{
    if (cond) {
        ++gPass;
        std::cout << "[PASS] " << name << (detail.empty() ? "" : (" (" + detail + ")")) << "\n";
    } else {
        ++gFail;
        std::cout << "[FAIL] " << name << (detail.empty() ? "" : (" (" + detail + ")")) << "\n";
    }
}

void setParam(XoxicoaSolenProcessor& proc, const char* id, float plain)
{
    if (auto* p = proc.getAPVTS().getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(plain));
}

juce::AudioBuffer<float> renderNote(XoxicoaSolenProcessor& proc, int midiNote, float vel,
                                    double sr, double holdSec, double tailSec, int blockSize = 256)
{
    proc.prepareToPlay(sr, blockSize);
    const int holdSamples = static_cast<int>(sr * holdSec);
    const int totalSamples = static_cast<int>(sr * (holdSec + tailSec));
    juce::AudioBuffer<float> out(2, totalSamples);
    out.clear();

    int pos = 0;
    bool noteOnSent = false;
    bool noteOffSent = false;
    while (pos < totalSamples) {
        const int n = std::min(blockSize, totalSamples - pos);
        juce::AudioBuffer<float> blk(2, n);
        blk.clear();
        juce::MidiBuffer midi;
        if (!noteOnSent) {
            midi.addEvent(juce::MidiMessage::noteOn(1, midiNote, vel), 0);
            noteOnSent = true;
        }
        if (!noteOffSent && pos <= holdSamples && holdSamples < pos + n) {
            midi.addEvent(juce::MidiMessage::noteOff(1, midiNote), holdSamples - pos);
            noteOffSent = true;
        }
        proc.processBlock(blk, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom(ch, pos, blk, ch, 0, n);
        pos += n;
    }
    return out;
}

float computeRms(const juce::AudioBuffer<float>& buf)
{
    double sum = 0.0;
    const int n = buf.getNumSamples();
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < n; ++i) sum += static_cast<double>(p[i]) * p[i];
    }
    return static_cast<float>(std::sqrt(sum / std::max(1, n * buf.getNumChannels())));
}

float computeMaxAbs(const juce::AudioBuffer<float>& buf)
{
    float m = 0.0f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            m = std::max(m, std::abs(p[i]));
    }
    return m;
}

bool allFinite(const juce::AudioBuffer<float>& buf)
{
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            if (!std::isfinite(p[i])) return false;
    }
    return true;
}

float rmsDiff(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    const int n = std::min(a.getNumSamples(), b.getNumSamples());
    double sum = 0.0;
    for (int ch = 0; ch < 2; ++ch) {
        const float* pa = a.getReadPointer(ch);
        const float* pb = b.getReadPointer(ch);
        for (int i = 0; i < n; ++i) {
            const double d = static_cast<double>(pa[i]) - static_cast<double>(pb[i]);
            sum += d * d;
        }
    }
    return static_cast<float>(std::sqrt(sum / std::max(1, 2 * n)));
}

double estimatePeakFreqHz(const juce::AudioBuffer<float>& buf, double sr)
{
    // FFT peak estimation on steady segment
    constexpr int order = 14; // 16384
    constexpr int N = 1 << order;
    juce::dsp::FFT fft(order);
    std::vector<float> data(2 * N, 0.0f);
    const int start = std::min(buf.getNumSamples() / 4, std::max(0, buf.getNumSamples() - N));
    const float* p = buf.getReadPointer(0);
    for (int i = 0; i < N && (start + i) < buf.getNumSamples(); ++i) {
        const float win = 0.5f - 0.5f * std::cos(6.2831853f * static_cast<float>(i) / static_cast<float>(N - 1));
        data[static_cast<size_t>(i)] = p[start + i] * win;
    }
    fft.performFrequencyOnlyForwardTransform(data.data());
    int bestBin = 1;
    float bestMag = 0.0f;
    for (int b = 4; b < N / 2; ++b) {
        if (data[static_cast<size_t>(b)] > bestMag) {
            bestMag = data[static_cast<size_t>(b)];
            bestBin = b;
        }
    }
    // Parabolic interpolation
    const float y0 = data[static_cast<size_t>(std::max(1, bestBin - 1))];
    const float y1 = data[static_cast<size_t>(bestBin)];
    const float y2 = data[static_cast<size_t>(std::min(N / 2 - 1, bestBin + 1))];
    const float denom = (y0 - 2.0f * y1 + y2);
    const float delta = (std::abs(denom) > 1.0e-9f) ? 0.5f * (y0 - y2) / denom : 0.0f;
    return (static_cast<double>(bestBin) + static_cast<double>(delta)) * sr / static_cast<double>(N);
}

void writeWav24(const juce::File& file, const juce::AudioBuffer<float>& buf, double sr)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> fos(file.createOutputStream());
    if (!fos) return;
    // Normalize to ~-14 dBFS RMS with -1 dBFS peak ceiling for matched loudness
    juce::AudioBuffer<float> norm(buf);
    const float rms = computeRms(norm);
    const float peak = computeMaxAbs(norm);
    if (rms > 1.0e-5f) {
        const float targetRms = 0.20f; // -14 dBFS
        float g = targetRms / rms;
        if (peak * g > 0.89f) g = 0.89f / peak;
        norm.applyGain(g);
    }
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(fos.get(), sr, 2, 24, {}, 0));
    if (w) {
        fos.release();
        w->writeFromAudioSampleBuffer(norm, 0, norm.getNumSamples());
    }
}

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::cout << "=== Xoxicoa Solen Stage 4 (v0.4.0) Verification Suite ===\n";

    // ------------------------------------------------------------------------
    // 1. All 5 Oscillator Modes across 3 Slots + Sub + Noise
    // ------------------------------------------------------------------------
    {
        for (int slot = 1; slot <= 3; ++slot) {
            for (int mode = 0; mode < kNumOscModes; ++mode) {
                XoxicoaSolenProcessor proc;
                setParam(proc, ParamID::osc1Level, slot == 1 ? 0.85f : 0.0f);
                setParam(proc, ParamID::osc2Level, slot == 2 ? 0.85f : 0.0f);
                setParam(proc, ParamID::osc3Level, slot == 3 ? 0.85f : 0.0f);
                setParam(proc, ParamID::subLevel, 0.0f);
                setParam(proc, ParamID::fltCutoff, 16000.0f);
                if (slot == 1) { setParam(proc, ParamID::osc1Mode, static_cast<float>(mode)); setParam(proc, ParamID::osc1WtPos, 0.5f); }
                if (slot == 2) { setParam(proc, ParamID::osc2Mode, static_cast<float>(mode)); setParam(proc, ParamID::osc2WtPos, 0.5f); }
                if (slot == 3) { setParam(proc, ParamID::osc3Mode, static_cast<float>(mode)); setParam(proc, ParamID::osc3WtPos, 0.5f); }

                auto buf = renderNote(proc, 60, 0.9f, 48000.0, 0.35, 0.15);
                const float rms = computeRms(buf);
                check(allFinite(buf) && rms > 0.01f,
                      "Osc " + std::to_string(slot) + " mode " + oscModeName(static_cast<OscMode>(mode)),
                      "RMS=" + std::to_string(rms));
            }
        }

        // Noise generator all 4 types
        for (int nt = 0; nt < kNumNoiseTypes; ++nt) {
            XoxicoaSolenProcessor proc;
            setParam(proc, ParamID::osc1Level, 0.0f);
            setParam(proc, ParamID::subLevel, 0.0f);
            setParam(proc, ParamID::noiseType, static_cast<float>(nt));
            setParam(proc, ParamID::noiseLevel, 0.70f);
            setParam(proc, ParamID::fltCutoff, 18000.0f);
            auto buf = renderNote(proc, 60, 0.9f, 48000.0, 0.25, 0.05);
            const float rms = computeRms(buf);
            check(allFinite(buf) && rms > 0.005f,
                  std::string("Noise ") + noiseTypeName(static_cast<NoiseType>(nt)),
                  "RMS=" + std::to_string(rms));
        }
    }

    // ------------------------------------------------------------------------
    // 2. Hand Wave Editor Draw + Bit-Exact DAW State Recall
    // ------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor proc;
        auto wt = proc.getEditableWavetable();
        // Draw a distinct stepped asymmetric hand waveform into frame 0
        for (int i = 0; i < wt.frameSize; ++i) {
            const float ph = static_cast<float>(i) / static_cast<float>(wt.frameSize);
            wt.samples[static_cast<size_t>(i)] = (ph < 0.3f) ? (0.85f * std::sin(ph * 20.0f)) : (-0.55f + ph * 0.9f);
        }
        proc.setEditableWavetable(wt, true);
        setParam(proc, ParamID::osc1WtPos, 0.0f);
        setParam(proc, ParamID::subLevel, 0.0f);
        setParam(proc, ParamID::fltCutoff, 18000.0f);

        auto bufBefore = renderNote(proc, 60, 0.9f, 48000.0, 0.25, 0.05);

        juce::MemoryBlock state;
        proc.getStateInformation(state);

        XoxicoaSolenProcessor proc2;
        proc2.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        auto wt2 = proc2.getEditableWavetable();

        bool bitExact = (wt.samples.size() == wt2.samples.size());
        if (bitExact) {
            for (size_t i = 0; i < wt.samples.size(); ++i) {
                if (wt.samples[i] != wt2.samples[i]) { bitExact = false; break; }
            }
        }
        auto bufAfter = renderNote(proc2, 60, 0.9f, 48000.0, 0.25, 0.05);
        const float diff = rmsDiff(bufBefore, bufAfter);
        check(bitExact && diff < 1.0e-5f, "Hand Wave Editor bit-exact state recall", "audioDiff=" + std::to_string(diff));
    }

    // ------------------------------------------------------------------------
    // 3. Modulation Matrix (Velocity + Env3 + LFO2 + Random Lock Parity)
    // ------------------------------------------------------------------------
    {
        // Velocity -> Filter Cutoff
        XoxicoaSolenProcessor proc;
        setParam(proc, ParamID::velSens, 0.0f); // isolate mod matrix velocity effect
        setParam(proc, ParamID::fltCutoff, 400.0f);
        setParam(proc, ParamID::fltEnvAmt, 0.0f);
        proc.addOrUpdateModRoute(ModSource::Velocity, ModDest::FilterCutoff, 0.85f);

        auto lowVel = renderNote(proc, 48, 0.15f, 48000.0, 0.25, 0.05);
        proc.resetEngineState();
        auto highVel = renderNote(proc, 48, 1.0f, 48000.0, 0.25, 0.05);
        const float velDiff = rmsDiff(lowVel, highVel);
        check(velDiff > 0.02f, "ModMatrix Velocity -> FilterCutoff", "rmsDiff=" + std::to_string(velDiff));

        // Random Lock deterministic parity
        XoxicoaSolenProcessor procR;
        setParam(procR, ParamID::fltCutoff, 1200.0f);
        setParam(procR, ParamID::randLock, 1.0f);
        procR.addOrUpdateModRoute(ModSource::Random, ModDest::FilterCutoff, 0.70f);
        procR.addOrUpdateModRoute(ModSource::Random, ModDest::Osc1Pitch, 0.25f);

        procR.resetEngineState();
        auto r1 = renderNote(procR, 60, 0.9f, 48000.0, 0.25, 0.05);
        procR.resetEngineState();
        auto r2 = renderNote(procR, 60, 0.9f, 48000.0, 0.25, 0.05);
        const float lockDiff = rmsDiff(r1, r2);
        check(lockDiff == 0.0f, "Random Lock deterministic export parity", "diff=" + std::to_string(lockDiff));

        // Unlocked randomness varies across notes
        setParam(procR, ParamID::randLock, 0.0f);
        auto u1 = renderNote(procR, 60, 0.9f, 48000.0, 0.20, 0.05);
        auto u2 = renderNote(procR, 60, 0.9f, 48000.0, 0.20, 0.05);
        const float unlockDiff = rmsDiff(u1, u2);
        check(unlockDiff > 0.005f, "Controlled Randomness unlocked variation", "diff=" + std::to_string(unlockDiff));
    }

    // ------------------------------------------------------------------------
    // 4. All 7 Effects + Reorderable Routing Verification
    // ------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor dryProc;
        setParam(dryProc, ParamID::fltCutoff, 5000.0f);
        auto dry = renderNote(dryProc, 60, 0.9f, 48000.0, 0.35, 0.35);

        const std::pair<const char*, std::string> fxToggles[7] = {
            { ParamID::fxDistOn, "Distortion" },
            { ParamID::fxChorusOn, "Chorus" },
            { ParamID::fxPhaserOn, "Phaser" },
            { ParamID::fxDelayOn, "Delay" },
            { ParamID::fxReverbOn, "Reverb" },
            { ParamID::fxEqOn, "EQ" },
            { ParamID::fxCompOn, "Compressor" }
        };

        for (int i = 0; i < 7; ++i) {
            XoxicoaSolenProcessor fxProc;
            setParam(fxProc, ParamID::fltCutoff, 5000.0f);
            setParam(fxProc, fxToggles[i].first, 1.0f);
            if (i == 5) { setParam(fxProc, ParamID::fxEqLow, 8.0f); setParam(fxProc, ParamID::fxEqHigh, -6.0f); }
            if (i == 6) { setParam(fxProc, ParamID::fxCompThresh, -26.0f); setParam(fxProc, ParamID::fxCompRatio, 8.0f); }
            auto wet = renderNote(fxProc, 60, 0.9f, 48000.0, 0.35, 0.35);
            const float d = rmsDiff(dry, wet);
            check(allFinite(wet) && d > 0.005f, "FX " + fxToggles[i].second + " audible & clean", "diff=" + std::to_string(d));
        }

        // Verify reordering changes audio output: Distortion -> Reverb vs Reverb -> Distortion
        XoxicoaSolenProcessor pA, pB;
        for (auto* pr : { &pA, &pB }) {
            setParam(*pr, ParamID::fltCutoff, 6000.0f);
            setParam(*pr, ParamID::fxDistOn, 1.0f);
            setParam(*pr, ParamID::fxDistDrive, 0.85f);
            setParam(*pr, ParamID::fxDistMix, 0.90f);
            setParam(*pr, ParamID::fxReverbOn, 1.0f);
            setParam(*pr, ParamID::fxReverbSize, 0.80f);
            setParam(*pr, ParamID::fxReverbMix, 0.65f);
        }
        pA.setFxOrder({ 0, 4, 1, 2, 3, 5, 6 }); // Dist -> Reverb
        pB.setFxOrder({ 4, 0, 1, 2, 3, 5, 6 }); // Reverb -> Dist
        auto bufA = renderNote(pA, 60, 0.9f, 48000.0, 0.25, 0.50);
        auto bufB = renderNote(pB, 60, 0.9f, 48000.0, 0.25, 0.50);
        const float orderDiff = rmsDiff(bufA, bufB);
        check(allFinite(bufA) && allFinite(bufB) && orderDiff > 0.02f,
              "Reorderable FX chain changes output (Dist->Rev vs Rev->Dist)", "diff=" + std::to_string(orderDiff));
    }

    // ------------------------------------------------------------------------
    // 5. Microtuning Pitch Ratio Accuracy (12-TET, Just Intonation, 24-TET, Custom .scl)
    // ------------------------------------------------------------------------
    {
        auto measurePitch = [](int tuningMode, int note, const juce::String& scl = {}) {
            XoxicoaSolenProcessor proc;
            setParam(proc, ParamID::osc1Table, 0.0f);
            setParam(proc, ParamID::osc1Wave, 0.0f); // Sine
            setParam(proc, ParamID::osc1Unison, 1.0f);
            setParam(proc, ParamID::osc1Detune, 0.0f);
            setParam(proc, ParamID::subLevel, 0.0f);
            setParam(proc, ParamID::fltCutoff, 18000.0f);
            setParam(proc, ParamID::env1Attack, 1.0f);
            setParam(proc, ParamID::env1Sustain, 1.0f);
            if (scl.isNotEmpty())
                proc.loadScalaText(scl, "TestScala");
            else
                setParam(proc, ParamID::tuningMode, static_cast<float>(tuningMode));
            auto b = renderNote(proc, note, 0.9f, 48000.0, 0.6, 0.05);
            return estimatePeakFreqHz(b, 48000.0);
        };

        const double c4_ji = measurePitch(static_cast<int>(TuningMode::JustIntonation), 60);
        const double e4_ji = measurePitch(static_cast<int>(TuningMode::JustIntonation), 64);
        const double ratioJI = e4_ji / c4_ji;
        check(std::abs(ratioJI - 1.25) < 0.004, "Microtuning Just Intonation M3 ratio = 5/4",
              "ratio=" + std::to_string(ratioJI));

        const double c4_qt = measurePitch(static_cast<int>(TuningMode::QuarterTone24), 60);
        const double step2_qt = measurePitch(static_cast<int>(TuningMode::QuarterTone24), 62); // 100 cents = 1 semitone
        const double ratioQT = step2_qt / c4_qt;
        const double expectedSemitone = std::pow(2.0, 1.0 / 12.0);
        check(std::abs(ratioQT - expectedSemitone) < 0.004, "Microtuning 24-TET Quarter-Tone ratio",
              "ratio=" + std::to_string(ratioQT));

        // Custom Scala (.scl) 5-note pentatonic
        const juce::String pentScl = "! pent.scl\n5-note JI Pentatonic\n5\n!\n9/8\n5/4\n3/2\n5/3\n2/1\n";
        const double c4_scl = measurePitch(4, 60, pentScl);
        const double d3_scl = measurePitch(4, 63, pentScl); // degree 3 = 3/2 = 1.5
        const double ratioScl = d3_scl / c4_scl;
        check(std::abs(ratioScl - 1.5) < 0.005, "Microtuning Custom .scl (3/2 fifth)",
              "ratio=" + std::to_string(ratioScl));
    }

    // ------------------------------------------------------------------------
    // 6. Generate Engine Across All 9 Sound Types
    // ------------------------------------------------------------------------
    {
        for (int t = 0; t < kNumSoundTypes; ++t) {
            XoxicoaSolenProcessor proc;
            GeneratorControls ctrl;
            ctrl.type = t;
            ctrl.mood = t % kNumSoundMoods;
            ctrl.brightness = 0.60f;
            ctrl.movement = 0.50f;
            ctrl.complexity = 0.55f;
            ctrl.weirdness = 0.25f;
            proc.setGeneratorControls(ctrl);

            auto stats = proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x501E4000ULL + static_cast<uint64_t>(t) * 777ULL);
            auto buf = renderNote(proc, (t == 0 ? 41 : 60), 0.9f, 48000.0, 0.5, 0.3);
            check(stats.succeeded && allFinite(buf) && computeRms(buf) > 0.01f,
                  std::string("Generate ") + soundTypeName(static_cast<SoundType>(t)),
                  "ms=" + std::to_string(static_cast<int>(stats.elapsedMs)) + " tried=" + std::to_string(stats.candidatesTried));
        }
    }

    // ------------------------------------------------------------------------
    // 7. Regressions: Variable Buffers, Sample Rates, Legacy State, CPU HQ/Eco
    // ------------------------------------------------------------------------
    {
        const int bufSizes[] = { 1, 7, 16, 64, 128, 256, 512, 1024 };
        bool allVarOk = true;
        for (int bs : bufSizes) {
            XoxicoaSolenProcessor proc;
            setParam(proc, ParamID::osc2Level, 0.4f);
            setParam(proc, ParamID::fxReverbOn, 1.0f);
            auto b = renderNote(proc, 60, 0.85f, 48000.0, 0.12, 0.08, bs);
            if (!allFinite(b) || computeRms(b) < 0.005f) allVarOk = false;
        }
        check(allVarOk, "Variable buffer sizes 1..1024");

        const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
        bool allSrOk = true;
        for (double sr : rates) {
            XoxicoaSolenProcessor proc;
            setParam(proc, ParamID::osc2Mode, 1.0f); // FM
            setParam(proc, ParamID::osc2Level, 0.4f);
            setParam(proc, ParamID::fxDelayOn, 1.0f);
            auto b = renderNote(proc, 60, 0.85f, sr, 0.12, 0.08, 256);
            if (!allFinite(b) || computeRms(b) < 0.005f) allSrOk = false;
        }
        check(allSrOk, "Sample rates 44.1..192 kHz");

        // Legacy v0.1.0 state fixture recall
        juce::File v1Fixture("/workspace/plugin/XoxicoaSolen/tests/fixtures/v0_1_0_state.bin");
        if (v1Fixture.existsAsFile()) {
            juce::MemoryBlock mb;
            v1Fixture.loadFileAsData(mb);
            XoxicoaSolenProcessor proc;
            proc.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
            auto b = renderNote(proc, 60, 0.9f, 48000.0, 0.3, 0.1);
            check(allFinite(b) && computeRms(b) > 0.02f, "Legacy v0.1.0 state fixture recall",
                  "RMS=" + std::to_string(computeRms(b)));
        }

        // 8-voice CPU benchmark (HQ vs Eco) on build server
        auto benchCpu = [](int qualityMode) {
            XoxicoaSolenProcessor proc;
            setParam(proc, ParamID::qualityMode, static_cast<float>(qualityMode));
            setParam(proc, ParamID::osc1Unison, 4.0f);
            setParam(proc, ParamID::osc2Mode, 1.0f);
            setParam(proc, ParamID::osc2Level, 0.45f);
            setParam(proc, ParamID::fxChorusOn, 1.0f);
            setParam(proc, ParamID::fxReverbOn, 1.0f);
            proc.prepareToPlay(48000.0, 256);

            juce::MidiBuffer midi;
            const int notes[8] = { 48, 52, 55, 60, 64, 67, 71, 74 };
            for (int n : notes) midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.85f), 0);

            juce::AudioBuffer<float> blk(2, 256);
            const auto t0 = std::chrono::steady_clock::now();
            const int blocks = 188; // ~1.0 second of audio at 48 kHz
            for (int b = 0; b < blocks; ++b) {
                blk.clear();
                juce::MidiBuffer emptyMidi;
                proc.processBlock(blk, b == 0 ? midi : emptyMidi);
            }
            const double elapsedSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const double audioSec = static_cast<double>(blocks * 256) / 48000.0;
            return (elapsedSec / audioSec) * 100.0;
        };
        const double cpuHQ = benchCpu(0);
        const double cpuEco = benchCpu(1);
        check(cpuHQ < 80.0 && cpuEco < 80.0, "8-voice CPU (build server, Osc1+Osc2+Chorus+Reverb)",
              "HQ=" + std::to_string(cpuHQ).substr(0, 5) + "% Eco=" + std::to_string(cpuEco).substr(0, 5) + "%");
    }

    // ------------------------------------------------------------------------
    // 8. Render 8 Stage 4 WAV Demos (48 kHz / 24-bit, matched loudness)
    // ------------------------------------------------------------------------
    {
        const juce::File demoDir("/workspace/plugin/solen-delivery/stage4");
        demoDir.createDirectory();

        auto renderMelody = [](XoxicoaSolenProcessor& proc, const std::vector<std::tuple<int, double, double, float>>& events, double totalSec) {
            const double sr = 48000.0;
            const int total = static_cast<int>(sr * totalSec);
            proc.prepareToPlay(sr, 256);
            juce::AudioBuffer<float> out(2, total);
            out.clear();
            int pos = 0;
            while (pos < total) {
                const int n = std::min(256, total - pos);
                juce::AudioBuffer<float> blk(2, n);
                blk.clear();
                juce::MidiBuffer midi;
                for (const auto& ev : events) {
                    const int note = std::get<0>(ev);
                    const int onPos = static_cast<int>(std::get<1>(ev) * sr);
                    const int offPos = static_cast<int>(std::get<2>(ev) * sr);
                    const float vel = std::get<3>(ev);
                    if (onPos >= pos && onPos < pos + n)
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, vel), onPos - pos);
                    if (offPos >= pos && offPos < pos + n)
                        midi.addEvent(juce::MidiMessage::noteOff(1, note), offPos - pos);
                }
                proc.processBlock(blk, midi);
                for (int ch = 0; ch < 2; ++ch) out.copyFrom(ch, pos, blk, ch, 0, n);
                pos += n;
            }
            return out;
        };

        // 01: FM Rage Lead
        {
            XoxicoaSolenProcessor p;
            setParam(p, ParamID::osc1Mode, 1.0f); // FM
            setParam(p, ParamID::osc1Table, 3.0f); // ratio 2.0
            setParam(p, ParamID::osc1WtPos, 0.65f);
            setParam(p, ParamID::osc1Unison, 3.0f);
            setParam(p, ParamID::osc1Detune, 14.0f);
            setParam(p, ParamID::fltCutoff, 5200.0f);
            setParam(p, ParamID::fltDrive, 0.55f);
            setParam(p, ParamID::fxDistOn, 1.0f); setParam(p, ParamID::fxDistDrive, 0.45f); setParam(p, ParamID::fxDistMix, 0.35f);
            setParam(p, ParamID::fxDelayOn, 1.0f); setParam(p, ParamID::fxDelaySync, 2.0f); setParam(p, ParamID::fxDelayMix, 0.24f);
            setParam(p, ParamID::fxReverbOn, 1.0f); setParam(p, ParamID::fxReverbMix, 0.20f);
            auto b = renderMelody(p, {
                {59, 0.0, 0.35, 0.9f}, {62, 0.38, 0.72, 0.85f}, {66, 0.75, 1.10, 0.95f},
                {64, 1.15, 1.50, 0.9f}, {62, 1.55, 1.90, 0.85f}, {59, 1.95, 2.55, 0.95f}
            }, 3.4);
            writeWav24(demoDir.getChildFile("01_FM_Rage_Lead.wav"), b, 48000.0);
        }

        // 02: Granular Dream Pad
        {
            XoxicoaSolenProcessor p;
            setParam(p, ParamID::osc1Mode, 2.0f); // Granular
            setParam(p, ParamID::osc1Table, 1.0f); // Glass Choir
            setParam(p, ParamID::osc1WtPos, 0.35f);
            setParam(p, ParamID::osc2Mode, 2.0f);
            setParam(p, ParamID::osc2Table, 5.0f); // Airy Formant
            setParam(p, ParamID::osc2Semi, 12.0f);
            setParam(p, ParamID::osc2Level, 0.55f);
            setParam(p, ParamID::noiseType, 2.0f); setParam(p, ParamID::noiseLevel, 0.08f);
            setParam(p, ParamID::env1Attack, 380.0f); setParam(p, ParamID::env1Sustain, 0.85f); setParam(p, ParamID::env1Release, 900.0f);
            setParam(p, ParamID::fxChorusOn, 1.0f); setParam(p, ParamID::fxChorusMix, 0.45f);
            setParam(p, ParamID::fxReverbOn, 1.0f); setParam(p, ParamID::fxReverbSize, 0.82f); setParam(p, ParamID::fxReverbMix, 0.45f);
            p.addOrUpdateModRoute(ModSource::Lfo1, ModDest::Osc1WtPos, 0.35f);
            auto b = renderMelody(p, {
                {59, 0.0, 2.6, 0.8f}, {62, 0.0, 2.6, 0.8f}, {66, 0.0, 2.6, 0.8f}, {69, 0.0, 2.6, 0.75f}
            }, 4.0);
            writeWav24(demoDir.getChildFile("02_Granular_Dream_Pad.wav"), b, 48000.0);
        }

        // 03: Sample Pluggnb Keys
        {
            XoxicoaSolenProcessor p;
            setParam(p, ParamID::osc1Mode, 3.0f); // Sample
            setParam(p, ParamID::osc1Table, 0.0f); // Ceramic Tine
            setParam(p, ParamID::osc1WtPos, 0.0f);
            setParam(p, ParamID::osc2Mode, 3.0f);
            setParam(p, ParamID::osc2Table, 1.0f); // Glass Choir
            setParam(p, ParamID::osc2Semi, 12.0f);
            setParam(p, ParamID::osc2Level, 0.32f);
            setParam(p, ParamID::env1Attack, 2.0f); setParam(p, ParamID::env1Decay, 950.0f); setParam(p, ParamID::env1Sustain, 0.35f); setParam(p, ParamID::env1Release, 450.0f);
            setParam(p, ParamID::fxChorusOn, 1.0f); setParam(p, ParamID::fxChorusMix, 0.30f);
            setParam(p, ParamID::fxReverbOn, 1.0f); setParam(p, ParamID::fxReverbMix, 0.32f);
            auto b = renderMelody(p, {
                {57, 0.0, 1.3, 0.82f}, {60, 0.02, 1.3, 0.82f}, {64, 0.04, 1.3, 0.80f}, {67, 0.06, 1.3, 0.78f},
                {55, 1.4, 2.7, 0.82f}, {59, 1.42, 2.7, 0.82f}, {62, 1.44, 2.7, 0.80f}, {66, 1.46, 2.7, 0.78f}
            }, 3.6);
            writeWav24(demoDir.getChildFile("03_Sample_Pluggnb_Keys.wav"), b, 48000.0);
        }

        // 04: Physical Modeling Ceramic Pluck
        {
            XoxicoaSolenProcessor p;
            setParam(p, ParamID::osc1Mode, 4.0f); // Physical Model
            setParam(p, ParamID::osc1Table, 5.0f);
            setParam(p, ParamID::osc1WtPos, 0.68f);
            setParam(p, ParamID::subLevel, 0.0f);
            setParam(p, ParamID::fltCutoff, 9500.0f);
            setParam(p, ParamID::env1Attack, 1.0f); setParam(p, ParamID::env1Decay, 520.0f); setParam(p, ParamID::env1Sustain, 0.1f); setParam(p, ParamID::env1Release, 320.0f);
            setParam(p, ParamID::fxDelayOn, 1.0f); setParam(p, ParamID::fxDelaySync, 3.0f); setParam(p, ParamID::fxDelayMix, 0.28f);
            setParam(p, ParamID::fxReverbOn, 1.0f); setParam(p, ParamID::fxReverbMix, 0.26f);
            auto b = renderMelody(p, {
                {64, 0.0, 0.25, 0.9f}, {67, 0.28, 0.52, 0.85f}, {71, 0.56, 0.82, 0.92f},
                {76, 0.84, 1.15, 0.95f}, {71, 1.18, 1.45, 0.85f}, {67, 1.48, 1.85, 0.88f}, {64, 1.88, 2.35, 0.9f}
            }, 3.4);
            writeWav24(demoDir.getChildFile("04_PhysModel_Ceramic_Pluck.wav"), b, 48000.0);
        }

        // 05: Reorderable FX Chain Demo
        {
            XoxicoaSolenProcessor p;
            setParam(p, ParamID::osc1Table, 2.0f); setParam(p, ParamID::osc1Unison, 3.0f);
            setParam(p, ParamID::fxDistOn, 1.0f); setParam(p, ParamID::fxDistDrive, 0.70f); setParam(p, ParamID::fxDistMix, 0.75f);
            setParam(p, ParamID::fxPhaserOn, 1.0f); setParam(p, ParamID::fxPhaserMix, 0.45f);
            setParam(p, ParamID::fxReverbOn, 1.0f); setParam(p, ParamID::fxReverbSize, 0.75f); setParam(p, ParamID::fxReverbMix, 0.50f);
            p.setFxOrder({ 4, 0, 2, 1, 3, 5, 6 }); // Reverb -> Distortion -> Phaser (shoegaze/rage wash)
            auto b = renderMelody(p, {
                {55, 0.0, 0.9, 0.9f}, {58, 1.0, 1.9, 0.9f}, {62, 2.0, 2.9, 0.9f}
            }, 3.8);
            writeWav24(demoDir.getChildFile("05_Reorderable_FX_Chain.wav"), b, 48000.0);
        }

        // 06: ModMatrix Evolving Bass
        {
            XoxicoaSolenProcessor p;
            setParam(p, ParamID::osc1Table, 6.0f); setParam(p, ParamID::osc1WtPos, 0.35f);
            setParam(p, ParamID::osc2Mode, 1.0f); setParam(p, ParamID::osc2Level, 0.45f); setParam(p, ParamID::osc2Semi, -12.0f);
            setParam(p, ParamID::subLevel, 0.65f);
            setParam(p, ParamID::voiceMode, 2.0f); setParam(p, ParamID::glideMs, 75.0f);
            setParam(p, ParamID::fltCutoff, 900.0f); setParam(p, ParamID::fltDrive, 0.55f);
            setParam(p, ParamID::lfo1Rate, 2.8f); setParam(p, ParamID::lfo2Rate, 0.6f);
            p.addOrUpdateModRoute(ModSource::Lfo1, ModDest::FilterCutoff, 0.48f);
            p.addOrUpdateModRoute(ModSource::Lfo2, ModDest::Osc1WtPos, 0.55f);
            p.addOrUpdateModRoute(ModSource::Env3, ModDest::Osc2WtPos, 0.60f);
            setParam(p, ParamID::fxCompOn, 1.0f);
            auto b = renderMelody(p, {
                {38, 0.0, 1.1, 0.95f}, {45, 0.95, 1.9, 0.90f}, {41, 1.80, 2.8, 0.95f}
            }, 3.3);
            writeWav24(demoDir.getChildFile("06_ModMatrix_Evolving_Bass.wav"), b, 48000.0);
        }

        // 07 & 08: Unedited Generate Stage 4 Demos (808 & Bell)
        {
            XoxicoaSolenProcessor p808;
            GeneratorControls c; c.type = static_cast<int>(SoundType::S808); c.mood = static_cast<int>(SoundMood::Rage);
            p808.setGeneratorControls(c);
            p808.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x501E48080001ULL);
            auto b = renderMelody(p808, {
                {41, 0.0, 0.85, 0.95f}, {41, 0.95, 1.55, 0.95f}, {44, 1.65, 2.45, 0.95f}, {39, 2.55, 3.35, 0.95f}
            }, 3.8);
            writeWav24(demoDir.getChildFile("07_Generate_808_Unedited.wav"), b, 48000.0);
        }
        {
            XoxicoaSolenProcessor pBell;
            GeneratorControls c; c.type = static_cast<int>(SoundType::Bell); c.mood = static_cast<int>(SoundMood::Pluggnb);
            pBell.setGeneratorControls(c);
            pBell.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x501E4B311002ULL);
            auto b = renderMelody(pBell, {
                {69, 0.0, 0.5, 0.88f}, {72, 0.55, 1.05, 0.85f}, {76, 1.1, 1.7, 0.92f}, {79, 1.75, 2.6, 0.90f}
            }, 3.6);
            writeWav24(demoDir.getChildFile("08_Generate_Bell_Unedited.wav"), b, 48000.0);
        }
        std::cout << "Rendered 8 Stage 4 WAV demos to /workspace/plugin/solen-delivery/stage4/\n";
    }

    std::cout << "\nSummary: " << gPass << " passed, " << gFail << " failed.\n";
    return (gFail == 0) ? 0 : 1;
}
