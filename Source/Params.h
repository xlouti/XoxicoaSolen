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

// Stage 3 additions (permanent, unchanged)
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

// Stage 4 additions (all default neutral/off so legacy v0.1/v0.2/v0.3 projects recall identically)
inline constexpr const char* osc1Mode       = "osc1_mode";
inline constexpr const char* osc1Semi       = "osc1_semi";

inline constexpr const char* osc2Mode       = "osc2_mode";
inline constexpr const char* osc2Table      = "osc2_table";
inline constexpr const char* osc2WtPos      = "osc2_wt_pos";
inline constexpr const char* osc2Semi       = "osc2_semi";
inline constexpr const char* osc2Detune     = "osc2_detune";
inline constexpr const char* osc2Unison     = "osc2_unison";
inline constexpr const char* osc2Width      = "osc2_width";
inline constexpr const char* osc2Level      = "osc2_level";

inline constexpr const char* osc3Mode       = "osc3_mode";
inline constexpr const char* osc3Table      = "osc3_table";
inline constexpr const char* osc3WtPos      = "osc3_wt_pos";
inline constexpr const char* osc3Semi       = "osc3_semi";
inline constexpr const char* osc3Detune     = "osc3_detune";
inline constexpr const char* osc3Unison     = "osc3_unison";
inline constexpr const char* osc3Width      = "osc3_width";
inline constexpr const char* osc3Level      = "osc3_level";

inline constexpr const char* noiseType      = "noise_type";
inline constexpr const char* noiseLevel     = "noise_level";
inline constexpr const char* noiseTone      = "noise_tone";

inline constexpr const char* env3Attack     = "env3_attack";
inline constexpr const char* env3Decay      = "env3_decay";
inline constexpr const char* env3Sustain    = "env3_sustain";
inline constexpr const char* env3Release    = "env3_release";

inline constexpr const char* lfo1Sync       = "lfo1_sync";
inline constexpr const char* lfo2Shape      = "lfo2_shape";
inline constexpr const char* lfo2Rate       = "lfo2_rate";
inline constexpr const char* lfo2Sync       = "lfo2_sync";
inline constexpr const char* randLock       = "rand_lock";

// Reorderable 7-effect rack
inline constexpr const char* fxDistOn       = "fx_dist_on";
inline constexpr const char* fxDistType     = "fx_dist_type";
inline constexpr const char* fxDistDrive    = "fx_dist_drive";
inline constexpr const char* fxDistTone     = "fx_dist_tone";
inline constexpr const char* fxDistMix      = "fx_dist_mix";

inline constexpr const char* fxChorusOn     = "fx_chorus_on";
inline constexpr const char* fxChorusRate   = "fx_chorus_rate";
inline constexpr const char* fxChorusDepth  = "fx_chorus_depth";
inline constexpr const char* fxChorusMix    = "fx_chorus_mix";

inline constexpr const char* fxPhaserOn     = "fx_phaser_on";
inline constexpr const char* fxPhaserRate   = "fx_phaser_rate";
inline constexpr const char* fxPhaserDepth  = "fx_phaser_depth";
inline constexpr const char* fxPhaserFb     = "fx_phaser_fb";
inline constexpr const char* fxPhaserMix    = "fx_phaser_mix";

inline constexpr const char* fxDelayOn      = "fx_delay_on";
inline constexpr const char* fxDelaySync    = "fx_delay_sync";
inline constexpr const char* fxDelayTime    = "fx_delay_time";
inline constexpr const char* fxDelayFb      = "fx_delay_fb";
inline constexpr const char* fxDelayTone    = "fx_delay_tone";
inline constexpr const char* fxDelayMix     = "fx_delay_mix";

inline constexpr const char* fxReverbOn     = "fx_reverb_on";
inline constexpr const char* fxReverbSize   = "fx_reverb_size";
inline constexpr const char* fxReverbDamp   = "fx_reverb_damp";
inline constexpr const char* fxReverbMix    = "fx_reverb_mix";

inline constexpr const char* fxEqOn         = "fx_eq_on";
inline constexpr const char* fxEqLow        = "fx_eq_low";
inline constexpr const char* fxEqMid        = "fx_eq_mid";
inline constexpr const char* fxEqHigh       = "fx_eq_high";

