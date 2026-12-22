#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace solen {

// Permanent parameter IDs — never rename or remove across Stages 1-6 so saved projects always recall cleanly.
namespace ParamID {
// Stage 1 (permanent, unchanged)
inline constexpr const char* osc1Wave       = "osc1_wave";
inline constexpr const char* osc1Detune     = "osc1_detune";
inline constexpr const char* osc1Level      = "osc1_level";
inline constexpr const char* subLevel       = "sub_level";

inline constexpr const char* fltCutoff      = "flt_cutoff";
inline constexpr const char* fltReso        = "flt_reso";
inline constexpr const char* fltEnvAmt      = "flt_env_amt";

inline constexpr const char* env1Attack     = "env1_attack";
inline constexpr const char* env1Decay      = "env1_decay";
inline constexpr const char* env1Sustain    = "env1_sustain";
inline constexpr const char* env1Release    = "env1_release";

inline constexpr const char* voiceMode      = "voice_mode";
inline constexpr const char* glideMs        = "glide_ms";
inline constexpr const char* pitchBendRange = "pitch_bend_range";
inline constexpr const char* velSens        = "vel_sens";
inline constexpr const char* masterGain     = "master_gain";

// Stage 2 additions (permanent, unchanged)
inline constexpr const char* osc1Table      = "osc1_table";
inline constexpr const char* osc1WtPos      = "osc1_wt_pos";
inline constexpr const char* osc1Unison     = "osc1_unison";
inline constexpr const char* osc1Width      = "osc1_width";

inline constexpr const char* fltType        = "flt_type";
inline constexpr const char* fltSplitMode   = "flt_split_mode";
inline constexpr const char* fltDrive       = "flt_drive";

inline constexpr const char* env2Attack     = "env2_attack";
inline constexpr const char* env2Decay      = "env2_decay";
inline constexpr const char* env2Sustain    = "env2_sustain";
inline constexpr const char* env2Release    = "env2_release";

inline constexpr const char* punchAmt       = "punch_amt";
inline constexpr const char* punchDecay     = "punch_decay";

inline constexpr const char* qualityMode    = "quality_mode";

// Stage 3 additions (Generate Engine internal mod + custom WT switch + 4 Macros)
inline constexpr const char* osc1WtSource   = "osc1_wt_source";
inline constexpr const char* lfo1Shape      = "lfo1_shape";
inline constexpr const char* lfo1Rate       = "lfo1_rate";
inline constexpr const char* lfo1ToWt       = "lfo1_to_wt";
inline constexpr const char* lfo1ToCut      = "lfo1_to_cut";
inline constexpr const char* env2ToWt       = "env2_to_wt";

inline constexpr const char* macro1         = "macro_1";
inline constexpr const char* macro2         = "macro_2";
inline constexpr const char* macro3         = "macro_3";
inline constexpr const char* macro4         = "macro_4";
} // namespace ParamID

enum class WaveShape   : int { Sine = 0, Triangle = 1, Saw = 2, Square = 3 };
enum class VoiceMode   : int { Poly = 0, Mono = 1, Legato = 2 };
enum class FilterType  : int { Ladder24 = 0, SVF_LP = 1, SVF_BP = 2, SVF_HP = 3, SplitFold = 4 };
enum class SplitMode   : int { Wavefold = 0, TubeClip = 1, AirSmear = 2 };
enum class QualityMode : int { HQ = 0, Eco = 1 };
enum class WtSource    : int { Bank = 0, Generated = 1 };
enum class LfoShape    : int { Sine = 0, Triangle = 1, Saw = 2, Drift = 3 };

enum class SoundType : int {
    S808 = 0, Bass = 1, Lead = 2, Pad = 3, Pluck = 4, Keys = 5, Bell = 6, Texture = 7, FX = 8
};
inline constexpr int kNumSoundTypes = 9;

enum class SoundMood : int {
    Rage = 0, Pluggnb = 1, Dark = 2, Bright = 3, Dreamy = 4, Gritty = 5
};
inline constexpr int kNumSoundMoods = 6;

inline const char* soundTypeName(SoundType t) noexcept
{
    static constexpr const char* kNames[kNumSoundTypes] = {
        "808", "Bass", "Lead", "Pad", "Pluck", "Keys", "Bell", "Texture", "FX"
    };
    const int idx = std::clamp(static_cast<int>(t), 0, kNumSoundTypes - 1);
    return kNames[idx];
}

inline const char* soundMoodName(SoundMood m) noexcept
{
    static constexpr const char* kNames[kNumSoundMoods] = {
        "Rage", "Pluggnb", "Dark", "Bright", "Dreamy", "Gritty"
    };
    const int idx = std::clamp(static_cast<int>(m), 0, kNumSoundMoods - 1);
    return kNames[idx];
}

inline juce::String formatHz(float v, int)
{
    if (v >= 1000.0f)
        return juce::String(v * 0.001f, v >= 10000.0f ? 1 : 2) + " kHz";
    return juce::String(v, v >= 100.0f ? 0 : 1) + " Hz";
}

inline juce::String formatLfoHz(float v, int)
{
    return juce::String(v, v >= 10.0f ? 1 : 2) + " Hz";
}

inline juce::String formatMs(float v, int)
{
    if (v >= 1000.0f)
        return juce::String(v * 0.001f, 2) + " s";
    return juce::String(v, v >= 100.0f ? 0 : 1) + " ms";
}

inline juce::String formatPct(float v, int)
{
    return juce::String(static_cast<int>(std::round(v * 100.0f))) + "%";
}

