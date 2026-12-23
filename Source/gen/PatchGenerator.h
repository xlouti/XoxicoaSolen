#pragma once
#include "../Params.h"
#include "../State.h"
#include "../dsp/SolenEngine.h"
#include "WavetableGenerator.h"
#include "AudioScorer.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <cmath>
#include <cstdint>
#include <vector>

namespace solen {

struct PatchRecipe {
    EngineParams params;
    EmbeddedWavetable customWt;
    std::array<MacroDefinition, 4> macros{};
    std::vector<ModRoute> modRoutes;
    std::array<int, kNumEffects> fxOrder = { 0, 1, 2, 3, 4, 5, 6 };
    juce::String name = "Init Solen";
    SoundType type = SoundType::S808;
    SoundMood mood = SoundMood::Rage;
    uint64_t seed = 0;
    ScoreReport score;
    bool isGenerated = true;
};

struct GenerateBatchStats {
    int candidatesTried = 0;
    int candidatesPassed = 0;
    int candidatesRejected = 0;
    int nearDupRejected = 0;
    double elapsedMs = 0.0;
    bool cancelled = false;
    bool succeeded = false;
};

class PatchGenerator {
public:
    static std::array<MacroDefinition, 4> buildTypeMacros(SoundType type)
    {
        switch (type) {
            case SoundType::S808:
                return {{
                    { "Punch",   { MacroRoute{ MacroTarget::PunchAmt, 10.0f },  MacroRoute{ MacroTarget::EnvAmt, 0.25f },    {} } },
                    { "Grit",    { MacroRoute{ MacroTarget::Drive, 0.45f },     MacroRoute{ MacroTarget::WtPos, 0.35f },     {} } },
                    { "Sub Body",{ MacroRoute{ MacroTarget::SubLevel, 0.40f },  MacroRoute{ MacroTarget::CutoffOct, -0.8f }, {} } },
                    { "Tail",    { MacroRoute{ MacroTarget::Env1DecayMul, 1.0f }, MacroRoute{ MacroTarget::Env1RelMul, 1.0f }, {} } }
                }};
            case SoundType::Bass:
                return {{
                    { "Growl",   { MacroRoute{ MacroTarget::WtPos, 0.45f },     MacroRoute{ MacroTarget::Drive, 0.40f },     {} } },
                    { "Bite",    { MacroRoute{ MacroTarget::CutoffOct, 1.6f },  MacroRoute{ MacroTarget::Reso, 0.25f },      {} } },
                    { "Sub",     { MacroRoute{ MacroTarget::SubLevel, 0.45f },  MacroRoute{ MacroTarget::PunchAmt, 6.0f },   {} } },
                    { "Motion",  { MacroRoute{ MacroTarget::LfoToCut, 0.40f },  MacroRoute{ MacroTarget::LfoToWt, 0.35f },   {} } }
                }};
            case SoundType::Lead:
                return {{
                    { "Bite",    { MacroRoute{ MacroTarget::CutoffOct, 1.5f },  MacroRoute{ MacroTarget::Drive, 0.42f },     {} } },
                    { "Morph",   { MacroRoute{ MacroTarget::WtPos, 0.48f },     MacroRoute{ MacroTarget::Env2ToWt, 0.30f },  {} } },
                    { "Wide",    { MacroRoute{ MacroTarget::Detune, 12.0f },    MacroRoute{ MacroTarget::Width, 0.45f },     {} } },
                    { "Motion",  { MacroRoute{ MacroTarget::LfoToCut, 0.38f },  MacroRoute{ MacroTarget::LfoRate, 1.2f },    {} } }
                }};
            case SoundType::Pad:
                return {{
                    { "Air",     { MacroRoute{ MacroTarget::CutoffOct, 1.6f },  MacroRoute{ MacroTarget::WtPos, 0.40f },     {} } },
                    { "Drift",   { MacroRoute{ MacroTarget::LfoToWt, 0.42f },   MacroRoute{ MacroTarget::LfoToCut, 0.35f },  {} } },
                    { "Spread",  { MacroRoute{ MacroTarget::Detune, 11.0f },    MacroRoute{ MacroTarget::Width, 0.45f },     {} } },
                    { "Bloom",   { MacroRoute{ MacroTarget::Env1RelMul, 1.1f }, MacroRoute{ MacroTarget::Drive, 0.30f },     {} } }
                }};
            case SoundType::Pluck:
                return {{
                    { "Snap",    { MacroRoute{ MacroTarget::EnvAmt, 0.45f },    MacroRoute{ MacroTarget::PunchAmt, 7.0f },   {} } },
                    { "Bright",  { MacroRoute{ MacroTarget::CutoffOct, 1.7f },  MacroRoute{ MacroTarget::WtPos, 0.42f },     {} } },
                    { "Grit",    { MacroRoute{ MacroTarget::Drive, 0.42f },     MacroRoute{ MacroTarget::Reso, 0.25f },      {} } },
                    { "Tail",    { MacroRoute{ MacroTarget::Env1DecayMul, 1.2f }, MacroRoute{ MacroTarget::Env1RelMul, 1.1f }, {} } }
                }};
            case SoundType::Keys:
                return {{
                    { "Tone",    { MacroRoute{ MacroTarget::CutoffOct, 1.5f },  MacroRoute{ MacroTarget::WtPos, 0.38f },     {} } },
                    { "Warmth",  { MacroRoute{ MacroTarget::Drive, 0.38f },     MacroRoute{ MacroTarget::SubLevel, 0.30f },  {} } },
                    { "Drift",   { MacroRoute{ MacroTarget::Detune, 8.0f },     MacroRoute{ MacroTarget::LfoToWt, 0.32f },   {} } },
                    { "Tail",    { MacroRoute{ MacroTarget::Env1DecayMul, 1.0f }, MacroRoute{ MacroTarget::Env1RelMul, 1.1f }, {} } }
                }};
            case SoundType::Bell:
                return {{
                    { "Shimmer", { MacroRoute{ MacroTarget::WtPos, 0.48f },     MacroRoute{ MacroTarget::CutoffOct, 1.4f },  {} } },
                    { "Chime",   { MacroRoute{ MacroTarget::Reso, 0.28f },      MacroRoute{ MacroTarget::Env2ToWt, 0.38f },  {} } },
                    { "Wide",    { MacroRoute{ MacroTarget::Detune, 9.0f },     MacroRoute{ MacroTarget::Width, 0.45f },     {} } },
                    { "Tail",    { MacroRoute{ MacroTarget::Env1DecayMul, 1.1f }, MacroRoute{ MacroTarget::Env1RelMul, 1.1f }, {} } }
                }};
            case SoundType::Texture:
                return {{
                    { "Shift",   { MacroRoute{ MacroTarget::WtPos, 0.48f },     MacroRoute{ MacroTarget::LfoToWt, 0.45f },   {} } },
                    { "Air",     { MacroRoute{ MacroTarget::CutoffOct, 1.7f },  MacroRoute{ MacroTarget::Reso, 0.28f },      {} } },
                    { "Drift",   { MacroRoute{ MacroTarget::LfoRate, 1.4f },    MacroRoute{ MacroTarget::LfoToCut, 0.42f },  {} } },
                    { "Grit",    { MacroRoute{ MacroTarget::Drive, 0.45f },     MacroRoute{ MacroTarget::Width, 0.45f },     {} } }
                }};
            case SoundType::FX:
            default:
                return {{
                    { "Sweep",   { MacroRoute{ MacroTarget::CutoffOct, 2.0f },  MacroRoute{ MacroTarget::LfoToCut, 0.48f },  {} } },
                    { "Chaos",   { MacroRoute{ MacroTarget::LfoRate, 1.6f },    MacroRoute{ MacroTarget::WtPos, 0.48f },     {} } },
                    { "Punch",   { MacroRoute{ MacroTarget::PunchAmt, 14.0f },  MacroRoute{ MacroTarget::Drive, 0.45f },     {} } },
                    { "Reso",    { MacroRoute{ MacroTarget::Reso, 0.35f },      MacroRoute{ MacroTarget::Width, 0.45f },     {} } }
                }};
        }
    }

