#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace solen {

enum class ModSource : int {
    Env1 = 0,
    Env2 = 1,
    Env3 = 2,
    Lfo1 = 3,
    Lfo2 = 4,
    Macro1 = 5,
    Macro2 = 6,
    Macro3 = 7,
    Macro4 = 8,
    Velocity = 9,
    Random = 10
};
inline constexpr int kNumModSources = 11;

inline const char* modSourceName(ModSource s) noexcept
{
    static constexpr const char* kNames[kNumModSources] = {
        "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2",
        "M1", "M2", "M3", "M4", "VEL", "RAND"
    };
    const int idx = std::clamp(static_cast<int>(s), 0, kNumModSources - 1);
    return kNames[idx];
}

enum class ModDest : int {
    None = 0,
    Osc1WtPos = 1,
    Osc1Pitch = 2,
    Osc1Level = 3,
    Osc1Detune = 4,
    Osc2WtPos = 5,
    Osc2Pitch = 6,
    Osc2Level = 7,
    Osc3WtPos = 8,
    Osc3Pitch = 9,
    Osc3Level = 10,
    SubLevel = 11,
    NoiseLevel = 12,
    FilterCutoff = 13,
    FilterReso = 14,
    FilterDrive = 15,
    Pan = 16,
    MasterGain = 17,
    Lfo1Rate = 18,
    Lfo2Rate = 19,
    FxDistDrive = 20,
    FxChorusMix = 21,
    FxDelayMix = 22,
    FxReverbMix = 23
};
inline constexpr int kNumModDests = 24;

inline const char* modDestName(ModDest d) noexcept
{
    static constexpr const char* kNames[kNumModDests] = {
        "None",
        "Osc1 Pos", "Osc1 Pitch", "Osc1 Level", "Osc1 Detune",
        "Osc2 Pos", "Osc2 Pitch", "Osc2 Level",
        "Osc3 Pos", "Osc3 Pitch", "Osc3 Level",
        "Sub Level", "Noise Level",
        "Filter Cut", "Filter Reso", "Filter Drive",
        "Voice Pan", "Master Gain",
        "LFO1 Rate", "LFO2 Rate",
        "Dist Drive", "Chorus Mix", "Delay Mix", "Reverb Mix"
    };
    const int idx = std::clamp(static_cast<int>(d), 0, kNumModDests - 1);
    return kNames[idx];
}

struct ModRoute {
    ModSource source = ModSource::Lfo1;
    ModDest dest = ModDest::None;
    float depth = 0.0f; // bipolar [-1.0, +1.0]
    bool enabled = true;
};

inline constexpr int kMaxModRoutes = 24;

// Tempo-sync divisions for LFOs and Delay
enum class SyncDiv : int {
    Free = 0,
    Div1_16 = 1,
    Div1_8 = 2,
    Div1_8D = 3,
    Div1_4 = 4,
    Div1_4D = 5,
    Div1_2 = 6,
    Div1_1 = 7,
    Div2_1 = 8
};
inline constexpr int kNumSyncDivs = 9;

inline const char* syncDivName(SyncDiv d) noexcept
{
    static constexpr const char* kNames[kNumSyncDivs] = {
        "Hz", "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/1", "2/1"
    };
    const int idx = std::clamp(static_cast<int>(d), 0, kNumSyncDivs - 1);
    return kNames[idx];
}

// Convert SyncDiv + BPM to frequency in Hz (for LFOs).
inline float syncDivToHz(int syncDiv, float freeHz, double bpm) noexcept
{
    if (syncDiv <= 0)
        return std::clamp(freeHz, 0.02f, 40.0f);

    const double safeBpm = std::clamp(bpm, 20.0, 300.0);
    const double beatsPerSec = safeBpm / 60.0;
    // Beats per cycle: 1/4 = 1 beat, 1/8 = 0.5, 1/16 = 0.25, 1/8D = 0.75, 1/4D = 1.5, 1/2 = 2, 1/1 = 4, 2/1 = 8
    static constexpr double kBeats[kNumSyncDivs] = {
        1.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0, 8.0
    };
    const int idx = std::clamp(syncDiv, 1, kNumSyncDivs - 1);
    return static_cast<float>(std::clamp(beatsPerSec / kBeats[idx], 0.02, 40.0));
}

// Convert SyncDiv + BPM to delay time in seconds.
inline float syncDivToSeconds(int syncDiv, float freeMs, double bpm) noexcept
{
    if (syncDiv <= 0)
        return std::clamp(freeMs * 0.001f, 0.005f, 1.5f);

    const double safeBpm = std::clamp(bpm, 20.0, 300.0);
    const double secPerBeat = 60.0 / safeBpm;
    static constexpr double kBeats[kNumSyncDivs] = {
        1.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0, 8.0
    };
    const int idx = std::clamp(syncDiv, 1, kNumSyncDivs - 1);
    return static_cast<float>(std::clamp(secPerBeat * kBeats[idx], 0.005, 1.8));
}

// Per-sample accumulated modulation offsets for a single voice.
struct ModOffsets {
    std::array<float, kNumModDests> vals{};

    void clear() noexcept { vals.fill(0.0f); }
    float get(ModDest d) const noexcept { return vals[static_cast<size_t>(d)]; }
    void add(ModDest d, float v) noexcept { vals[static_cast<size_t>(d)] += v; }
};

} // namespace solen
