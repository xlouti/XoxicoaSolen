#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace solen {

// Permanent parameter IDs — never rename or remove across Stages 1-6 so saved projects always recall cleanly.
namespace ParamID {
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
} // namespace ParamID

enum class WaveShape : int { Sine = 0, Triangle = 1, Saw = 2, Square = 3 };
enum class VoiceMode : int { Poly = 0, Mono = 1, Legato = 2 };

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::osc1Wave, 1 }, "Osc 1 Wave",
        juce::StringArray{ "Sine", "Triangle", "Saw", "Square" }, 2));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc1Detune, 1 }, "Osc 1 Detune",
        juce::NormalisableRange<float>(0.0f, 40.0f, 0.01f, 0.6f), 6.0f,
        juce::AudioParameterFloatAttributes().withLabel("ct")));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::osc1Level, 1 }, "Osc 1 Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.80f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::subLevel, 1 }, "Sub Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltCutoff, 1 }, "Filter Cutoff",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 0.1f, 0.25f), 4200.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltReso, 1 }, "Filter Resonance",
        juce::NormalisableRange<float>(0.0f, 0.90f, 0.001f), 0.15f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::fltEnvAmt, 1 }, "Filter Env Amt",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.35f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Attack, 1 }, "Amp Attack",
        juce::NormalisableRange<float>(0.5f, 2000.0f, 0.1f, 0.3f), 3.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Decay, 1 }, "Amp Decay",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 280.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Sustain, 1 }, "Amp Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.65f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::env1Release, 1 }, "Amp Release",
        juce::NormalisableRange<float>(5.0f, 4000.0f, 0.1f, 0.3f), 180.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::voiceMode, 1 }, "Voice Mode",
        juce::StringArray{ "Poly", "Mono", "Legato" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::glideMs, 1 }, "Glide",
        juce::NormalisableRange<float>(0.0f, 500.0f, 0.1f, 0.4f), 45.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    p.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ ParamID::pitchBendRange, 1 }, "Bend Range",
        1, 24, 12));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::velSens, 1 }, "Velocity Sens",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.70f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::masterGain, 1 }, "Master Gain",
        juce::NormalisableRange<float>(-24.0f, 6.0f, 0.05f), -3.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    return { p.begin(), p.end() };
}

} // namespace solen