    static juce::String makePatchName(SoundType type, SoundMood mood, uint64_t seed)
    {
        static constexpr const char* kAdj[12] = {
            "Velvet", "Iron", "Neon", "Cinder", "Prism", "Chrome",
            "Shadow", "Amber", "Frost", "Viper", "Solar", "Hollow"
        };
        static constexpr const char* kNoun[kNumSoundTypes][4] = {
            { "808", "Sub", "Spinz", "Mosh808" },
            { "Bass", "Growl", "Reese", "Low" },
            { "Lead", "Saw", "Fang", "Cut" },
            { "Pad", "Cloud", "Haze", "Drift" },
            { "Pluck", "Pin", "Snap", "Arp" },
            { "Keys", "Tine", "Chord", "EP" },
            { "Bell", "Chime", "Glass", "Star" },
            { "Texture", "Mist", "Weave", "Bed" },
            { "FX", "Zap", "Surge", "Riser" }
        };
        GenRng r(seed ^ 0x4E414D45ULL);
        const int ti = std::clamp(static_cast<int>(type), 0, kNumSoundTypes - 1);
        const char* adj = kAdj[r.rangeInt(0, 11)];
        const char* noun = kNoun[ti][r.rangeInt(0, 3)];
        return juce::String(adj) + " " + juce::String(noun) + " " + juce::String(soundMoodName(mood)).substring(0, 3).toUpperCase();
    }

