#pragma once
#include "../Source/PluginProcessor.h"
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#include <sys/resource.h>

namespace solen_bench {

inline void setParamPlain(XoxicoaSolenProcessor& proc, const char* id, float plain)
{
    if (auto* p = proc.getAPVTS().getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(plain));
}

struct CpuResult {
    std::string name;
    double hqPct = 0.0;
    double ecoPct = 0.0;
};

inline double measureCpu8Voices(XoxicoaSolenProcessor& proc, bool ecoMode, double sr = 44100.0, int blk = 256, int numBlocks = 512)
{
    setParamPlain(proc, solen::ParamID::qualityMode, ecoMode ? 1.0f : 0.0f);
    proc.prepareToPlay(sr, blk);

    juce::AudioBuffer<float> buf(2, blk);
    juce::MidiBuffer midi;
    const int chord[8] = { 48, 52, 55, 59, 60, 64, 67, 71 };
    for (int n : chord)
        midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.85f), 0);

    // Warm up 16 blocks
    buf.clear();
    proc.processBlock(buf, midi);
    midi.clear();
    for (int b = 0; b < 15; ++b) {
        buf.clear();
        proc.processBlock(buf, midi);
    }

    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < numBlocks; ++b) {
        buf.clear();
        proc.processBlock(buf, midi);
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double elapsedSec = std::chrono::duration<double>(t1 - t0).count();
    const double audioSec = static_cast<double>(numBlocks * blk) / sr;
    return (elapsedSec / audioSec) * 100.0;
}

inline double getPeakRssMb()
{
    struct rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    return static_cast<double>(ru.ru_maxrss) / 1024.0;
}

inline std::vector<CpuResult> runAllBenchmarks()
{
    using namespace solen::ParamID;
    std::vector<CpuResult> results;

    // 1. Stage 2 workload (1x unison, Split-Fold, no FX)
    {
        XoxicoaSolenProcessor proc;
        setParamPlain(proc, osc1Mode, 0.0f);
        setParamPlain(proc, osc1Table, 1.0f);
        setParamPlain(proc, osc1Unison, 1.0f);
        setParamPlain(proc, fltType, 4.0f);
        setParamPlain(proc, fltDrive, 0.35f);
        setParamPlain(proc, fltReso, 0.25f);
        setParamPlain(proc, env1Sustain, 0.85f);
        results.push_back({ "Stage 2 (8v, 1x uni, Split-Fold)", measureCpu8Voices(proc, false), measureCpu8Voices(proc, true) });
    }

    // 2. Stage 3 workload (Generated WT + LFO + Macros)
    {
        XoxicoaSolenProcessor proc;
        proc.seedEditableWavetableFromBank(1);
        setParamPlain(proc, osc1Unison, 3.0f);
        setParamPlain(proc, osc1Detune, 14.0f);
        setParamPlain(proc, lfo1ToWt, 0.4f);
        setParamPlain(proc, lfo1ToCut, 0.3f);
        setParamPlain(proc, env2ToWt, 0.3f);
        setParamPlain(proc, macro1, 0.72f);
        setParamPlain(proc, macro2, 0.65f);
        setParamPlain(proc, env1Sustain, 0.85f);
        results.push_back({ "Stage 3 (8v, 3x uni, CustomWT+LFO+Macros)", measureCpu8Voices(proc, false), measureCpu8Voices(proc, true) });
    }

    // 3. Stage 4 workload (Osc1+Osc2+Chorus+Reverb)
    {
        XoxicoaSolenProcessor proc;
        setParamPlain(proc, osc1Mode, 0.0f);
        setParamPlain(proc, osc1Unison, 3.0f);
        setParamPlain(proc, osc2Mode, 1.0f);
        setParamPlain(proc, osc2Level, 0.6f);
        setParamPlain(proc, osc2Unison, 2.0f);
        setParamPlain(proc, fxChorusOn, 1.0f);
        setParamPlain(proc, fxReverbOn, 1.0f);
        setParamPlain(proc, env1Sustain, 0.85f);
        results.push_back({ "Stage 4 (8v, Osc1+Osc2+Chorus+Reverb)", measureCpu8Voices(proc, false), measureCpu8Voices(proc, true) });
    }

    // 4. Stage 5 workload (Factory preset #36 "Glokk Fang Saw")
    {
        XoxicoaSolenProcessor proc;
        proc.loadFactoryPreset(36);
        setParamPlain(proc, env1Sustain, 0.85f);
        results.push_back({ "Stage 5 (8v, Preset #36 Glokk Fang Saw)", measureCpu8Voices(proc, false), measureCpu8Voices(proc, true) });
    }

    // 5-9. All 5 Oscillator Modes (8v, 3x unison where applicable)
    const char* modeNames[5] = {
        "Osc Mode: Wavetable (8v, 3x uni)",
        "Osc Mode: FM (8v, 3x uni)",
        "Osc Mode: Granular (8v)",
        "Osc Mode: Sample (8v, 3x uni)",
        "Osc Mode: Physical Modeling (8v)"
    };
    for (int m = 0; m < 5; ++m) {
        XoxicoaSolenProcessor proc;
        setParamPlain(proc, osc1Mode, static_cast<float>(m));
        setParamPlain(proc, osc1Unison, (m == 2 || m == 4) ? 1.0f : 3.0f);
        setParamPlain(proc, osc1Detune, 12.0f);
        setParamPlain(proc, osc1WtPos, 0.45f);
        setParamPlain(proc, env1Sustain, 0.85f);
        results.push_back({ modeNames[m], measureCpu8Voices(proc, false), measureCpu8Voices(proc, true) });
    }

    // 10. Full 7-FX Rack (8v, all 7 FX ON)
    {
        XoxicoaSolenProcessor proc;
        setParamPlain(proc, osc1Mode, 0.0f);
        setParamPlain(proc, osc1Unison, 3.0f);
        setParamPlain(proc, osc2Level, 0.45f);
        setParamPlain(proc, fxDistOn, 1.0f);
        setParamPlain(proc, fxChorusOn, 1.0f);
        setParamPlain(proc, fxPhaserOn, 1.0f);
        setParamPlain(proc, fxDelayOn, 1.0f);
        setParamPlain(proc, fxReverbOn, 1.0f);
        setParamPlain(proc, fxEqOn, 1.0f);
        setParamPlain(proc, fxCompOn, 1.0f);
        setParamPlain(proc, env1Sustain, 0.85f);
        results.push_back({ "Full 7-FX Rack (8v, all 7 FX ON)", measureCpu8Voices(proc, false), measureCpu8Voices(proc, true) });
    }

    return results;
}

} // namespace solen_bench