inline juce::String formatSignedPct(float v, int)
{
    const int pct = static_cast<int>(std::round(v * 100.0f));
    return (pct > 0 ? "+" : "") + juce::String(pct) + "%";
}

inline juce::String formatDb(float v, int)
{
    return (v > 0.0f ? "+" : "") + juce::String(v, 1) + " dB";
}

inline juce::String formatCents(float v, int)
{
    return juce::String(v, 1) + " ct";
}

inline juce::String formatSemitones(float v, int)
{
    return juce::String(v, 1) + " st";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    // --- Stage 1 parameters (IDs, ranges, types, and choice lists preserved exactly) ---
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc1Wave, 1 }, "Osc 1 Wave",
        juce::StringArray{ "Sine", "Triangle", "Saw", "Square" }, 2));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc1Detune, 1 }, "Osc 1 Detune",
        juce::NormalisableRange<float>(0.0f, 40.0f, 0.01f, 0.6f), 6.0f,
        juce::AudioParameterFloatAttributes().withLabel("ct").withStringFromValueFunction(formatCents)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc1Level, 1 }, "Osc 1 Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.80f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::subLevel, 1 }, "Sub Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltCutoff, 1 }, "Filter Cutoff",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 0.1f, 0.25f), 4200.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction(formatHz)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltReso, 1 }, "Filter Resonance",
        juce::NormalisableRange<float>(0.0f, 0.90f, 0.001f), 0.15f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltEnvAmt, 1 }, "Filter Env Amt",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.35f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Attack, 1 }, "Amp Attack",
        juce::NormalisableRange<float>(0.5f, 2000.0f, 0.1f, 0.3f), 3.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Decay, 1 }, "Amp Decay",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 280.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Sustain, 1 }, "Amp Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.65f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Release, 1 }, "Amp Release",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 180.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::voiceMode, 1 }, "Voice Mode",
        juce::StringArray{ "Poly", "Mono", "Legato" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::glideMs, 1 }, "Glide",
        juce::NormalisableRange<float>(0.0f, 500.0f, 0.1f, 0.4f), 45.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::pitchBendRange, 1 }, "Bend Range",
        1, 24, 12,
        juce::AudioParameterIntAttributes().withLabel("st").withStringFromValueFunction(
            [](int v, int) { return juce::String(v) + " st"; })));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::velSens, 1 }, "Velocity Sens",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.70f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::masterGain, 1 }, "Master Gain",
        juce::NormalisableRange<float>(-24.0f, 6.0f, 0.05f), -3.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDb)));

    // --- Stage 2 parameters (IDs, ranges, types, and choice lists preserved exactly) ---
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc1Table, 2 }, "Osc 1 Table",
        juce::StringArray{
            "Classic", "Solen Formant", "Rage Saw", "Sub 808",
            "Plugg Bell", "Hollow Glass", "Metallic Fold", "Digital Grit"
        }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc1WtPos, 2 }, "Osc 1 WT Pos",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::osc1Unison, 2 }, "Osc 1 Unison",
        1, 7, 2,
        juce::AudioParameterIntAttributes().withLabel("v").withStringFromValueFunction(
            [](int v, int) { return juce::String(v) + (v == 1 ? " voice" : " voices"); })));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc1Width, 2 }, "Osc 1 Width",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::fltType, 2 }, "Filter Type",
        juce::StringArray{ "Ladder 24dB", "SVF LP 12dB", "SVF BP 12dB", "SVF HP 12dB", "Split-Fold" }, 4));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::fltSplitMode, 2 }, "Split-Fold Mode",
        juce::StringArray{ "Wavefold", "Tube Clip", "Air Smear" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltDrive, 2 }, "Filter Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env2Attack, 2 }, "Filter Attack",
        juce::NormalisableRange<float>(0.5f, 2000.0f, 0.1f, 0.3f), 5.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env2Decay, 2 }, "Filter Decay",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 320.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env2Sustain, 2 }, "Filter Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env2Release, 2 }, "Filter Release",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 200.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::punchAmt, 2 }, "808 Punch",
        juce::NormalisableRange<float>(0.0f, 36.0f, 0.1f, 0.6f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("st").withStringFromValueFunction(formatSemitones)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::punchDecay, 2 }, "Punch Decay",
        juce::NormalisableRange<float>(5.0f, 250.0f, 0.1f, 0.4f), 38.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::qualityMode, 2 }, "Quality Mode",
        juce::StringArray{ "HQ (2x OS)", "Eco (1x)" }, 0));

    // --- Stage 3 parameters (Generate Engine mod + Custom WT + 4 Named Macros) ---
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc1WtSource, 3 }, "WT Source",
        juce::StringArray{ "Bank", "Generated" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::lfo1Shape, 3 }, "LFO Shape",
        juce::StringArray{ "Sine", "Triangle", "Saw", "Drift" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo1Rate, 3 }, "LFO Rate",
        juce::NormalisableRange<float>(0.05f, 16.0f, 0.01f, 0.35f), 1.50f,
        juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction(formatLfoHz)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo1ToWt, 3 }, "LFO -> WT",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo1ToCut, 3 }, "LFO -> Cut",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env2ToWt, 3 }, "Env2 -> WT",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro1, 3 }, "Macro 1",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro2, 3 }, "Macro 2",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro3, 3 }, "Macro 3",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro4, 3 }, "Macro 4",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    return { p.begin(), p.end() };
}

} // namespace solen