    // Build one musical candidate from explicit type + mood + macro-control rules (never blind randomization).
    static PatchRecipe synthesizeCandidate(const GeneratorControls& ctrl, uint64_t seed)
    {
        GenRng rng(seed);
        PatchRecipe rec;
        rec.type = static_cast<SoundType>(std::clamp(ctrl.type, 0, kNumSoundTypes - 1));
        rec.mood = static_cast<SoundMood>(std::clamp(ctrl.mood, 0, kNumSoundMoods - 1));
        rec.seed = seed;
        rec.isGenerated = true;
        rec.name = makePatchName(rec.type, rec.mood, seed);
        rec.macros = buildTypeMacros(rec.type);

        const float bri = std::clamp(ctrl.brightness, 0.0f, 1.0f);
        const float mov = std::clamp(ctrl.movement,   0.0f, 1.0f);
        const float cmp = std::clamp(ctrl.complexity, 0.0f, 1.0f);
        const float wrd = std::clamp(ctrl.weirdness,  0.0f, 1.0f);

        const bool isRage   = (rec.mood == SoundMood::Rage || rec.mood == SoundMood::Gritty);
        const bool isPlugg  = (rec.mood == SoundMood::Pluggnb || rec.mood == SoundMood::Dreamy);
        const bool isDark   = (rec.mood == SoundMood::Dark);
        const bool isBright = (rec.mood == SoundMood::Bright);

        // Generate an original custom band-limited wavetable for this candidate
        rec.customWt = WavetableGenerator::generate(rec.type, rec.mood, bri, cmp, wrd, seed);

        EngineParams& p = rec.params;
        p.osc1WtSource = 1; // Generated
        p.osc1Table = 0;
        p.osc1Wave = 2;
        p.osc1WtPos = std::clamp(rng.range(0.12f, 0.85f) * (0.55f + 0.45f * bri), 0.05f, 0.95f);
        p.qualityMode = 0; // HQ by default
        p.pitchBendRange = 12;
        p.masterGainDb = -1.5f;
        p.macros = { 0.5f, 0.5f, 0.5f, 0.5f };

        // LFO base defaults (scaled by movement)
        p.lfo1Shape = isPlugg ? (rng.chance(0.6f) ? 3 : 0) : rng.rangeInt(0, 3);
        p.lfo1RateHz = rng.range(0.25f, 1.8f + 3.8f * mov);
        p.lfo1ToWt = rng.range(-0.35f, 0.45f) * (0.2f + 0.8f * mov);
        p.lfo1ToCut = rng.range(-0.20f, 0.30f) * (0.15f + 0.85f * mov);
        p.env2ToWt = rng.range(-0.25f, 0.45f) * (0.2f + 0.8f * mov);

        switch (rec.type) {
            case SoundType::S808: {
                // Hard rage/mosh 808s & clean pluggnb subs: mono-safe, phase-locked, punchy pitch drop
                p.voiceMode = rng.chance(0.75f) ? 2 : 1; // Legato or Mono
                p.glideMs = rng.range(28.0f, 110.0f);
                p.osc1Unison = 1; // strictly mono-safe lows
                p.osc1DetuneCents = 0.0f;
                p.osc1Width = 0.0f;
                p.osc1Level = rng.range(0.45f, 0.85f);
                p.subLevel = rng.range(0.70f, 1.0f);
                p.punchAmtSt = rng.range(7.0f, isRage ? 24.0f : 16.0f);
                p.punchDecayMs = rng.range(18.0f, 52.0f);

                p.fltType = isRage ? 4 : (rng.chance(0.65f) ? 4 : 0); // Split-Fold or Ladder24
                p.fltSplitMode = isRage ? (rng.chance(0.55f) ? 1 : 0) : 1; // TubeClip / Wavefold
                p.fltCutoffHz = rng.range(130.0f, 420.0f) * (0.65f + 0.9f * bri) * (isDark ? 0.72f : 1.0f);
                p.fltReso = rng.range(0.05f, 0.28f);
                p.fltDrive = isRage ? rng.range(0.42f, 0.82f) : rng.range(0.15f, 0.48f);
                p.fltEnvAmt = rng.range(0.12f, 0.48f);

                p.env1AttackMs = rng.range(0.5f, 3.0f);
                p.env1DecayMs = rng.range(650.0f, 2200.0f);
                p.env1Sustain = rng.range(0.15f, 0.55f);
                p.env1ReleaseMs = rng.range(65.0f, 260.0f);

                p.env2AttackMs = 1.0f;
                p.env2DecayMs = rng.range(90.0f, 360.0f);
                p.env2Sustain = rng.range(0.08f, 0.30f);
                p.env2ReleaseMs = 120.0f;

                p.lfo1ToCut *= 0.25f;
                p.lfo1ToWt *= 0.45f;
                p.velSens = rng.range(0.15f, 0.45f);
                p.masterGainDb = -1.0f;
                break;
            }

            case SoundType::Bass: {
                p.voiceMode = rng.chance(0.65f) ? 2 : 1;
                p.glideMs = rng.range(15.0f, 85.0f);
                p.osc1Unison = rng.rangeInt(1, cmp > 0.5f ? 3 : 2);
                p.osc1DetuneCents = (p.osc1Unison > 1) ? rng.range(4.0f, 16.0f) : 0.0f;
                p.osc1Width = (p.osc1Unison > 1) ? rng.range(0.15f, 0.55f) : 0.0f;
                p.osc1Level = rng.range(0.65f, 0.95f);
                p.subLevel = rng.range(0.45f, 0.85f);
                p.punchAmtSt = rng.chance(0.55f) ? rng.range(3.0f, 12.0f) : 0.0f;
                p.punchDecayMs = rng.range(16.0f, 45.0f);

                p.fltType = isRage ? 4 : (rng.chance(0.5f) ? 0 : 4);
                p.fltSplitMode = isRage ? rng.rangeInt(0, 1) : 1;
                p.fltCutoffHz = rng.range(220.0f, 1100.0f) * (0.6f + 1.1f * bri) * (isDark ? 0.7f : 1.0f);
                p.fltReso = rng.range(0.10f, 0.42f);
                p.fltDrive = isRage ? rng.range(0.35f, 0.78f) : rng.range(0.15f, 0.45f);
                p.fltEnvAmt = rng.range(0.22f, 0.68f);

                p.env1AttackMs = rng.range(1.0f, 10.0f);
                p.env1DecayMs = rng.range(260.0f, 1100.0f);
                p.env1Sustain = rng.range(0.45f, 0.85f);
                p.env1ReleaseMs = rng.range(70.0f, 260.0f);

                p.env2AttackMs = rng.range(1.0f, 12.0f);
                p.env2DecayMs = rng.range(110.0f, 450.0f);
                p.env2Sustain = rng.range(0.12f, 0.42f);
                p.env2ReleaseMs = 150.0f;
                p.velSens = rng.range(0.30f, 0.65f);
                p.masterGainDb = -1.5f;
                break;
            }

            case SoundType::Lead: {
                p.voiceMode = rng.chance(0.55f) ? 0 : 2; // Poly or Legato
                p.glideMs = (p.voiceMode == 2) ? rng.range(18.0f, 75.0f) : rng.range(0.0f, 18.0f);
                p.osc1Unison = isRage ? rng.rangeInt(3, 7) : rng.rangeInt(1, 5);
                p.osc1DetuneCents = (p.osc1Unison > 1) ? rng.range(isRage ? 9.0f : 5.0f, isRage ? 26.0f : 16.0f) : 0.0f;
                p.osc1Width = rng.range(0.55f, 1.0f);
                p.osc1Level = rng.range(0.75f, 1.0f);
                p.subLevel = rng.range(0.0f, isRage ? 0.35f : 0.20f);
                p.punchAmtSt = rng.chance(0.35f) ? rng.range(1.5f, 5.0f) : 0.0f;
                p.punchDecayMs = rng.range(12.0f, 30.0f);

                p.fltType = isRage ? 4 : (rng.chance(0.55f) ? 1 : 4);
                p.fltSplitMode = isRage ? 0 : (isBright ? 2 : 1);
                p.fltCutoffHz = rng.range(900.0f, 4800.0f) * (0.55f + 1.15f * bri) * (isDark ? 0.65f : 1.0f);
                p.fltReso = rng.range(0.10f, 0.42f + 0.15f * wrd);
                p.fltDrive = isRage ? rng.range(0.35f, 0.72f) : rng.range(0.10f, 0.38f);
                p.fltEnvAmt = rng.range(0.15f, 0.58f);

                p.env1AttackMs = rng.range(1.0f, 14.0f);
                p.env1DecayMs = rng.range(240.0f, 900.0f);
                p.env1Sustain = rng.range(0.55f, 0.90f);
                p.env1ReleaseMs = rng.range(90.0f, 380.0f);

                p.env2AttackMs = rng.range(1.0f, 18.0f);
                p.env2DecayMs = rng.range(120.0f, 520.0f);
                p.env2Sustain = rng.range(0.20f, 0.55f);
                p.env2ReleaseMs = 180.0f;
                p.velSens = rng.range(0.35f, 0.75f);
                p.masterGainDb = -2.0f;
                break;
            }

            case SoundType::Pad: {
                p.voiceMode = 0; // Poly
                p.glideMs = rng.range(0.0f, 35.0f);
                p.osc1Unison = rng.rangeInt(3, 7);
                p.osc1DetuneCents = rng.range(8.0f, 22.0f);
                p.osc1Width = rng.range(0.70f, 1.0f);
                p.osc1Level = rng.range(0.72f, 0.95f);
                p.subLevel = rng.range(0.05f, 0.30f);
                p.punchAmtSt = 0.0f;

                p.fltType = rng.chance(0.55f) ? 0 : (rng.chance(0.5f) ? 1 : 4);
                p.fltSplitMode = 2; // Air Smear
                p.fltCutoffHz = rng.range(550.0f, 3200.0f) * (0.55f + 1.0f * bri) * (isDark ? 0.65f : 1.0f);
                p.fltReso = rng.range(0.08f, 0.34f);
                p.fltDrive = rng.range(0.08f, 0.32f);
                p.fltEnvAmt = rng.range(0.10f, 0.42f);

                p.env1AttackMs = rng.range(110.0f, 520.0f);
                p.env1DecayMs = rng.range(500.0f, 1600.0f);
                p.env1Sustain = rng.range(0.68f, 0.95f);
                p.env1ReleaseMs = rng.range(550.0f, 1800.0f);

                p.env2AttackMs = rng.range(160.0f, 700.0f);
                p.env2DecayMs = rng.range(600.0f, 1800.0f);
                p.env2Sustain = rng.range(0.35f, 0.72f);
                p.env2ReleaseMs = 650.0f;

                p.lfo1Shape = rng.chance(0.65f) ? 3 : 0; // Drift or Sine
                p.lfo1RateHz = rng.range(0.14f, 0.85f + 1.2f * mov);
                p.lfo1ToWt = rng.range(0.15f, 0.55f) * (0.3f + 0.7f * mov);
                p.lfo1ToCut = rng.range(0.10f, 0.38f) * (0.3f + 0.7f * mov);
                p.velSens = rng.range(0.30f, 0.65f);
                p.masterGainDb = -2.5f;
                break;
            }

            case SoundType::Pluck: {
                p.voiceMode = 0;
                p.glideMs = 0.0f;
                p.osc1Unison = rng.rangeInt(1, 5);
                p.osc1DetuneCents = (p.osc1Unison > 1) ? rng.range(4.0f, 16.0f) : 0.0f;
                p.osc1Width = rng.range(0.45f, 0.95f);
                p.osc1Level = rng.range(0.75f, 1.0f);
                p.subLevel = rng.range(0.0f, 0.22f);
                p.punchAmtSt = rng.chance(0.45f) ? rng.range(1.0f, 5.0f) : 0.0f;
                p.punchDecayMs = rng.range(10.0f, 24.0f);

                p.fltType = rng.chance(0.55f) ? 4 : 1;
                p.fltSplitMode = isRage ? 0 : 2;
                p.fltCutoffHz = rng.range(450.0f, 2200.0f) * (0.6f + 1.0f * bri);
                p.fltReso = rng.range(0.12f, 0.42f);
                p.fltDrive = rng.range(0.15f, isRage ? 0.55f : 0.35f);
                p.fltEnvAmt = rng.range(0.38f, 0.85f);

                p.env1AttackMs = rng.range(0.5f, 4.5f);
                p.env1DecayMs = rng.range(140.0f, 420.0f);
                p.env1Sustain = rng.range(0.02f, 0.18f);
                p.env1ReleaseMs = rng.range(90.0f, 340.0f);

                p.env2AttackMs = rng.range(0.5f, 4.0f);
                p.env2DecayMs = rng.range(65.0f, 240.0f);
                p.env2Sustain = 0.05f;
                p.env2ReleaseMs = 140.0f;

                p.env2ToWt = rng.range(0.18f, 0.62f) * (0.3f + 0.7f * mov);
                p.velSens = rng.range(0.45f, 0.85f);
                p.masterGainDb = -1.5f;
                break;
            }

            case SoundType::Keys: {
                p.voiceMode = 0;
                p.glideMs = 0.0f;
                p.osc1Unison = rng.rangeInt(1, 3);
                p.osc1DetuneCents = (p.osc1Unison > 1) ? rng.range(3.0f, 11.0f) : 0.0f;
                p.osc1Width = rng.range(0.45f, 0.85f);
                p.osc1Level = rng.range(0.75f, 0.95f);
                p.subLevel = rng.range(0.05f, 0.25f);
                p.punchAmtSt = 0.0f;

                p.fltType = rng.chance(0.55f) ? 0 : (rng.chance(0.5f) ? 1 : 4);
                p.fltSplitMode = 1; // Tube Clip warmth
                p.fltCutoffHz = rng.range(700.0f, 3400.0f) * (0.6f + 0.9f * bri) * (isDark ? 0.72f : 1.0f);
                p.fltReso = rng.range(0.06f, 0.28f);
                p.fltDrive = rng.range(0.08f, 0.34f);
                p.fltEnvAmt = rng.range(0.18f, 0.55f);

                p.env1AttackMs = rng.range(1.0f, 14.0f);
                p.env1DecayMs = rng.range(480.0f, 1500.0f);
                p.env1Sustain = rng.range(0.28f, 0.65f);
                p.env1ReleaseMs = rng.range(180.0f, 620.0f);

                p.env2AttackMs = rng.range(1.0f, 12.0f);
                p.env2DecayMs = rng.range(180.0f, 650.0f);
                p.env2Sustain = rng.range(0.15f, 0.42f);
                p.env2ReleaseMs = 260.0f;

                p.lfo1Shape = 3; // Drift
                p.lfo1RateHz = rng.range(0.3f, 2.2f);
                p.lfo1ToWt = rng.range(0.05f, 0.28f) * (0.25f + 0.75f * mov);
                p.lfo1ToCut = rng.range(0.03f, 0.18f) * (0.25f + 0.75f * mov);
                p.velSens = rng.range(0.50f, 0.85f);
                p.masterGainDb = -2.0f;
                break;
            }

            case SoundType::Bell: {
                p.voiceMode = 0;
                p.glideMs = 0.0f;
                p.osc1Unison = rng.rangeInt(1, 3);
                p.osc1DetuneCents = (p.osc1Unison > 1) ? rng.range(3.0f, 12.0f) : 0.0f;
                p.osc1Width = rng.range(0.50f, 0.95f);
                p.osc1Level = rng.range(0.75f, 0.95f);
                p.subLevel = rng.range(0.0f, 0.12f);
                p.punchAmtSt = 0.0f;

                p.fltType = rng.chance(0.5f) ? 4 : 1;
                p.fltSplitMode = 2; // Air Smear shimmer
                p.fltCutoffHz = rng.range(1200.0f, 6500.0f) * (0.55f + 0.9f * bri);
                p.fltReso = rng.range(0.10f, 0.36f);
                p.fltDrive = rng.range(0.08f, 0.30f);
                p.fltEnvAmt = rng.range(0.20f, 0.62f);

                p.env1AttackMs = rng.range(0.5f, 7.0f);
                p.env1DecayMs = rng.range(650.0f, 2200.0f);
                p.env1Sustain = rng.range(0.02f, 0.15f);
                p.env1ReleaseMs = rng.range(380.0f, 1300.0f);

                p.env2AttackMs = 1.0f;
                p.env2DecayMs = rng.range(180.0f, 750.0f);
                p.env2Sustain = 0.08f;
                p.env2ReleaseMs = 450.0f;

                p.env2ToWt = rng.range(0.18f, 0.55f);
                p.velSens = rng.range(0.45f, 0.85f);
                p.masterGainDb = -2.0f;
                break;
            }

            case SoundType::Texture: {
                p.voiceMode = 0;
                p.glideMs = rng.range(10.0f, 70.0f);
                p.osc1Unison = rng.rangeInt(3, 7);
                p.osc1DetuneCents = rng.range(10.0f, 28.0f);
                p.osc1Width = rng.range(0.75f, 1.0f);
                p.osc1Level = rng.range(0.72f, 0.95f);
                p.subLevel = rng.range(0.0f, 0.25f);
                p.punchAmtSt = 0.0f;

                p.fltType = rng.chance(0.45f) ? 2 : (rng.chance(0.5f) ? 4 : 1); // BP, SplitFold, LP
                p.fltSplitMode = 2;
                p.fltCutoffHz = rng.range(480.0f, 3600.0f) * (0.55f + 1.05f * bri);
                p.fltReso = rng.range(0.18f, 0.55f);
                p.fltDrive = rng.range(0.15f, 0.48f);
                p.fltEnvAmt = rng.range(-0.30f, 0.45f);

                p.env1AttackMs = rng.range(120.0f, 560.0f);
                p.env1DecayMs = rng.range(600.0f, 1900.0f);
                p.env1Sustain = rng.range(0.65f, 0.95f);
                p.env1ReleaseMs = rng.range(500.0f, 1800.0f);

                p.env2AttackMs = rng.range(120.0f, 650.0f);
                p.env2DecayMs = rng.range(500.0f, 1600.0f);
                p.env2Sustain = rng.range(0.30f, 0.70f);
                p.env2ReleaseMs = 600.0f;

                p.lfo1Shape = 3; // Drift
                p.lfo1RateHz = rng.range(0.18f, 2.5f + 2.5f * mov);
                p.lfo1ToWt = rng.range(0.28f, 0.78f) * (0.4f + 0.6f * mov);
                p.lfo1ToCut = rng.range(0.22f, 0.62f) * (0.4f + 0.6f * mov);
                p.velSens = rng.range(0.25f, 0.55f);
                p.masterGainDb = -2.0f;
                break;
            }

            case SoundType::FX: {
                p.voiceMode = rng.chance(0.5f) ? 1 : 0;
                p.glideMs = rng.range(20.0f, 180.0f);
                p.osc1Unison = rng.rangeInt(2, 6);
                p.osc1DetuneCents = rng.range(12.0f, 36.0f);
                p.osc1Width = rng.range(0.65f, 1.0f);
                p.osc1Level = rng.range(0.75f, 1.0f);
                p.subLevel = rng.range(0.0f, 0.35f);
                p.punchAmtSt = rng.range(10.0f, 34.0f);
                p.punchDecayMs = rng.range(35.0f, 190.0f);

                p.fltType = rng.chance(0.45f) ? 4 : (rng.chance(0.5f) ? 2 : 1);
                p.fltSplitMode = rng.rangeInt(0, 2);
                p.fltCutoffHz = rng.range(350.0f, 4500.0f) * (0.5f + 1.1f * bri);
                p.fltReso = rng.range(0.28f, 0.68f);
                p.fltDrive = rng.range(0.30f, 0.78f);
                p.fltEnvAmt = rng.range(-0.75f, 0.85f);

                p.env1AttackMs = rng.range(1.0f, 90.0f);
                p.env1DecayMs = rng.range(250.0f, 1200.0f);
                p.env1Sustain = rng.range(0.20f, 0.75f);
                p.env1ReleaseMs = rng.range(180.0f, 900.0f);

                p.env2AttackMs = rng.range(1.0f, 120.0f);
                p.env2DecayMs = rng.range(120.0f, 750.0f);
                p.env2Sustain = rng.range(0.10f, 0.50f);
                p.env2ReleaseMs = 250.0f;

                p.lfo1Shape = rng.rangeInt(0, 3);
                p.lfo1RateHz = rng.range(1.8f, 13.5f);
                p.lfo1ToWt = rng.range(0.35f, 0.88f);
                p.lfo1ToCut = rng.range(0.35f, 0.85f);
                p.velSens = 0.35f;
                p.masterGainDb = -2.0f;
                break;
            }
        }


        // --- Stage 4 Engine Enrichment (tasteful Osc 2, Noise, ModMatrix & FX per sound type) ---
        p.osc1Mode = 0; // Keep Osc 1 custom wavetable by default
        p.osc1Semi = 0;
        p.osc2Level = 0.0f;
        p.osc3Level = 0.0f;
        p.noiseLevel = 0.0f;
        p.fx = FxParams{};
        rec.modRoutes.clear();

        const SoundType type = rec.type;
        if (type == SoundType::S808) {
            // Keep 808 sub 100% mono-safe & punchy; add subtle optional drive/comp and wider pitch/harmonic variety
            p.fx.distOn = (rng.nextFloat() < (0.35f + 0.35f * cmp));
            p.fx.distType = rng.rangeInt(0, 2);
            p.fx.distDrive = rng.range(0.15f, 0.55f);
            p.fx.distTone = rng.range(0.35f, 0.78f);
            p.fx.distMix = rng.range(0.12f, 0.38f);
            p.fx.compOn = true;
            p.fx.compThreshDb = rng.range(-18.0f, -10.0f);
            p.fx.compRatio = rng.range(2.5f, 5.5f);
            p.fx.compMakeupDb = rng.range(0.5f, 2.5f);
            p.fx.compMix = 0.75f;
        } else if (type == SoundType::Bass) {
            if (rng.nextFloat() < 0.55f) {
                p.osc2Mode = rng.nextFloat() < 0.5f ? 1 : 0; // FM or WT layer
                p.osc2Table = rng.rangeInt(0, 7);
                p.osc2WtPos = rng.range(0.15f, 0.75f);
                p.osc2Semi = (rng.nextFloat() < 0.5f) ? 0 : -12;
                p.osc2Level = rng.range(0.18f, 0.42f);
            }
            p.fx.distOn = (rng.nextFloat() < 0.65f);
            p.fx.distDrive = rng.range(0.20f, 0.60f);
            p.fx.distMix = rng.range(0.18f, 0.45f);
            p.fx.compOn = true;
            p.fx.compThreshDb = -14.0f;
            p.fx.compRatio = 3.5f;
            p.fx.compMakeupDb = 1.5f;
        } else if (type == SoundType::Lead) {
            if (rng.nextFloat() < 0.60f) {
                p.osc2Mode = rng.rangeInt(0, 1); // WT or FM
                p.osc2Table = rng.rangeInt(0, 7);
                p.osc2WtPos = rng.range(0.20f, 0.85f);
                p.osc2Semi = (rng.nextFloat() < 0.4f) ? 12 : 0;
                p.osc2DetuneCents = rng.range(6.0f, 18.0f);
                p.osc2Unison = rng.rangeInt(1, 3);
                p.osc2Level = rng.range(0.20f, 0.45f);
            }
            p.fx.chorusOn = (rng.nextFloat() < 0.45f);
            p.fx.chorusMix = rng.range(0.15f, 0.35f);
            p.fx.delayOn = (rng.nextFloat() < 0.45f);
            p.fx.delaySync = 2; // 1/8
            p.fx.delayFeedback = rng.range(0.22f, 0.42f);
            p.fx.delayMix = rng.range(0.12f, 0.26f);
            p.fx.reverbOn = (rng.nextFloat() < 0.40f);
            p.fx.reverbSize = rng.range(0.35f, 0.65f);
            p.fx.reverbMix = rng.range(0.10f, 0.24f);
            rec.modRoutes.push_back({ ModSource::Velocity, ModDest::FilterCutoff, rng.range(0.12f, 0.32f), true });
        } else if (type == SoundType::Pad) {
            p.osc2Mode = rng.nextFloat() < 0.45f ? 2 : 0; // Granular or WT
            p.osc2Table = rng.rangeInt(0, 5);
            p.osc2WtPos = rng.range(0.15f, 0.80f);
            p.osc2Semi = (rng.nextFloat() < 0.5f) ? 12 : 0;
            p.osc2Unison = 2;
            p.osc2Level = rng.range(0.22f, 0.48f);
            p.noiseType = 2; // Air
            p.noiseLevel = rng.range(0.02f, 0.10f);
            p.fx.chorusOn = true;
            p.fx.chorusMix = rng.range(0.20f, 0.45f);
            p.fx.reverbOn = true;
            p.fx.reverbSize = rng.range(0.55f, 0.85f);
            p.fx.reverbMix = rng.range(0.22f, 0.42f);
            rec.modRoutes.push_back({ ModSource::Lfo2, ModDest::Osc2WtPos, rng.range(0.18f, 0.45f), true });
        } else if (type == SoundType::Pluck || type == SoundType::Bell) {
            if (rng.nextFloat() < 0.60f) {
                p.osc2Mode = (type == SoundType::Pluck) ? 4 : 1; // PhysModel for Pluck, FM for Bell
                p.osc2Table = rng.rangeInt(2, 7);
                p.osc2WtPos = rng.range(0.30f, 0.85f);
                p.osc2Semi = (type == SoundType::Bell) ? 12 : 0;
                p.osc2Level = rng.range(0.22f, 0.50f);
            }
            p.noiseType = 0;
            p.noiseLevel = rng.range(0.0f, 0.08f);
            p.fx.delayOn = (rng.nextFloat() < 0.50f);
            p.fx.delaySync = 3; // 1/8D
            p.fx.delayMix = rng.range(0.14f, 0.28f);
            p.fx.reverbOn = true;
            p.fx.reverbSize = rng.range(0.40f, 0.72f);
            p.fx.reverbMix = rng.range(0.16f, 0.34f);
            rec.modRoutes.push_back({ ModSource::Velocity, ModDest::FilterCutoff, rng.range(0.15f, 0.38f), true });
        } else if (type == SoundType::Keys) {
            if (rng.nextFloat() < 0.60f) {
                p.osc2Mode = 3; // Sample (Ceramic Tine / Glass Choir)
                p.osc2Table = rng.rangeInt(0, 5);
                p.osc2WtPos = rng.range(0.0f, 0.25f);
                p.osc2Level = rng.range(0.25f, 0.52f);
            }
            p.fx.chorusOn = (rng.nextFloat() < 0.55f);
            p.fx.chorusMix = rng.range(0.14f, 0.32f);
            p.fx.reverbOn = true;
            p.fx.reverbSize = rng.range(0.35f, 0.62f);
            p.fx.reverbMix = rng.range(0.14f, 0.28f);
        } else {
            // Texture & FX
            p.osc2Mode = rng.rangeInt(1, 4);
            p.osc2Table = rng.rangeInt(0, 7);
            p.osc2WtPos = rng.range(0.10f, 0.90f);
            p.osc2Level = rng.range(0.25f, 0.55f);
            p.noiseType = rng.rangeInt(0, 3);
            p.noiseLevel = rng.range(0.06f, 0.22f);
            p.fx.phaserOn = (rng.nextFloat() < 0.55f);
            p.fx.phaserMix = rng.range(0.25f, 0.55f);
            p.fx.delayOn = true;
            p.fx.delayMix = rng.range(0.18f, 0.38f);
            p.fx.reverbOn = true;
            p.fx.reverbSize = rng.range(0.60f, 0.88f);
            p.fx.reverbMix = rng.range(0.25f, 0.48f);
            rec.modRoutes.push_back({ ModSource::Random, ModDest::FilterCutoff, rng.range(-0.25f, 0.35f), true });
        }

        // Clamp every parameter strictly into its valid APVTS range
        clampEngineParams(p);
        return rec;
    }