inline constexpr const char* fxCompOn       = "fx_comp_on";
inline constexpr const char* fxCompThresh   = "fx_comp_thresh";
inline constexpr const char* fxCompRatio    = "fx_comp_ratio";
inline constexpr const char* fxCompMakeup   = "fx_comp_makeup";
inline constexpr const char* fxCompMix      = "fx_comp_mix";

// Microtuning
inline constexpr const char* tuningMode     = "tuning_mode";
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

inline juce::String formatRatio(float v, int)
{
    return juce::String(v, 1) + ":1";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    const juce::StringArray kTableNames {
        "Classic", "Solen Formant", "Rage Saw", "Sub 808",
        "Plugg Bell", "Hollow Glass", "Metallic Fold", "Digital Grit"
    };
    const juce::StringArray kOscModeNames {
        "Wavetable", "FM", "Granular", "Sample", "Phys Model"
    };
    const juce::StringArray kSyncDivNames {
        "Hz", "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/1", "2/1"
    };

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
        juce::ParameterID{ ParamID::osc1Table, 2 }, "Osc 1 Table", kTableNames, 0));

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
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.05f, 0.65f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("st").withStringFromValueFunction(formatSemitones)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::punchDecay, 2 }, "Punch Decay",
        juce::NormalisableRange<float>(8.0f, 200.0f, 0.1f, 0.45f), 38.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::qualityMode, 2 }, "Engine Quality",
        juce::StringArray{ "HQ (2x OS)", "Eco (1x)" }, 0));

    // --- Stage 3 parameters (IDs, ranges, types preserved exactly) ---
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc1WtSource, 3 }, "Osc 1 WT Source",
        juce::StringArray{ "Bank", "Generated" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::lfo1Shape, 3 }, "LFO 1 Shape",
        juce::StringArray{ "Sine", "Triangle", "Saw", "Drift" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo1Rate, 3 }, "LFO 1 Rate",
        juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.35f), 1.5f,
        juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction(formatLfoHz)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo1ToWt, 3 }, "LFO 1 -> WT",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo1ToCut, 3 }, "LFO 1 -> Cut",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env2ToWt, 3 }, "Env 2 -> WT",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatSignedPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro1, 3 }, "Macro 1",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro2, 3 }, "Macro 2",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro3, 3 }, "Macro 3",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::macro4, 3 }, "Macro 4",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    // --- Stage 4 parameters (all neutral/off defaults for legacy state compatibility) ---
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc1Mode, 4 }, "Osc 1 Mode", kOscModeNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::osc1Semi, 4 }, "Osc 1 Semi", -24, 24, 0));

    // Osc 2
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc2Mode, 4 }, "Osc 2 Mode", kOscModeNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc2Table, 4 }, "Osc 2 Table", kTableNames, 1));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc2WtPos, 4 }, "Osc 2 Pos",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::osc2Semi, 4 }, "Osc 2 Semi", -24, 24, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc2Detune, 4 }, "Osc 2 Detune",
        juce::NormalisableRange<float>(0.0f, 40.0f, 0.01f, 0.6f), 8.0f,
        juce::AudioParameterFloatAttributes().withLabel("ct").withStringFromValueFunction(formatCents)));
    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::osc2Unison, 4 }, "Osc 2 Unison", 1, 5, 1));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc2Width, 4 }, "Osc 2 Width",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.80f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc2Level, 4 }, "Osc 2 Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    // Osc 3
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc3Mode, 4 }, "Osc 3 Mode", kOscModeNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc3Table, 4 }, "Osc 3 Table", kTableNames, 4));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc3WtPos, 4 }, "Osc 3 Pos",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::osc3Semi, 4 }, "Osc 3 Semi", -24, 24, 12));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc3Detune, 4 }, "Osc 3 Detune",
        juce::NormalisableRange<float>(0.0f, 40.0f, 0.01f, 0.6f), 6.0f,
        juce::AudioParameterFloatAttributes().withLabel("ct").withStringFromValueFunction(formatCents)));
    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::osc3Unison, 4 }, "Osc 3 Unison", 1, 5, 1));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc3Width, 4 }, "Osc 3 Width",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.80f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc3Level, 4 }, "Osc 3 Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    // Noise
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::noiseType, 4 }, "Noise Type",
        juce::StringArray{ "White", "Pink", "Air", "Vinyl" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::noiseLevel, 4 }, "Noise Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::noiseTone, 4 }, "Noise Tone",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.75f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    // Mod Env 3 & LFO 2 & Sync & Random Lock
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env3Attack, 4 }, "Mod Attack",
        juce::NormalisableRange<float>(0.5f, 2000.0f, 0.1f, 0.3f), 10.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env3Decay, 4 }, "Mod Decay",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 350.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env3Sustain, 4 }, "Mod Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env3Release, 4 }, "Mod Release",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 250.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::lfo1Sync, 4 }, "LFO 1 Sync", kSyncDivNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::lfo2Shape, 4 }, "LFO 2 Shape",
        juce::StringArray{ "Sine", "Triangle", "Saw", "Drift" }, 1));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::lfo2Rate, 4 }, "LFO 2 Rate",
        juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.35f), 0.8f,
        juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction(formatLfoHz)));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::lfo2Sync, 4 }, "LFO 2 Sync", kSyncDivNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::randLock, 4 }, "Random Lock", false));

    // Effects Rack (all off by default)
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxDistOn, 4 }, "Dist On", false));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::fxDistType, 4 }, "Dist Type",
        juce::StringArray{ "Tube", "Hard Clip", "Fold" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDistDrive, 4 }, "Dist Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDistTone, 4 }, "Dist Tone",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.70f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDistMix, 4 }, "Dist Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxChorusOn, 4 }, "Chorus On", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxChorusRate, 4 }, "Chorus Rate",
        juce::NormalisableRange<float>(0.1f, 6.0f, 0.01f, 0.5f), 0.9f,
        juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction(formatLfoHz)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxChorusDepth, 4 }, "Chorus Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.45f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxChorusMix, 4 }, "Chorus Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxPhaserOn, 4 }, "Phaser On", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxPhaserRate, 4 }, "Phaser Rate",
        juce::NormalisableRange<float>(0.1f, 6.0f, 0.01f, 0.5f), 0.6f,
        juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction(formatLfoHz)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxPhaserDepth, 4 }, "Phaser Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.55f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxPhaserFb, 4 }, "Phaser Feedback",
        juce::NormalisableRange<float>(0.0f, 0.85f, 0.001f), 0.45f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxPhaserMix, 4 }, "Phaser Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.40f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxDelayOn, 4 }, "Delay On", false));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::fxDelaySync, 4 }, "Delay Sync", kSyncDivNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDelayTime, 4 }, "Delay Time",
        juce::NormalisableRange<float>(20.0f, 1200.0f, 1.0f, 0.45f), 320.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction(formatMs)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDelayFb, 4 }, "Delay Feedback",
        juce::NormalisableRange<float>(0.0f, 0.85f, 0.001f), 0.38f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDelayTone, 4 }, "Delay Tone",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.65f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxDelayMix, 4 }, "Delay Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxReverbOn, 4 }, "Reverb On", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxReverbSize, 4 }, "Reverb Size",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.55f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxReverbDamp, 4 }, "Reverb Damp",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.45f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxReverbMix, 4 }, "Reverb Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxEqOn, 4 }, "EQ On", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxEqLow, 4 }, "EQ Low",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDb)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxEqMid, 4 }, "EQ Mid",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDb)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxEqHigh, 4 }, "EQ High",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDb)));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::fxCompOn, 4 }, "Comp On", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxCompThresh, 4 }, "Comp Thresh",
        juce::NormalisableRange<float>(-40.0f, 0.0f, 0.1f), -14.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDb)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxCompRatio, 4 }, "Comp Ratio",
        juce::NormalisableRange<float>(1.0f, 16.0f, 0.1f, 0.5f), 4.0f,
        juce::AudioParameterFloatAttributes().withLabel(":1").withStringFromValueFunction(formatRatio)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxCompMakeup, 4 }, "Comp Makeup",
        juce::NormalisableRange<float>(-6.0f, 18.0f, 0.1f), 2.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDb)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fxCompMix, 4 }, "Comp Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
        juce::AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(formatPct)));

    // Microtuning
    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::tuningMode, 4 }, "Microtuning",
        juce::StringArray{ "12-TET", "Just Intonation", "Werckmeister III", "24-TET (Quarter)", "Custom .scl" }, 0));

    return { p.begin(), p.end() };
}

} // namespace solen