    static void clampEngineParams(EngineParams& p) noexcept
    {
        p.osc1Wave       = std::clamp(p.osc1Wave, 0, 3);
        p.osc1DetuneCents= std::clamp(p.osc1DetuneCents, 0.0f, 40.0f);
        p.osc1Level      = std::clamp(p.osc1Level, 0.0f, 1.0f);
        p.subLevel       = std::clamp(p.subLevel, 0.0f, 1.0f);
        p.fltCutoffHz    = std::clamp(p.fltCutoffHz, 20.0f, 20000.0f);
        p.fltReso        = std::clamp(p.fltReso, 0.0f, 0.90f);
        p.fltEnvAmt      = std::clamp(p.fltEnvAmt, -1.0f, 1.0f);
        p.env1AttackMs   = std::clamp(p.env1AttackMs, 0.5f, 2000.0f);
        p.env1DecayMs    = std::clamp(p.env1DecayMs, 5.0f, 4000.0f);
        p.env1Sustain    = std::clamp(p.env1Sustain, 0.0f, 1.0f);
        p.env1ReleaseMs  = std::clamp(p.env1ReleaseMs, 5.0f, 4000.0f);
        p.voiceMode      = std::clamp(p.voiceMode, 0, 2);
        p.glideMs        = std::clamp(p.glideMs, 0.0f, 500.0f);
        p.pitchBendRange = std::clamp(p.pitchBendRange, 1, 24);
        p.velSens        = std::clamp(p.velSens, 0.0f, 1.0f);
        p.masterGainDb   = std::clamp(p.masterGainDb, -24.0f, 6.0f);

        p.osc1Table      = std::clamp(p.osc1Table, 0, 7);
        p.osc1WtPos      = std::clamp(p.osc1WtPos, 0.0f, 1.0f);
        p.osc1Unison     = std::clamp(p.osc1Unison, 1, 7);
        p.osc1Width      = std::clamp(p.osc1Width, 0.0f, 1.0f);
        p.fltType        = std::clamp(p.fltType, 0, 4);
        p.fltSplitMode   = std::clamp(p.fltSplitMode, 0, 2);
        p.fltDrive       = std::clamp(p.fltDrive, 0.0f, 1.0f);
        p.env2AttackMs   = std::clamp(p.env2AttackMs, 0.5f, 2000.0f);
        p.env2DecayMs    = std::clamp(p.env2DecayMs, 5.0f, 4000.0f);
        p.env2Sustain    = std::clamp(p.env2Sustain, 0.0f, 1.0f);
        p.env2ReleaseMs  = std::clamp(p.env2ReleaseMs, 5.0f, 4000.0f);
        p.punchAmtSt     = std::clamp(p.punchAmtSt, 0.0f, 36.0f);
        p.punchDecayMs   = std::clamp(p.punchDecayMs, 5.0f, 250.0f);
        p.qualityMode    = std::clamp(p.qualityMode, 0, 1);

        p.osc1WtSource   = std::clamp(p.osc1WtSource, 0, 1);
        p.lfo1Shape      = std::clamp(p.lfo1Shape, 0, 3);
        p.lfo1RateHz     = std::clamp(p.lfo1RateHz, 0.05f, 16.0f);
        p.lfo1ToWt       = std::clamp(p.lfo1ToWt, -1.0f, 1.0f);
        p.lfo1ToCut      = std::clamp(p.lfo1ToCut, -1.0f, 1.0f);
        p.env2ToWt       = std::clamp(p.env2ToWt, -1.0f, 1.0f);
        for (auto& m : p.macros) m = std::clamp(m, 0.0f, 1.0f);
    }

    static void applySectionLocks(PatchRecipe& cand, const PatchRecipe& lockedBase, const SectionLocks& locks)
    {
        if (locks.osc) {
            cand.params.osc1WtSource    = lockedBase.params.osc1WtSource;
            cand.params.osc1Table       = lockedBase.params.osc1Table;
            cand.params.osc1Wave        = lockedBase.params.osc1Wave;
            cand.params.osc1WtPos       = lockedBase.params.osc1WtPos;
            cand.params.osc1Unison      = lockedBase.params.osc1Unison;
            cand.params.osc1DetuneCents = lockedBase.params.osc1DetuneCents;
            cand.params.osc1Width       = lockedBase.params.osc1Width;
            cand.params.osc1Level       = lockedBase.params.osc1Level;
            cand.params.subLevel        = lockedBase.params.subLevel;
            cand.customWt               = lockedBase.customWt;
        }
        if (locks.filter) {
            cand.params.fltType      = lockedBase.params.fltType;
            cand.params.fltSplitMode = lockedBase.params.fltSplitMode;
            cand.params.fltCutoffHz  = lockedBase.params.fltCutoffHz;
            cand.params.fltReso      = lockedBase.params.fltReso;
            cand.params.fltDrive     = lockedBase.params.fltDrive;
            cand.params.fltEnvAmt    = lockedBase.params.fltEnvAmt;
        }
        if (locks.env) {
            cand.params.env1AttackMs  = lockedBase.params.env1AttackMs;
            cand.params.env1DecayMs   = lockedBase.params.env1DecayMs;
            cand.params.env1Sustain   = lockedBase.params.env1Sustain;
            cand.params.env1ReleaseMs = lockedBase.params.env1ReleaseMs;
            cand.params.env2AttackMs  = lockedBase.params.env2AttackMs;
            cand.params.env2DecayMs   = lockedBase.params.env2DecayMs;
            cand.params.env2Sustain   = lockedBase.params.env2Sustain;
            cand.params.env2ReleaseMs = lockedBase.params.env2ReleaseMs;
            cand.params.punchAmtSt    = lockedBase.params.punchAmtSt;
            cand.params.punchDecayMs  = lockedBase.params.punchDecayMs;
        }
        if (locks.mod) {
            cand.params.lfo1Shape  = lockedBase.params.lfo1Shape;
            cand.params.lfo1RateHz = lockedBase.params.lfo1RateHz;
            cand.params.lfo1ToWt   = lockedBase.params.lfo1ToWt;
            cand.params.lfo1ToCut  = lockedBase.params.lfo1ToCut;
            cand.params.env2ToWt   = lockedBase.params.env2ToWt;
            cand.params.macros     = lockedBase.params.macros;
            cand.macros            = lockedBase.macros;
        }
        if (locks.play) {
            cand.params.voiceMode      = lockedBase.params.voiceMode;
            cand.params.glideMs        = lockedBase.params.glideMs;
            cand.params.pitchBendRange = lockedBase.params.pitchBendRange;
            cand.params.velSens        = lockedBase.params.velSens;
            cand.params.masterGainDb   = lockedBase.params.masterGainDb;
            cand.params.qualityMode    = lockedBase.params.qualityMode;
        }
    }

    // Built-in reference preset fingerprints (18 presets, 2 per type) for near-duplicate rejection.
    static const std::vector<AudioFingerprint>& getReferencePresetFingerprints()
    {
        static const std::vector<AudioFingerprint> fps = []() {
            std::vector<AudioFingerprint> out;
            out.reserve(kNumSoundTypes * 2);
            auto eng = std::make_unique<SolenEngine>();
            for (int t = 0; t < kNumSoundTypes; ++t) {
                for (int k = 0; k < 2; ++k) {
                    GeneratorControls c;
                    c.type = t;
                    c.mood = (k == 0) ? 0 : 1; // Rage & Pluggnb reference presets
                    c.brightness = (k == 0) ? 0.65f : 0.45f;
                    c.movement = 0.45f;
                    c.complexity = 0.55f;
                    c.weirdness = 0.20f;
                    const uint64_t seed = 0x501E0000ULL + static_cast<uint64_t>(t * 17 + k * 7919);
                    auto rec = synthesizeCandidate(c, seed);
                    RuntimePatchData rpd;
                    rpd.customWt = CustomWavetable::buildFromEmbedded(rec.customWt);
                    rpd.macros = rec.macros;
                    rpd.hasMacroRoutes = true;
                    rpd.fxOrder = rec.fxOrder;
                    rpd.numModRoutes = std::min(static_cast<int>(rec.modRoutes.size()), kMaxModRoutes);
                    for (int mr = 0; mr < rpd.numModRoutes; ++mr)
                        rpd.modRoutes[static_cast<size_t>(mr)] = rec.modRoutes[static_cast<size_t>(mr)];
                    auto rep = AudioScorer::evaluatePatch(*eng, rec.params, &rpd, rec.type);
                    if (rep.fingerprint.valid)
                        out.push_back(rep.fingerprint);
                }
            }
            return out;
        }();
        return fps;
    }

    static bool isNearDuplicate(const AudioFingerprint& fp,
                                const std::vector<AudioFingerprint>& recent,
                                float maxSim) noexcept
    {
        if (!fp.valid) return false;
        for (const auto& r : getReferencePresetFingerprints()) {
            if (AudioFingerprint::cosineSimilarity(fp, r) > maxSim)
                return true;
        }
        for (const auto& r : recent) {
            if (AudioFingerprint::cosineSimilarity(fp, r) > maxSim)
                return true;
        }
        return false;
    }

    // Core candidate search & scoring loop (used by Generate, Mutate, Breed, More Like This).
    static PatchRecipe generateBest(const GeneratorControls& ctrl,
                                    const PatchRecipe& currentLockedBase,
                                    const SectionLocks& locks,
                                    const std::vector<AudioFingerprint>& recentFingerprints,
                                    uint64_t baseSeed,
                                    GenerateBatchStats& stats,
                                    std::atomic<bool>* cancelFlag = nullptr,
                                    int numCandidates = 12)
    {
        const auto t0 = std::chrono::steady_clock::now();
        stats = {};
        auto eng = std::make_unique<SolenEngine>();
        PatchRecipe best;
        bool haveBest = false;

        // If all sections are locked, return currentLockedBase immediately
        const bool allLocked = locks.osc && locks.filter && locks.env && locks.mod && locks.play;
        if (allLocked) {
            best = currentLockedBase;
            stats.succeeded = true;
            stats.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            return best;
        }

        const float dupThresh = (static_cast<SoundType>(ctrl.type) == SoundType::S808) ? 0.9965f : 0.992f; // tuned for 808 diversity
        PatchRecipe fallbackPassing;
        bool haveFallback = false;

        for (int i = 0; i < numCandidates; ++i) {
            if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
                stats.cancelled = true;
                break;
            }
            const uint64_t candSeed = baseSeed + static_cast<uint64_t>(i + 1) * 0x9E3779B97F4A7C15ULL;
            PatchRecipe cand = synthesizeCandidate(ctrl, candSeed);
            applySectionLocks(cand, currentLockedBase, locks);

            RuntimePatchData rpd;
            rpd.customWt = CustomWavetable::buildFromEmbedded(cand.customWt);
            rpd.macros = cand.macros;
            rpd.hasMacroRoutes = true;

            ScoreReport rep = AudioScorer::evaluatePatch(*eng, cand.params, &rpd, cand.type);
            ++stats.candidatesTried;

            if (!rep.passed) {
                ++stats.candidatesRejected;
                continue;
            }

            if (isNearDuplicate(rep.fingerprint, recentFingerprints, dupThresh)) {
                rep.passed = false;
                rep.rejectReason = RejectReason::NearDuplicate;
                ++stats.nearDupRejected;
                ++stats.candidatesRejected;
                if (!haveFallback || rep.totalScore > fallbackPassing.score.totalScore) {
                    cand.score = rep;
                    fallbackPassing = cand;
                    haveFallback = true;
                }
                continue;
            }

            ++stats.candidatesPassed;
            cand.score = rep;
            if (!haveBest || cand.score.totalScore > best.score.totalScore) {
                best = std::move(cand);
                haveBest = true;
            }
        }

        if (!haveBest && haveFallback) {
            fallbackPassing.score.passed = true;
            fallbackPassing.score.rejectReason = RejectReason::None;
            best = std::move(fallbackPassing);
            haveBest = true;
        }

        stats.succeeded = haveBest && !stats.cancelled;
        stats.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return best;
    }

    static PatchRecipe mutateBest(const PatchRecipe& parent,
                                  const SectionLocks& locks,
                                  const std::vector<AudioFingerprint>& recentFingerprints,
                                  uint64_t baseSeed,
                                  GenerateBatchStats& stats,
                                  std::atomic<bool>* cancelFlag = nullptr,
                                  float strength = 0.28f,
                                  int numCandidates = 10)
    {
        const auto t0 = std::chrono::steady_clock::now();
        stats = {};
        auto eng = std::make_unique<SolenEngine>();
        PatchRecipe best;
        bool haveBest = false;

        for (int i = 0; i < numCandidates; ++i) {
            if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
                stats.cancelled = true;
                break;
            }
            const uint64_t seed = baseSeed + static_cast<uint64_t>(i + 1) * 0xBF58476D1CE4E5B9ULL;
            GenRng rng(seed);
            PatchRecipe cand = parent;
            cand.seed = seed;
            cand.name = parent.name.upToFirstOccurrenceOf(" [", false, false)
                      + " [M" + juce::String::toHexString(static_cast<int>(seed & 0xFF)).toUpperCase() + "]";

            auto jitter = [&](float v, float span) { return v + rng.range(-span, span) * strength; };
            auto jitterMul = [&](float v, float octSpan) { return v * std::pow(2.0f, rng.range(-octSpan, octSpan) * strength); };

            if (!locks.osc) {
                if (parent.customWt.frameCount == WavetableGenerator::kFrames) {
                    cand.customWt = WavetableGenerator::mutate(parent.customWt, strength * 0.85f, seed);
                    cand.params.osc1WtSource = 1;
                }
                cand.params.osc1WtPos = jitter(cand.params.osc1WtPos, 0.45f);
                if (cand.type != SoundType::S808) {
                    cand.params.osc1DetuneCents = jitter(cand.params.osc1DetuneCents, 12.0f);
                    cand.params.osc1Width = jitter(cand.params.osc1Width, 0.35f);
                }
                cand.params.subLevel = jitter(cand.params.subLevel, 0.25f);
            }
            if (!locks.filter) {
                cand.params.fltCutoffHz = jitterMul(cand.params.fltCutoffHz, 1.4f);
                cand.params.fltReso = jitter(cand.params.fltReso, 0.25f);
                cand.params.fltDrive = jitter(cand.params.fltDrive, 0.35f);
                cand.params.fltEnvAmt = jitter(cand.params.fltEnvAmt, 0.35f);
            }
            if (!locks.env) {
                cand.params.env1DecayMs = jitterMul(cand.params.env1DecayMs, 0.85f);
                cand.params.env1Sustain = jitter(cand.params.env1Sustain, 0.25f);
                cand.params.env1ReleaseMs = jitterMul(cand.params.env1ReleaseMs, 0.85f);
                cand.params.env2DecayMs = jitterMul(cand.params.env2DecayMs, 0.9f);
                if (cand.params.punchAmtSt > 0.5f)
                    cand.params.punchAmtSt = jitter(cand.params.punchAmtSt, 8.0f);
            }
            if (!locks.mod) {
                cand.params.lfo1RateHz = jitterMul(cand.params.lfo1RateHz, 1.1f);
                cand.params.lfo1ToWt = jitter(cand.params.lfo1ToWt, 0.35f);
                cand.params.lfo1ToCut = jitter(cand.params.lfo1ToCut, 0.30f);
                cand.params.env2ToWt = jitter(cand.params.env2ToWt, 0.35f);
            }
            clampEngineParams(cand.params);
            applySectionLocks(cand, parent, locks);

            RuntimePatchData rpd;
            rpd.customWt = CustomWavetable::buildFromEmbedded(cand.customWt);
            rpd.macros = cand.macros;
            rpd.hasMacroRoutes = true;

            ScoreReport rep = AudioScorer::evaluatePatch(*eng, cand.params, &rpd, cand.type);
            ++stats.candidatesTried;
            if (!rep.passed) {
                ++stats.candidatesRejected;
                continue;
            }
            // Reject exact clones of parent
            if (parent.score.fingerprint.valid &&
                AudioFingerprint::cosineSimilarity(rep.fingerprint, parent.score.fingerprint) > 0.9985f) {
                ++stats.nearDupRejected;
                ++stats.candidatesRejected;
                continue;
            }
            (void) recentFingerprints;
            ++stats.candidatesPassed;
            cand.score = rep;
            if (!haveBest || cand.score.totalScore > best.score.totalScore) {
                best = std::move(cand);
                haveBest = true;
            }
        }

        stats.succeeded = haveBest && !stats.cancelled;
        stats.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return best;
    }

    static PatchRecipe breedBest(const PatchRecipe& parentA,
                                 const PatchRecipe& parentB,
                                 const SectionLocks& locks,
                                 const std::vector<AudioFingerprint>& recentFingerprints,
                                 uint64_t baseSeed,
                                 GenerateBatchStats& stats,
                                 std::atomic<bool>* cancelFlag = nullptr,
                                 int numCandidates = 10)
    {
        const auto t0 = std::chrono::steady_clock::now();
        stats = {};
        auto eng = std::make_unique<SolenEngine>();
        PatchRecipe best;
        bool haveBest = false;

        for (int i = 0; i < numCandidates; ++i) {
            if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
                stats.cancelled = true;
                break;
            }
            const uint64_t seed = baseSeed + static_cast<uint64_t>(i + 1) * 0x94D049BB133111EBULL;
            GenRng rng(seed);
            const float alpha = rng.range(0.28f, 0.72f);
            auto lerp = [&](float a, float b) { return a * (1.0f - alpha) + b * alpha; };

            PatchRecipe cand = parentA;
            cand.seed = seed;
            cand.type = parentA.type;
            cand.mood = rng.chance(0.5f) ? parentA.mood : parentB.mood;
            cand.name = "Hybrid " + juce::String(soundTypeName(cand.type)) + " "
                      + juce::String::toHexString(static_cast<int>(seed & 0xFFF)).toUpperCase();

            cand.customWt = WavetableGenerator::breed(parentA.customWt, parentB.customWt, alpha, seed);
            cand.params.osc1WtSource = 1;
            cand.params.osc1WtPos       = lerp(parentA.params.osc1WtPos, parentB.params.osc1WtPos);
            cand.params.osc1Unison      = rng.chance(0.5f) ? parentA.params.osc1Unison : parentB.params.osc1Unison;
            cand.params.osc1DetuneCents = lerp(parentA.params.osc1DetuneCents, parentB.params.osc1DetuneCents);
            cand.params.osc1Width       = lerp(parentA.params.osc1Width, parentB.params.osc1Width);
            cand.params.osc1Level       = lerp(parentA.params.osc1Level, parentB.params.osc1Level);
            cand.params.subLevel        = lerp(parentA.params.subLevel, parentB.params.subLevel);

            cand.params.fltType      = rng.chance(0.5f) ? parentA.params.fltType : parentB.params.fltType;
            cand.params.fltSplitMode = rng.chance(0.5f) ? parentA.params.fltSplitMode : parentB.params.fltSplitMode;
            cand.params.fltCutoffHz  = std::exp(lerp(std::log(std::max(20.0f, parentA.params.fltCutoffHz)),
                                                     std::log(std::max(20.0f, parentB.params.fltCutoffHz))));
            cand.params.fltReso      = lerp(parentA.params.fltReso, parentB.params.fltReso);
            cand.params.fltDrive     = lerp(parentA.params.fltDrive, parentB.params.fltDrive);
            cand.params.fltEnvAmt    = lerp(parentA.params.fltEnvAmt, parentB.params.fltEnvAmt);

            cand.params.env1AttackMs  = lerp(parentA.params.env1AttackMs, parentB.params.env1AttackMs);
            cand.params.env1DecayMs   = lerp(parentA.params.env1DecayMs, parentB.params.env1DecayMs);
            cand.params.env1Sustain   = lerp(parentA.params.env1Sustain, parentB.params.env1Sustain);
            cand.params.env1ReleaseMs = lerp(parentA.params.env1ReleaseMs, parentB.params.env1ReleaseMs);
            cand.params.env2DecayMs   = lerp(parentA.params.env2DecayMs, parentB.params.env2DecayMs);
            cand.params.punchAmtSt    = lerp(parentA.params.punchAmtSt, parentB.params.punchAmtSt);

            cand.params.lfo1RateHz = lerp(parentA.params.lfo1RateHz, parentB.params.lfo1RateHz);
            cand.params.lfo1ToWt   = lerp(parentA.params.lfo1ToWt, parentB.params.lfo1ToWt);
            cand.params.lfo1ToCut  = lerp(parentA.params.lfo1ToCut, parentB.params.lfo1ToCut);
            cand.params.env2ToWt   = lerp(parentA.params.env2ToWt, parentB.params.env2ToWt);

            clampEngineParams(cand.params);
            applySectionLocks(cand, parentA, locks);

            RuntimePatchData rpd;
            rpd.customWt = CustomWavetable::buildFromEmbedded(cand.customWt);
            rpd.macros = cand.macros;
            rpd.hasMacroRoutes = true;

            ScoreReport rep = AudioScorer::evaluatePatch(*eng, cand.params, &rpd, cand.type);
            ++stats.candidatesTried;
            if (!rep.passed) {
                ++stats.candidatesRejected;
                continue;
            }
            (void) recentFingerprints;
            ++stats.candidatesPassed;
            cand.score = rep;
            if (!haveBest || cand.score.totalScore > best.score.totalScore) {
                best = std::move(cand);
                haveBest = true;
            }
        }

        stats.succeeded = haveBest && !stats.cancelled;
        stats.elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return best;
    }

    static PatchRecipe moreLikeThisBest(const PatchRecipe& parent,
                                        const SectionLocks& locks,
                                        const std::vector<AudioFingerprint>& recentFingerprints,
                                        uint64_t baseSeed,
                                        GenerateBatchStats& stats,
                                        std::atomic<bool>* cancelFlag = nullptr)
    {
        // Tighter neighborhood mutation + spectral similarity ranking toward parent (while rejecting exact clones)
        return mutateBest(parent, locks, recentFingerprints, baseSeed ^ 0x4D4C54ULL, stats, cancelFlag, 0.20f, 10);
    }
};

// Offline 48 kHz / 24-bit WAV exporter for Drag-Out WAV, Save-to-File fallback, and demo rendering.
class WavExporter {
public:
    static juce::String sanitizeFilename(const juce::String& raw)
    {
        juce::String out;
        for (int i = 0; i < raw.length(); ++i) {
            const auto ch = raw[i];
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')
                out += ch;
            else if (ch == ' ')
                out += '_';
        }
        return out.isEmpty() ? "Solen_Sound" : out;
    }

    static bool exportPatchToWav(const EngineParams& params,
                                 const RuntimePatchData* patchData,
                                 SoundType type,
                                 const juce::File& outFile,
                                 double sampleRate = 48000.0,
                                 bool normalizeToTargetRms = false,
                                 float targetRmsDb = -14.0f)
    {
        int midiNote = 60;
        float holdSec = 1.6f;
        float tailSec = 1.2f;
        switch (type) {
            case SoundType::S808:    midiNote = 41; holdSec = 1.8f; tailSec = 1.0f; break; // F1
            case SoundType::Bass:    midiNote = 45; holdSec = 1.5f; tailSec = 0.8f; break; // A1
            case SoundType::Pad:
            case SoundType::Texture: midiNote = 60; holdSec = 2.6f; tailSec = 1.8f; break; // C4
            case SoundType::Pluck:   midiNote = 64; holdSec = 0.5f; tailSec = 1.1f; break; // E4
            case SoundType::Bell:    midiNote = 67; holdSec = 0.6f; tailSec = 1.8f; break; // G4
            case SoundType::Keys:    midiNote = 60; holdSec = 1.4f; tailSec = 1.2f; break; // C4
            case SoundType::FX:      midiNote = 60; holdSec = 1.8f; tailSec = 1.2f; break;
            case SoundType::Lead:
            default:                 midiNote = 64; holdSec = 1.5f; tailSec = 0.9f; break; // E4
        }

        const int holdSamples = static_cast<int>(holdSec * sampleRate);
        const int totalSamples = static_cast<int>((holdSec + tailSec) * sampleRate);

        juce::AudioBuffer<float> buf(2, totalSamples);
        buf.clear();

        auto eng = std::make_unique<SolenEngine>();
        eng->prepare(sampleRate);

        const int block = 256;
        for (int pos = 0; pos < totalSamples; pos += block) {
            const int n = std::min(block, totalSamples - pos);
            juce::AudioBuffer<float> sub(buf.getArrayOfWritePointers(), 2, pos, n);
            juce::MidiBuffer midi;
            if (pos == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, midiNote, 0.90f), 0);
            if (holdSamples >= pos && holdSamples < pos + n)
                midi.addEvent(juce::MidiMessage::noteOff(1, midiNote), holdSamples - pos);
            eng->processBlock(sub, midi, params, patchData);
        }

        if (normalizeToTargetRms) {
            double sumSq = 0.0;
            float peak = 1.0e-6f;
            for (int ch = 0; ch < 2; ++ch) {
                const float* d = buf.getReadPointer(ch);
                for (int i = 0; i < totalSamples; ++i) {
                    sumSq += static_cast<double>(d[i]) * d[i];
                    peak = std::max(peak, std::abs(d[i]));
                }
            }
            const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(totalSamples * 2)));
            const float targetRms = std::pow(10.0f, targetRmsDb / 20.0f);
            float gain = (rms > 1.0e-5f) ? (targetRms / rms) : 1.0f;
            if (peak * gain > 0.89125f) // cap peak at -1.0 dBFS
                gain = 0.89125f / peak;
            buf.applyGain(gain);
        }

        outFile.getParentDirectory().createDirectory();
        outFile.deleteFile();
        auto stream = std::make_unique<juce::FileOutputStream>(outFile);
        if (!stream || !stream->openedOk())
            return false;

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer(
            wav.createWriterFor(stream.get(), sampleRate, 2, 24, {}, 0));
        if (!writer)
            return false;
        stream.release(); // writer owns stream
        return writer->writeFromAudioSampleBuffer(buf, 0, totalSamples);
    }
};

} // namespace solen
