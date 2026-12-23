#pragma once
#include "Params.h"
#include "State.h"
#include "WavetableBank.h"
#include "SolenFilters.h"
#include "Microtuning.h"
#include "ModMatrix.h"
#include "OscillatorModes.h"
#include "EffectsRack.h"
#include "FastMath.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace solen {

// Immutable audio-thread-safe snapshot published atomically when patch/wavetable/mod/fx/tuning changes.
struct RuntimePatchData {
    CustomWavetable customWt;
    CustomSample customSample;
    std::array<MacroDefinition, 4> macros{};
    bool hasMacroRoutes = false;

    // Stage 4 lock-free runtime data
    std::array<ModRoute, kMaxModRoutes> modRoutes{};
    int numModRoutes = 0;
    std::array<int, kNumEffects> fxOrder = { 0, 1, 2, 3, 4, 5, 6 };
    MicrotuningTable customScala = MicrotuningTable::makePreset(TuningMode::Equal12);
    bool hasCustomScala = false;
    uint64_t randomSeed = 0x501E4000C0FFEE11ULL;
};

struct EngineParams {
    // Stage 1
    int osc1Wave = 2;
    float osc1DetuneCents = 6.0f;
    float osc1Level = 0.80f;
    float subLevel = 0.25f;

    float fltCutoffHz = 4200.0f;
    float fltReso = 0.15f;
    float fltEnvAmt = 0.35f;

    float env1AttackMs = 3.0f;
    float env1DecayMs = 280.0f;
    float env1Sustain = 0.65f;
    float env1ReleaseMs = 180.0f;

    int voiceMode = 0;
    float glideMs = 45.0f;
    int pitchBendRange = 12;
    float velSens = 0.70f;
    float masterGainDb = -3.0f;

    // Stage 2
    int osc1Table = 0;
    float osc1WtPos = 0.0f;
    int osc1Unison = 2;
    float osc1Width = 1.0f;

    int fltType = 4;      // SplitFold
    int fltSplitMode = 0; // Wavefold
    float fltDrive = 0.25f;

    float env2AttackMs = 5.0f;
    float env2DecayMs = 320.0f;
    float env2Sustain = 0.25f;
    float env2ReleaseMs = 200.0f;

    float punchAmtSt = 0.0f;
    float punchDecayMs = 38.0f;

    int qualityMode = 0; // 0 = HQ (2x OS), 1 = Eco (1x)

    // Stage 3
    int osc1WtSource = 0; // 0 = Bank, 1 = Generated
    int lfo1Shape = 0;    // 0 = Sine, 1 = Triangle, 2 = Saw, 3 = Drift
    float lfo1RateHz = 1.5f;
    float lfo1ToWt = 0.0f;
    float lfo1ToCut = 0.0f;
    float env2ToWt = 0.0f;
    std::array<float, 4> macros = { 0.5f, 0.5f, 0.5f, 0.5f };

    // Stage 4: 3 Oscillator Slots + Noise
    int osc1Mode = 0;
    int osc1Semi = 0;

    int osc2Mode = 0;
    int osc2Table = 1;
    float osc2WtPos = 0.25f;
    int osc2Semi = 0;
    float osc2DetuneCents = 8.0f;
    int osc2Unison = 1;
    float osc2Width = 0.80f;
    float osc2Level = 0.0f;

    int osc3Mode = 0;
    int osc3Table = 4;
    float osc3WtPos = 0.50f;
    int osc3Semi = 12;
    float osc3DetuneCents = 6.0f;
    int osc3Unison = 1;
    float osc3Width = 0.80f;
    float osc3Level = 0.0f;

    int noiseType = 0;
    float noiseLevel = 0.0f;
    float noiseTone = 0.75f;

    // Stage 4: Mod Env 3, LFO 2, Sync, Random Lock
    float env3AttackMs = 10.0f;
    float env3DecayMs = 350.0f;
    float env3Sustain = 0.0f;
    float env3ReleaseMs = 250.0f;

    int lfo1Sync = 0;
    int lfo2Shape = 1;
    float lfo2RateHz = 0.8f;
    int lfo2Sync = 0;
    bool randLock = false;

    // Stage 4: Effects Rack & Microtuning
    FxParams fx;
    int tuningMode = 0;
    double hostBpm = 140.0;
};

// Lock-free single-producer / single-consumer ring buffer for the live UI oscilloscope.
class ScopeBuffer {
public:
    static constexpr int kSize = 512;

    void push(float sample) noexcept
    {
        const int idx = writeIndex_.load(std::memory_order_relaxed);
        data_[static_cast<size_t>(idx)] = sample;
        writeIndex_.store((idx + 1) & (kSize - 1), std::memory_order_relaxed);
    }

    void copyLatest(float* dest, int numSamples) const noexcept
    {
        const int head = writeIndex_.load(std::memory_order_relaxed);
        const int n = std::min(numSamples, kSize);
        const int start = (head - n) & (kSize - 1);
        for (int i = 0; i < n; ++i)
            dest[i] = data_[static_cast<size_t>((start + i) & (kSize - 1))];
    }

    void clear() noexcept
    {
        data_.fill(0.0f);
        writeIndex_.store(0, std::memory_order_relaxed);
    }

private:
    std::array<float, kSize> data_{};
    std::atomic<int> writeIndex_{ 0 };
};

// Click-free exponential ADSR envelope with smooth curves.
class SmoothADSR {
public:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    void reset() noexcept
    {
        stage_ = Stage::Idle;
        value_ = 0.0f;
    }

    void noteOn() noexcept { stage_ = Stage::Attack; }

    void noteOff() noexcept
    {
        if (stage_ != Stage::Idle)
            stage_ = Stage::Release;
    }

    bool isActive() const noexcept { return stage_ != Stage::Idle; }
    float getValue() const noexcept { return value_; }

    float process(double sr, float attackMs, float decayMs, float sustain, float releaseMs) noexcept
    {
        const float sus = std::clamp(sustain, 0.0f, 1.0f);
        switch (stage_) {
            case Stage::Idle:
                value_ = 0.0f;
                return 0.0f;

            case Stage::Attack: {
                if (attackMs != lastAttMs_ || sr != lastSr_) {
                    lastAttMs_ = attackMs;
                    lastSr_ = sr;
                    const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(0.5f, attackMs)));
                    attCoeff_ = 1.0f - std::exp(-3.8f / samples);
                }
                value_ += (1.02f - value_) * attCoeff_;
                if (value_ >= 1.0f) {
                    value_ = 1.0f;
                    stage_ = Stage::Decay;
                }
                return value_;
            }

            case Stage::Decay: {
                if (decayMs != lastDecMs_ || sr != lastSr_) {
                    lastDecMs_ = decayMs;
                    lastSr_ = sr;
                    const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, decayMs)));
                    decCoeff_ = 1.0f - std::exp(-5.0f / samples);
                }
                value_ += (sus - value_) * decCoeff_;
                if (std::abs(value_ - sus) < 1.0e-4f) {
                    value_ = sus;
                    stage_ = Stage::Sustain;
                }
                return value_;
            }

            case Stage::Sustain:
                value_ = sus;
                return value_;

            case Stage::Release: {
                if (releaseMs != lastRelMs_ || sr != lastSr_) {
                    lastRelMs_ = releaseMs;
                    lastSr_ = sr;
                    const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, releaseMs)));
                    relCoeff_ = 1.0f - std::exp(-6.0f / samples);
                }
                value_ += (0.0f - value_) * relCoeff_;
                if (value_ < 1.0e-5f) {
                    value_ = 0.0f;
                    stage_ = Stage::Idle;
                }
                return value_;
            }
        }
        return 0.0f;
    }

private:
    Stage stage_ = Stage::Idle;
    float value_ = 0.0f;
    double lastSr_ = 0.0;
    float lastAttMs_ = -1.0f, attCoeff_ = 0.0f;
    float lastDecMs_ = -1.0f, decCoeff_ = 0.0f;
    float lastRelMs_ = -1.0f, relCoeff_ = 0.0f;
};

// Fast exponential pitch punch envelope for 808 knock & transient snap.
class PunchEnv {
public:
    void reset() noexcept { value_ = 0.0f; }
    void trigger() noexcept { value_ = 1.0f; }

    float process(double sr, float decayMs) noexcept
    {
        if (value_ < 1.0e-5f) {
            value_ = 0.0f;
            return 0.0f;
        }
        if (decayMs != lastDecMs_ || sr != lastSr_) {
            lastDecMs_ = decayMs;
            lastSr_ = sr;
            const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(4.0f, decayMs)));
            mult_ = std::exp(-5.5f / samples);
        }
        const float out = value_;
        value_ *= mult_;
        return out;
    }

private:
    float value_ = 0.0f;
    double lastSr_ = 0.0;
    float lastDecMs_ = -1.0f;
    float mult_ = 0.99f;
};

// Lightweight per-voice LFO (Sine, Triangle, Saw, Smooth Drift).
class VoiceLfo {
public:
    void reset(uint32_t seed = 0x501E3A11u) noexcept
    {
        phase_ = 0.0;
        driftTarget_ = 0.0f;
        driftCurrent_ = 0.0f;
        rng_ = (seed != 0u) ? seed : 0x501E3A11u;
    }

    float process(double sr, float rateHz, int shape) noexcept
    {
        const double inc = std::clamp(static_cast<double>(rateHz), 0.02, 40.0) / sr;
        phase_ += inc;
        bool wrapped = false;
        if (phase_ >= 1.0) {
            phase_ -= std::floor(phase_);
            wrapped = true;
        }

        const float p = static_cast<float>(phase_);
        switch (shape) {
            case 0: return FastSinLUT::instance().sinPhase(phase_);
            case 1: return 1.0f - 4.0f * std::abs(p - 0.5f);
            case 2: return 2.0f * p - 1.0f;
            case 3:
            default: {
                if (wrapped) {
                    rng_ = rng_ * 1664525u + 1013904223u;
                    driftTarget_ = (static_cast<float>((rng_ >> 8) & 0xFFFFu) / 32768.0f) - 1.0f;
                }
                const float smooth = std::clamp(static_cast<float>(inc * 8.0), 0.0005f, 0.25f);
                driftCurrent_ += (driftTarget_ - driftCurrent_) * smooth;
                return driftCurrent_;
            }
        }
    }

private:
    double phase_ = 0.0;
    float driftTarget_ = 0.0f;
    float driftCurrent_ = 0.0f;
    uint32_t rng_ = 0x501E3A11u;
};

class SolenVoice {
public:
    static constexpr int kMaxUnison = 7;

    void reset() noexcept
    {
        active_ = false;
        held_ = false;
        sustained_ = false;
        midiNote_ = -1;
        velocity_ = 1.0f;
        age_ = 0;
        currentPitchNote_ = 60.0;
        targetPitchNote_ = 60.0;
        phases_.fill(0.0);
        phaseSub_ = 0.0;
        sideLpState_ = 0.0f;
        ampEnv_.reset();
        fltEnv_.reset();
        modEnv_.reset();
        punchEnv_.reset();
        lfo1_.reset();
        lfo2_.reset();
        osc1ModeDsp_.reset();
        osc2Dsp_.reset();
        osc3Dsp_.reset();
        noiseGen_.reset();
        filterL_.reset();
        filterR_.reset();
        stealFadeSamples_ = 0;
        stealFadeTotal_ = 1;
        lastL_ = lastR_ = 0.0f;
        voiceRandVal_ = 0.0f;
        voiceRng_ = 0x12345678u;
    }

    void startNote(int midiNote, float velocity, uint64_t age, bool legato,
                   bool doGlide, double startPitchNote, double sr,
                   uint32_t voiceSeed, const EngineParams& p) noexcept
    {
        const bool wasActive = active_;
        if (wasActive && !legato) {
            stealFadeTotal_ = std::max(1, static_cast<int>(sr * 0.003));
            stealFadeSamples_ = stealFadeTotal_;
        }

        midiNote_ = midiNote;
        velocity_ = velocity;
        age_ = age;
        held_ = true;
        sustained_ = false;
        targetPitchNote_ = static_cast<double>(midiNote);

        currentPitchNote_ = doGlide ? startPitchNote : targetPitchNote_;

        if (!legato || !wasActive) {
            static constexpr std::array<double, kMaxUnison> kUnisonPhases = {
                0.0, 0.0, 0.37, 0.61, 0.19, 0.79, 0.47
            };
            phases_ = kUnisonPhases;
            phaseSub_ = 0.0;
            sideLpState_ = 0.0f;
            filterL_.reset();
            filterR_.reset();
            ampEnv_.noteOn();
            fltEnv_.noteOn();
            modEnv_.noteOn();
            punchEnv_.trigger();

            voiceRng_ = (voiceSeed != 0u) ? voiceSeed : 0x501E4111u;
            // Controlled randomness value per note in [-1, +1]
            uint32_t r = voiceRng_;
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            voiceRng_ = r;
            voiceRandVal_ = (static_cast<float>(r & 0xFFFFu) / 32768.0f) - 1.0f;

            lfo1_.reset(voiceRng_ ^ 0xA5A51234u);
            lfo2_.reset(voiceRng_ ^ 0x3C3C9876u);

            if (p.osc1Mode != 0)
                osc1ModeDsp_.noteOn(voiceRng_, p.osc1WtPos, true);
            if (p.osc2Level > 0.0005f)
                osc2Dsp_.noteOn(voiceRng_, p.osc2WtPos, true);
            if (p.osc3Level > 0.0005f)
                osc3Dsp_.noteOn(voiceRng_, p.osc3WtPos, true);
            noiseGen_.reset();
        }
        active_ = true;
    }

    void releaseNote() noexcept
    {
        held_ = false;
        sustained_ = false;
        ampEnv_.noteOff();
        fltEnv_.noteOff();
        modEnv_.noteOff();
    }

    void forceStop() noexcept
    {
        held_ = false;
        sustained_ = false;
        ampEnv_.reset();
        fltEnv_.reset();
        modEnv_.reset();
        punchEnv_.reset();
        lfo1_.reset();
        lfo2_.reset();
        active_ = false;
    }

    bool isActive() const noexcept { return active_; }
    bool isHeld() const noexcept { return held_; }
    bool isSustained() const noexcept { return sustained_; }
    void setSustained(bool s) noexcept { sustained_ = s; }
    int getMidiNote() const noexcept { return midiNote_; }
    uint64_t getAge() const noexcept { return age_; }
    double getCurrentPitchNote() const noexcept { return currentPitchNote_; }
    float getEnvValue() const noexcept { return ampEnv_.getValue(); }

    void renderSample(double sr, const EngineParams& p, const WavetableBank& wtBank,
                      const CustomWavetable* customWt, const CustomSample* customSample,
                      const MicrotuningTable& tuning,
                      const RuntimePatchData* patchData,
                      float pitchBendSemitones, float cutoffHz, float reso, float drive,
                      float envAmt, float detuneCents, float width, float wtPos,
                      float osc1Level, float subLevel,
                      float lfo1RateHz, float lfo2RateHz,
                      float lfo1ToWt, float lfo1ToCut, float env2ToWt,
                      float punchAmtSt, float env1DecayMs, float env1ReleaseMs,
                      const std::array<float, 4>& macroVals,
                      float& outL, float& outR) noexcept
    {
        if (!active_) {
            outL = outR = 0.0f;
            return;
        }

        const float ampVal = ampEnv_.process(sr, p.env1AttackMs, env1DecayMs, p.env1Sustain, env1ReleaseMs);
        if (!ampEnv_.isActive()) {
            active_ = false;
            outL = outR = 0.0f;
            return;
        }

        const float fltVal = fltEnv_.process(sr, p.env2AttackMs, p.env2DecayMs, p.env2Sustain, p.env2ReleaseMs);
        const float punchVal = punchEnv_.process(sr, p.punchDecayMs);

        const bool hasModRoutes = (patchData != nullptr && patchData->numModRoutes > 0);
        const float modEnvVal = hasModRoutes
                              ? modEnv_.process(sr, p.env3AttackMs, p.env3DecayMs, p.env3Sustain, p.env3ReleaseMs)
                              : 0.0f;

        const bool needLfo1 = hasModRoutes || std::abs(lfo1ToWt) > 1.0e-5f || std::abs(lfo1ToCut) > 1.0e-5f;
        const float lfo1Val = needLfo1 ? lfo1_.process(sr, lfo1RateHz, p.lfo1Shape) : 0.0f;
        const float lfo2Val = hasModRoutes ? lfo2_.process(sr, lfo2RateHz, p.lfo2Shape) : 0.0f;

        // Evaluate Stage 4 Modulation Matrix
        ModOffsets modOff;
        if (hasModRoutes) {
            const float srcVals[kNumModSources] = {
                ampVal,
                fltVal,
                modEnvVal,
                lfo1Val,
                lfo2Val,
                (macroVals[0] - 0.5f) * 2.0f,
                (macroVals[1] - 0.5f) * 2.0f,
                (macroVals[2] - 0.5f) * 2.0f,
                (macroVals[3] - 0.5f) * 2.0f,
                velocity_,
                voiceRandVal_
            };
            const int nRoutes = std::min(patchData->numModRoutes, kMaxModRoutes);
            for (int r = 0; r < nRoutes; ++r) {
                const auto& rt = patchData->modRoutes[static_cast<size_t>(r)];
                if (!rt.enabled || rt.dest == ModDest::None || std::abs(rt.depth) < 1.0e-5f)
                    continue;
                const int sIdx = std::clamp(static_cast<int>(rt.source), 0, kNumModSources - 1);
                modOff.add(rt.dest, srcVals[sIdx] * rt.depth);
            }
        }

        // Pitch glide (cached coeff)
        if (std::abs(targetPitchNote_ - currentPitchNote_) > 1.0e-5) {
            if (p.glideMs <= 0.1f) {
                currentPitchNote_ = targetPitchNote_;
            } else {
                if (p.glideMs != lastGlideMs_ || sr != lastGlideSr_) {
                    lastGlideMs_ = p.glideMs;
                    lastGlideSr_ = sr;
                    const double tau = sr * 0.001 * static_cast<double>(p.glideMs) * 0.25;
                    glideCoeff_ = 1.0 - std::exp(-1.0 / std::max(1.0, tau));
                }
                currentPitchNote_ += (targetPitchNote_ - currentPitchNote_) * glideCoeff_;
            }
        }

        const double notePitch = currentPitchNote_
                               + static_cast<double>(pitchBendSemitones)
                               + static_cast<double>(punchVal * punchAmtSt);
        if (notePitch != lastNotePitch_ || &tuning != lastTuningPtr_) {
            lastNotePitch_ = notePitch;
            lastTuningPtr_ = &tuning;
            cachedBaseFreq_ = tuning.noteToHz(notePitch);
        }
        const double baseFreq = cachedBaseFreq_;

        // --- Oscillator 1 ---
        const float effOsc1Level = std::clamp(osc1Level + modOff.get(ModDest::Osc1Level), 0.0f, 1.5f);
        const float effOsc1Det = std::clamp(detuneCents + modOff.get(ModDest::Osc1Detune) * 30.0f, 0.0f, 50.0f);
        const float modWtPos = std::clamp(wtPos + lfo1Val * lfo1ToWt * 0.5f + fltVal * env2ToWt + modOff.get(ModDest::Osc1WtPos), 0.0f, 1.0f);
        const double osc1PitchShift = static_cast<double>(p.osc1Semi) + static_cast<double>(modOff.get(ModDest::Osc1Pitch) * 24.0f);
        double osc1Freq = baseFreq;
        if (std::abs(osc1PitchShift) > 1.0e-5) {
            if (osc1PitchShift != lastOsc1Pitch_) {
                lastOsc1Pitch_ = osc1PitchShift;
                cachedOsc1Ratio_ = std::pow(2.0, osc1PitchShift / 12.0);
            }
            osc1Freq = baseFreq * cachedOsc1Ratio_;
        }
        const bool useCustom = (p.osc1WtSource == 1 && customWt != nullptr && customWt->valid);

        float oscL = 0.0f;
        float oscR = 0.0f;

        if (p.osc1Mode == 0) {
            // Exact Stage 2/3 band-limited mipmapped wavetable path for 100% legacy & aliasing parity
            auto sampleOsc = [&](double ph, double dt) noexcept -> float {
                if (useCustom)
                    return customWt->sample(modWtPos, ph, dt);
                return wtBank.sample(p.osc1Table, p.osc1Wave, modWtPos, ph, dt);
            };

            const int unison = std::clamp(p.osc1Unison, 1, kMaxUnison);
            if (unison == 1 || effOsc1Det <= 0.01f) {
                const double freq = std::min(osc1Freq, sr * 0.45);
                const double dt = freq / sr;
                const float s = sampleOsc(phases_[0], dt);
                phases_[0] += dt;
                if (phases_[0] >= 1.0) phases_[0] -= 1.0;
                oscL = s;
                oscR = s;
            } else if (unison == 2) {
                if (effOsc1Det != lastUni2Det_) {
                    lastUni2Det_ = effOsc1Det;
                    cachedUni2Ratio_ = std::pow(2.0, static_cast<double>(effOsc1Det) / 1200.0);
                    cachedUni2InvRatio_ = 1.0 / cachedUni2Ratio_;
                }
                const double invSr = 1.0 / sr;
                const double maxF = sr * 0.45;
                const double dt0 = std::min(osc1Freq * cachedUni2Ratio_, maxF) * invSr;
                const double dt1 = std::min(osc1Freq * cachedUni2InvRatio_, maxF) * invSr;
                const float s0 = sampleOsc(phases_[0], dt0);
                const float s1 = sampleOsc(phases_[1], dt1);
                phases_[0] += dt0; if (phases_[0] >= 1.0) phases_[0] -= 1.0;
                phases_[1] += dt1; if (phases_[1] >= 1.0) phases_[1] -= 1.0;

                const float mid = 0.5f * (s0 + s1);
                const float side = 0.5f * (s0 - s1) * width;
                oscL = mid + side;
                oscR = mid - side;
            } else {
                if (unison != lastUniN_ || effOsc1Det != lastUniNDet_ || width != lastUniNWidth_) {
                    lastUniN_ = unison;
                    lastUniNDet_ = effOsc1Det;
                    lastUniNWidth_ = width;
                    static constexpr std::array<float, kMaxUnison> kOffsets = {
                        0.0f, -1.0f, 1.0f, -0.58f, 0.58f, -0.29f, 0.29f
                    };
                    const float normScale = (1.0f / std::sqrt(static_cast<float>(unison))) * 1.35f;
                    for (int u = 0; u < unison; ++u) {
                        const float off = kOffsets[static_cast<size_t>(u)];
                        uniNRatio_[static_cast<size_t>(u)] = std::pow(2.0, static_cast<double>(off * effOsc1Det) / 1200.0);
                        const float pan = std::clamp(off * width, -1.0f, 1.0f);
                        uniNGainL_[static_cast<size_t>(u)] = std::sqrt(0.5f * (1.0f - pan)) * normScale;
                        uniNGainR_[static_cast<size_t>(u)] = std::sqrt(0.5f * (1.0f + pan)) * normScale;
                    }
                }
                const double invSr = 1.0 / sr;
                const double maxF = sr * 0.45;
                float sumL = 0.0f, sumR = 0.0f;
                for (int u = 0; u < unison; ++u) {
                    const double dt = std::min(osc1Freq * uniNRatio_[static_cast<size_t>(u)], maxF) * invSr;
                    const float s = sampleOsc(phases_[static_cast<size_t>(u)], dt);
                    phases_[static_cast<size_t>(u)] += dt;
                    if (phases_[static_cast<size_t>(u)] >= 1.0) phases_[static_cast<size_t>(u)] -= 1.0;

                    sumL += s * uniNGainL_[static_cast<size_t>(u)];
                    sumR += s * uniNGainR_[static_cast<size_t>(u)];
                }
                oscL = sumL;
                oscR = sumR;
            }
        } else {
            // Stage 4 Osc 1 Modes: FM, Granular, Sample, Physical Modeling
            const int uni = (p.qualityMode == 1) ? std::min(p.osc1Unison, 3) : p.osc1Unison;
            osc1ModeDsp_.processSample(static_cast<OscMode>(std::clamp(p.osc1Mode, 0, kNumOscModes - 1)),
                                       osc1Freq, sr, p.osc1Table, p.osc1Wave, modWtPos, effOsc1Det,
                                       uni, width, useCustom, wtBank, customWt, customSample,
                                       voiceRng_, oscL, oscR);
        }

        // Mono-low side high-pass below ~130 Hz so unison stereo spread never washes out bass/808
        if (width > 0.01f && (p.osc1Unison >= 3 || p.osc1Mode != 0)) {
            if (sr != lastSideSr_) {
                lastSideSr_ = sr;
                sideLpAlpha_ = 1.0f - std::exp(-6.2831853f * 130.0f / static_cast<float>(sr));
            }
            const float mid = 0.5f * (oscL + oscR);
            const float side = 0.5f * (oscL - oscR);
            sideLpState_ += sideLpAlpha_ * (side - sideLpState_);
            const float cleanSide = side - sideLpState_;
            oscL = mid + cleanSide;
            oscR = mid - cleanSide;
        }

        float sigL = oscL * effOsc1Level;
        float sigR = oscR * effOsc1Level;

        // --- Oscillator 2 (Stage 4) ---
        const float effOsc2Level = std::clamp(p.osc2Level + modOff.get(ModDest::Osc2Level), 0.0f, 1.5f);
        if (effOsc2Level > 0.0005f) {
            const double osc2Pitch = static_cast<double>(p.osc2Semi) + static_cast<double>(modOff.get(ModDest::Osc2Pitch) * 24.0f);
            double osc2Freq = baseFreq;
            if (std::abs(osc2Pitch) > 1.0e-5) {
                if (osc2Pitch != lastOsc2Pitch_) {
                    lastOsc2Pitch_ = osc2Pitch;
                    cachedOsc2Ratio_ = std::pow(2.0, osc2Pitch / 12.0);
                }
                osc2Freq = baseFreq * cachedOsc2Ratio_;
            }
            const float pos2 = std::clamp(p.osc2WtPos + modOff.get(ModDest::Osc2WtPos), 0.0f, 1.0f);
            const int uni2 = (p.qualityMode == 1) ? std::min(p.osc2Unison, 2) : p.osc2Unison;
            float o2L = 0.0f, o2R = 0.0f;
            osc2Dsp_.processSample(static_cast<OscMode>(std::clamp(p.osc2Mode, 0, kNumOscModes - 1)),
                                   osc2Freq, sr, p.osc2Table, 2, pos2, p.osc2DetuneCents,
                                   uni2, p.osc2Width, false, wtBank, customWt, customSample,
                                   voiceRng_, o2L, o2R);
            sigL += o2L * effOsc2Level;
            sigR += o2R * effOsc2Level;
        }

        // --- Oscillator 3 (Stage 4) ---
        const float effOsc3Level = std::clamp(p.osc3Level + modOff.get(ModDest::Osc3Level), 0.0f, 1.5f);
        if (effOsc3Level > 0.0005f) {
            const double osc3Pitch = static_cast<double>(p.osc3Semi) + static_cast<double>(modOff.get(ModDest::Osc3Pitch) * 24.0f);
            double osc3Freq = baseFreq;
            if (std::abs(osc3Pitch) > 1.0e-5) {
                if (osc3Pitch != lastOsc3Pitch_) {
                    lastOsc3Pitch_ = osc3Pitch;
                    cachedOsc3Ratio_ = std::pow(2.0, osc3Pitch / 12.0);
                }
                osc3Freq = baseFreq * cachedOsc3Ratio_;
            }
            const float pos3 = std::clamp(p.osc3WtPos + modOff.get(ModDest::Osc3WtPos), 0.0f, 1.0f);
            const int uni3 = (p.qualityMode == 1) ? std::min(p.osc3Unison, 2) : p.osc3Unison;
            float o3L = 0.0f, o3R = 0.0f;
            osc3Dsp_.processSample(static_cast<OscMode>(std::clamp(p.osc3Mode, 0, kNumOscModes - 1)),
                                   osc3Freq, sr, p.osc3Table, 2, pos3, p.osc3DetuneCents,
                                   uni3, p.osc3Width, false, wtBank, customWt, customSample,
                                   voiceRng_, o3L, o3R);
            sigL += o3L * effOsc3Level;
            sigR += o3R * effOsc3Level;
        }

        // --- Noise Generator (Stage 4) ---
        const float effNoiseLevel = std::clamp(p.noiseLevel + modOff.get(ModDest::NoiseLevel), 0.0f, 1.0f);
        if (effNoiseLevel > 0.0005f) {
            const float n = noiseGen_.process(static_cast<NoiseType>(std::clamp(p.noiseType, 0, kNumNoiseTypes - 1)),
                                              p.noiseTone, voiceRng_);
            sigL += n * effNoiseLevel;
            sigR += n * effNoiseLevel;
        }

        // --- Phase-locked mono Sub (-1 octave sine) ---
        const float effSubLevel = std::clamp(subLevel + modOff.get(ModDest::SubLevel), 0.0f, 1.5f);
        const double subDt = std::min(baseFreq * 0.5, sr * 0.45) / sr;
        if (effSubLevel > 1.0e-5f) {
            const float subSample = FastSinLUT::instance().sinPhase(phaseSub_) * effSubLevel;
            sigL += subSample;
            sigR += subSample;
        }
        phaseSub_ += subDt;
        if (phaseSub_ >= 1.0) phaseSub_ -= 1.0;

        // --- Filter (shared g across L/R and 2x OS sub-samples, cached when cutoff steady) ---
        const float totalCutOct = envAmt * fltVal * 4.0f
                                + lfo1ToCut * lfo1Val * 3.2f
                                + modOff.get(ModDest::FilterCutoff) * 4.5f;
        const float effCut = (std::abs(totalCutOct) > 1.0e-6f)
                           ? std::clamp(cutoffHz * fastExp2f(totalCutOct), 20.0f, 20000.0f)
                           : std::clamp(cutoffHz, 20.0f, 20000.0f);
        const float effReso = std::clamp(reso + modOff.get(ModDest::FilterReso) * 0.75f, 0.0f, 0.90f);
        const float effDrive = std::clamp(drive + modOff.get(ModDest::FilterDrive) * 0.85f, 0.0f, 1.0f);

        const auto fType = static_cast<FilterType>(std::clamp(p.fltType, 0, 4));
        const auto sMode = static_cast<SplitMode>(std::clamp(p.fltSplitMode, 0, 2));
        const bool oversample2x = (p.qualityMode == 0);
        const double srEff = oversample2x ? (sr * 2.0) : sr;
        if (std::abs(effCut - lastFilterFc_) > 0.005f || srEff != lastFilterSr_) {
            lastFilterFc_ = effCut;
            lastFilterSr_ = srEff;
            cachedFilterG_ = SolenFilterChannel::computeG(effCut, srEff);
        }

        float fL = filterL_.processWithG(sigL, cachedFilterG_, effReso, effDrive, fType, sMode, sr, oversample2x, -1.0f);
        float fR = filterR_.processWithG(sigR, cachedFilterG_, effReso, effDrive, fType, sMode, sr, oversample2x, +1.0f);

        // Voice pan modulation
        const float panMod = std::clamp(modOff.get(ModDest::Pan), -1.0f, 1.0f);
        if (std::abs(panMod) > 1.0e-4f) {
            const float gL = std::cos((panMod * 0.5f + 0.5f) * 1.5707963f) * 1.41421356f;
            const float gR = std::sin((panMod * 0.5f + 0.5f) * 1.5707963f) * 1.41421356f;
            fL *= gL;
            fR *= gR;
        }

        const float velGain = (1.0f - p.velSens) + p.velSens * velocity_;
        const float masterMod = std::clamp(1.0f + modOff.get(ModDest::MasterGain) * 0.75f, 0.0f, 2.0f);
        const float voiceGain = ampVal * velGain * masterMod;

        float curL = fL * voiceGain;
        float curR = fR * voiceGain;

        if (stealFadeSamples_ > 0) {
            const float t = static_cast<float>(stealFadeSamples_) / static_cast<float>(stealFadeTotal_);
            curL = curL * (1.0f - t) + lastL_ * t;
            curR = curR * (1.0f - t) + lastR_ * t;
            --stealFadeSamples_;
        }

        lastL_ = curL;
        lastR_ = curR;
        outL = curL;
        outR = curR;
    }

private:
    bool active_ = false;
    bool held_ = false;
    bool sustained_ = false;
    int midiNote_ = -1;
    float velocity_ = 1.0f;
    uint64_t age_ = 0;

    double currentPitchNote_ = 60.0;
    double targetPitchNote_ = 60.0;
    std::array<double, kMaxUnison> phases_{};
    double phaseSub_ = 0.0;
    float sideLpState_ = 0.0f;

    SmoothADSR ampEnv_;
    SmoothADSR fltEnv_;
    SmoothADSR modEnv_;
    PunchEnv punchEnv_;
    VoiceLfo lfo1_;
    VoiceLfo lfo2_;

    OscSlotDSP osc1ModeDsp_;
    OscSlotDSP osc2Dsp_;
    OscSlotDSP osc3Dsp_;
    NoiseGenerator noiseGen_;

    SolenFilterChannel filterL_;
    SolenFilterChannel filterR_;

    int stealFadeSamples_ = 0;
    int stealFadeTotal_ = 1;
    float lastL_ = 0.0f;
    float lastR_ = 0.0f;

    uint32_t voiceRng_ = 0x12345678u;
    float voiceRandVal_ = 0.0f;

    // Stage 6 per-voice math caches (zero audio-thread allocations)
    double lastGlideSr_ = 0.0;
    float lastGlideMs_ = -1.0f;
    double glideCoeff_ = 1.0;

    double lastNotePitch_ = -1.0e9;
    const MicrotuningTable* lastTuningPtr_ = nullptr;
    double cachedBaseFreq_ = 440.0;

    double lastOsc1Pitch_ = 0.0, cachedOsc1Ratio_ = 1.0;
    double lastOsc2Pitch_ = 0.0, cachedOsc2Ratio_ = 1.0;
    double lastOsc3Pitch_ = 0.0, cachedOsc3Ratio_ = 1.0;

    float lastUni2Det_ = -999.0f;
    double cachedUni2Ratio_ = 1.0, cachedUni2InvRatio_ = 1.0;

    int lastUniN_ = -1;
    float lastUniNDet_ = -999.0f, lastUniNWidth_ = -999.0f;
    std::array<double, kMaxUnison> uniNRatio_{};
    std::array<float, kMaxUnison> uniNGainL_{};
    std::array<float, kMaxUnison> uniNGainR_{};

    double lastSideSr_ = 0.0;
    float sideLpAlpha_ = 0.0f;

    double lastFilterSr_ = 0.0;
    float lastFilterFc_ = -1.0f;
    float cachedFilterG_ = 0.1f;
};

class SolenEngine {
public:
    static constexpr int kMaxVoices = 16;

    SolenEngine()
    {
        for (int i = 0; i < kNumTuningModes; ++i)
            presetTunings_[static_cast<size_t>(i)] = MicrotuningTable::makePreset(static_cast<TuningMode>(i));
    }

    void prepare(double sampleRate)
    {
        sampleRate_ = std::max(8000.0, sampleRate);
        const double smoothSec = 0.008;
        smCutoff_.reset(sampleRate_, smoothSec);
        smReso_.reset(sampleRate_, smoothSec);
        smDrive_.reset(sampleRate_, smoothSec);
        smEnvAmt_.reset(sampleRate_, smoothSec);
        smDetune_.reset(sampleRate_, smoothSec);
        smWidth_.reset(sampleRate_, smoothSec);
        smWtPos_.reset(sampleRate_, smoothSec);
        smOsc1Level_.reset(sampleRate_, smoothSec);
        smSubLevel_.reset(sampleRate_, smoothSec);
        smMasterGain_.reset(sampleRate_, smoothSec);
        smPitchBend_.reset(sampleRate_, 0.005);
        smLfo1Rate_.reset(sampleRate_, smoothSec);
        smLfo2Rate_.reset(sampleRate_, smoothSec);
        smLfoToWt_.reset(sampleRate_, smoothSec);
        smLfoToCut_.reset(sampleRate_, smoothSec);
        smEnv2ToWt_.reset(sampleRate_, smoothSec);
        for (auto& sm : smMacros_)
            sm.reset(sampleRate_, smoothSec);

        fxRack_.prepare(sampleRate_);
        smoothersPrimed_ = false;
        reset();
    }

    void reset() noexcept
    {
        for (auto& v : voices_)
            v.reset();
        fxRack_.reset();
        monoStackSize_ = 0;
        sustainPedal_ = false;
        pitchBendNorm_ = 0.0f;
        lastPlayedNote_ = 60.0;
        hasLastNote_ = false;
        ageCounter_ = 0;
        noteTriggerCount_ = 0;
        swapFadeRequested_.store(false, std::memory_order_relaxed);
        swapFadeSamples_ = 0;
        swapFadeTotal_ = 1;
        lastOutL_ = lastOutR_ = 0.0f;
        scope_.clear();
    }

    void requestPatchSwapFade() noexcept
    {
        swapFadeRequested_.store(true, std::memory_order_release);
    }

    void setRandomSeed(uint64_t seed) noexcept { randomSeed_ = seed; }
    uint64_t getRandomSeed() const noexcept { return randomSeed_; }
    const ScopeBuffer& getScopeBuffer() const noexcept { return scope_; }

    void processBlock(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                      const EngineParams& p, const RuntimePatchData* patchData = nullptr) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        if (swapFadeRequested_.exchange(false, std::memory_order_acq_rel)) {
            swapFadeTotal_ = std::max(1, static_cast<int>(sampleRate_ * 0.006));
            swapFadeSamples_ = swapFadeTotal_;
        }

        const float masterLin = std::pow(10.0f, p.masterGainDb / 20.0f);
        const float effLfo1Hz = syncDivToHz(p.lfo1Sync, p.lfo1RateHz, p.hostBpm);
        const float effLfo2Hz = syncDivToHz(p.lfo2Sync, p.lfo2RateHz, p.hostBpm);

        if (!smoothersPrimed_) {
            smCutoff_.setCurrentAndTargetValue(p.fltCutoffHz);
            smReso_.setCurrentAndTargetValue(p.fltReso);
            smDrive_.setCurrentAndTargetValue(p.fltDrive);
            smEnvAmt_.setCurrentAndTargetValue(p.fltEnvAmt);
            smDetune_.setCurrentAndTargetValue(p.osc1DetuneCents);
            smWidth_.setCurrentAndTargetValue(p.osc1Width);
            smWtPos_.setCurrentAndTargetValue(p.osc1WtPos);
            smOsc1Level_.setCurrentAndTargetValue(p.osc1Level);
            smSubLevel_.setCurrentAndTargetValue(p.subLevel);
            smMasterGain_.setCurrentAndTargetValue(masterLin);
            smPitchBend_.setCurrentAndTargetValue(pitchBendNorm_);
            smLfo1Rate_.setCurrentAndTargetValue(effLfo1Hz);
            smLfo2Rate_.setCurrentAndTargetValue(effLfo2Hz);
            smLfoToWt_.setCurrentAndTargetValue(p.lfo1ToWt);
            smLfoToCut_.setCurrentAndTargetValue(p.lfo1ToCut);
            smEnv2ToWt_.setCurrentAndTargetValue(p.env2ToWt);
            for (int m = 0; m < 4; ++m)
                smMacros_[static_cast<size_t>(m)].setCurrentAndTargetValue(p.macros[static_cast<size_t>(m)]);
            smoothersPrimed_ = true;
        } else {
            smCutoff_.setTargetValue(p.fltCutoffHz);
            smReso_.setTargetValue(p.fltReso);
            smDrive_.setTargetValue(p.fltDrive);
            smEnvAmt_.setTargetValue(p.fltEnvAmt);
            smDetune_.setTargetValue(p.osc1DetuneCents);
            smWidth_.setTargetValue(p.osc1Width);
            smWtPos_.setTargetValue(p.osc1WtPos);
            smOsc1Level_.setTargetValue(p.osc1Level);
            smSubLevel_.setTargetValue(p.subLevel);
            smMasterGain_.setTargetValue(masterLin);
            smLfo1Rate_.setTargetValue(effLfo1Hz);
            smLfo2Rate_.setTargetValue(effLfo2Hz);
            smLfoToWt_.setTargetValue(p.lfo1ToWt);
            smLfoToCut_.setTargetValue(p.lfo1ToCut);
            smEnv2ToWt_.setTargetValue(p.env2ToWt);
            for (int m = 0; m < 4; ++m)
                smMacros_[static_cast<size_t>(m)].setTargetValue(p.macros[static_cast<size_t>(m)]);
        }

        const auto& wtBank = WavetableBank::instance();
        const CustomWavetable* customWt = (patchData != nullptr && patchData->customWt.valid)
                                        ? &patchData->customWt : nullptr;
        const CustomSample* customSample = (patchData != nullptr && patchData->customSample.valid)
                                         ? &patchData->customSample : nullptr;
        const bool applyMacros = (patchData != nullptr && patchData->hasMacroRoutes);

        // Select active microtuning table (lock-free)
        const int tIdx = std::clamp(p.tuningMode, 0, kNumTuningModes - 1);
        const MicrotuningTable& activeTuning = (tIdx == static_cast<int>(TuningMode::CustomScala)
                                                && patchData != nullptr && patchData->hasCustomScala)
                                             ? patchData->customScala
                                             : presetTunings_[static_cast<size_t>(tIdx)];

        const uint64_t activeSeed = (patchData != nullptr) ? patchData->randomSeed : randomSeed_;

        float* chL = buffer.getWritePointer(0);
        float* chR = (numCh > 1) ? buffer.getWritePointer(1) : nullptr;

        auto midiIt = midi.cbegin();
        const auto midiEnd = midi.cend();

        // Compute block-level FX parameter modulations from Macros (if routed via ModMatrix)
        FxParams effFx = p.fx;
        if (patchData != nullptr && patchData->numModRoutes > 0) {
            for (int r = 0; r < std::min(patchData->numModRoutes, kMaxModRoutes); ++r) {
                const auto& rt = patchData->modRoutes[static_cast<size_t>(r)];
                if (!rt.enabled || std::abs(rt.depth) < 1.0e-5f) continue;
                float srcV = 0.0f;
                if (rt.source >= ModSource::Macro1 && rt.source <= ModSource::Macro4) {
                    const int mi = static_cast<int>(rt.source) - static_cast<int>(ModSource::Macro1);
                    srcV = (p.macros[static_cast<size_t>(mi)] - 0.5f) * 2.0f;
                } else {
                    continue;
                }
                switch (rt.dest) {
                    case ModDest::FxDistDrive: effFx.distDrive = std::clamp(effFx.distDrive + srcV * rt.depth, 0.0f, 1.0f); break;
                    case ModDest::FxChorusMix: effFx.chorusMix = std::clamp(effFx.chorusMix + srcV * rt.depth, 0.0f, 1.0f); break;
                    case ModDest::FxDelayMix:  effFx.delayMix  = std::clamp(effFx.delayMix  + srcV * rt.depth, 0.0f, 1.0f); break;
                    case ModDest::FxReverbMix: effFx.reverbMix = std::clamp(effFx.reverbMix + srcV * rt.depth, 0.0f, 1.0f); break;
                    default: break;
                }
            }
        }

        const bool anyFxEnabled = effFx.distOn || effFx.chorusOn || effFx.phaserOn
                               || effFx.delayOn || effFx.reverbOn || effFx.eqOn || effFx.compOn;

        for (int i = 0; i < numSamples; ++i) {
            while (midiIt != midiEnd && (*midiIt).samplePosition <= i) {
                handleMidi((*midiIt).getMessage(), p, activeSeed);
                ++midiIt;
            }

            float cutoff    = smCutoff_.getNextValue();
            float reso      = smReso_.getNextValue();
            float drive     = smDrive_.getNextValue();
            float envAmt    = smEnvAmt_.getNextValue();
            float detune    = smDetune_.getNextValue();
            float width     = smWidth_.getNextValue();
            float wtPos     = smWtPos_.getNextValue();
            float oscLvl    = smOsc1Level_.getNextValue();
            float subLvl    = smSubLevel_.getNextValue();
            const float gain = smMasterGain_.getNextValue();
            const float bendSt = smPitchBend_.getNextValue() * static_cast<float>(p.pitchBendRange);
            float lfo1Rate = smLfo1Rate_.getNextValue();
            const float lfo2Rate = smLfo2Rate_.getNextValue();
            float lfoToWt   = smLfoToWt_.getNextValue();
            float lfoToCut  = smLfoToCut_.getNextValue();
            float env2ToWt  = smEnv2ToWt_.getNextValue();
            float punchAmt  = p.punchAmtSt;
            float env1Dec   = p.env1DecayMs;
            float env1Rel   = p.env1ReleaseMs;

            std::array<float, 4> macroVals{};
            for (int m = 0; m < 4; ++m)
                macroVals[static_cast<size_t>(m)] = smMacros_[static_cast<size_t>(m)].getNextValue();

            // Legacy Stage 3 macro routes (preserved for v0.3.0 recall)
            if (applyMacros) {
                for (int m = 0; m < 4; ++m) {
                    const float mv = macroVals[static_cast<size_t>(m)];
                    const float delta = (mv - 0.5f) * 2.0f;
                    if (std::abs(delta) < 1.0e-5f)
                        continue;
                    const auto& def = patchData->macros[static_cast<size_t>(m)];
                    for (const auto& rt : def.routes) {
                        if (rt.target == MacroTarget::None || std::abs(rt.depth) < 1.0e-5f)
                            continue;
                        const float amt = delta * rt.depth;
                        switch (rt.target) {
                            case MacroTarget::CutoffOct:    cutoff *= fastExp2f(amt); break;
                            case MacroTarget::WtPos:        wtPos += amt; break;
                            case MacroTarget::Drive:        drive += amt; break;
                            case MacroTarget::Reso:         reso += amt; break;
                            case MacroTarget::Detune:       detune += amt; break;
                            case MacroTarget::Width:        width += amt; break;
                            case MacroTarget::SubLevel:     subLvl += amt; break;
                            case MacroTarget::PunchAmt:     punchAmt += amt; break;
                            case MacroTarget::EnvAmt:       envAmt += amt; break;
                            case MacroTarget::LfoRate:      lfo1Rate *= fastExp2f(amt); break;
                            case MacroTarget::LfoToWt:      lfoToWt += amt; break;
                            case MacroTarget::LfoToCut:     lfoToCut += amt; break;
                            case MacroTarget::Env2ToWt:     env2ToWt += amt; break;
                            case MacroTarget::Env1DecayMul: env1Dec *= fastExp2f(amt); break;
                            case MacroTarget::Env1RelMul:   env1Rel *= fastExp2f(amt); break;
                            case MacroTarget::None:
                            default: break;
                        }
                    }
                }
                cutoff   = std::clamp(cutoff, 20.0f, 20000.0f);
                wtPos    = std::clamp(wtPos, 0.0f, 1.0f);
                drive    = std::clamp(drive, 0.0f, 1.0f);
                reso     = std::clamp(reso, 0.0f, 0.90f);
                detune   = std::clamp(detune, 0.0f, 40.0f);
                width    = std::clamp(width, 0.0f, 1.0f);
                subLvl   = std::clamp(subLvl, 0.0f, 1.0f);
                punchAmt = std::clamp(punchAmt, 0.0f, 36.0f);
                envAmt   = std::clamp(envAmt, -1.0f, 1.0f);
                lfoToWt  = std::clamp(lfoToWt, -1.0f, 1.0f);
                lfoToCut = std::clamp(lfoToCut, -1.0f, 1.0f);
                env2ToWt = std::clamp(env2ToWt, -1.0f, 1.0f);
            }

            float mixL = 0.0f;
            float mixR = 0.0f;
            for (auto& v : voices_) {
                if (v.isActive()) {
                    float vl = 0.0f, vr = 0.0f;
                    v.renderSample(sampleRate_, p, wtBank, customWt, customSample,
                                   activeTuning, patchData,
                                   bendSt, cutoff, reso, drive,
                                   envAmt, detune, width, wtPos, oscLvl, subLvl,
                                   lfo1Rate, lfo2Rate, lfoToWt, lfoToCut, env2ToWt,
                                   punchAmt, env1Dec, env1Rel, macroVals,
                                   vl, vr);
                    mixL += vl;
                    mixR += vr;
                }
            }

            constexpr float kVoiceHeadroom = 0.42f;
            const float preL = mixL * kVoiceHeadroom * gain;
            const float preR = mixR * kVoiceHeadroom * gain;

            if (chR != nullptr) {
                chL[i] = preL;
                chR[i] = preR;
            } else {
                chL[i] = 0.5f * (preL + preR);
            }
        }

        // --- Stage 4 Reorderable Stereo Effects Rack (zero allocs, skipped when all FX bypassed) ---
        if (anyFxEnabled) {
            static constexpr std::array<int, kNumEffects> kDefaultOrder = { 0, 1, 2, 3, 4, 5, 6 };
            const auto& fxOrder = (patchData != nullptr) ? patchData->fxOrder : kDefaultOrder;
            fxRack_.processBlock(chL, chR, numSamples, effFx, fxOrder, p.hostBpm);
        }

        // Final soft limiter, swap crossfade, NaN guard & live oscilloscope feed
        auto softLimit = [](float x) noexcept {
            const float a = std::abs(x);
            if (a <= 0.85f) return x;
            const float lim = 0.85f + 0.145f * std::tanh((a - 0.85f) / 0.145f);
            return (x >= 0.0f) ? lim : -lim;
        };

        for (int i = 0; i < numSamples; ++i) {
            float outL = softLimit(chL[i]);
            float outR = (chR != nullptr) ? softLimit(chR[i]) : outL;

            if (swapFadeSamples_ > 0) {
                const float t = static_cast<float>(swapFadeSamples_) / static_cast<float>(swapFadeTotal_);
                outL = outL * (1.0f - t) + lastOutL_ * t;
                outR = outR * (1.0f - t) + lastOutR_ * t;
                --swapFadeSamples_;
            }

            if (!std::isfinite(outL)) outL = 0.0f;
            if (!std::isfinite(outR)) outR = 0.0f;

            lastOutL_ = outL;
            lastOutR_ = outR;

            if (chR != nullptr) {
                chL[i] = outL;
                chR[i] = outR;
                scope_.push(0.5f * (outL + outR));
            } else {
                const float mono = 0.5f * (outL + outR);
                chL[i] = mono;
                scope_.push(mono);
            }
        }
    }

    int getActiveVoiceCount() const noexcept
    {
        int n = 0;
        for (const auto& v : voices_)
            if (v.isActive()) ++n;
        return n;
    }

private:
    static constexpr int kMonoStackMax = 32;

    uint32_t nextVoiceSeed(bool locked, uint64_t baseSeed) noexcept
    {
        ++noteTriggerCount_;
        if (locked) {
            uint64_t x = baseSeed ^ (noteTriggerCount_ * 0x9E3779B97F4A7C15ULL);
            x ^= x >> 33; x *= 0xFF51AFD7ED558CCDULL; x ^= x >> 33;
            return static_cast<uint32_t>(x & 0xFFFFFFFFu) | 1u;
        }
        freeRngState_ = freeRngState_ * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<uint32_t>((freeRngState_ >> 32) & 0xFFFFFFFFu) | 1u;
    }

    void handleMidi(const juce::MidiMessage& msg, const EngineParams& p, uint64_t activeSeed) noexcept
    {
        if (msg.isNoteOn()) {
            const int note = msg.getNoteNumber();
            const float vel = std::clamp(msg.getFloatVelocity(), 0.0f, 1.0f);
            if (vel <= 0.0f) {
                handleNoteOff(note, p);
                return;
            }
            handleNoteOn(note, vel, p, activeSeed);
        } else if (msg.isNoteOff()) {
            handleNoteOff(msg.getNoteNumber(), p);
        } else if (msg.isPitchWheel()) {
            const int wheel = msg.getPitchWheelValue();
            pitchBendNorm_ = static_cast<float>(wheel - 8192) / 8192.0f;
            smPitchBend_.setTargetValue(pitchBendNorm_);
        } else if (msg.isController()) {
            const int cc = msg.getControllerNumber();
            const int val = msg.getControllerValue();
            if (cc == 64) {
                const bool down = (val >= 64);
                if (sustainPedal_ && !down) {
                    for (auto& v : voices_) {
                        if (v.isActive() && v.isSustained())
                            v.releaseNote();
                    }
                }
                sustainPedal_ = down;
            } else if (cc == 120) {
                for (auto& v : voices_) v.forceStop();
                monoStackSize_ = 0;
                sustainPedal_ = false;
            } else if (cc == 123 || cc == 121) {
                for (auto& v : voices_) {
                    if (v.isActive()) v.releaseNote();
                }
                monoStackSize_ = 0;
                sustainPedal_ = false;
                if (cc == 121) {
                    pitchBendNorm_ = 0.0f;
                    smPitchBend_.setTargetValue(0.0f);
                }
            }
        } else if (msg.isAllNotesOff()) {
            for (auto& v : voices_) {
                if (v.isActive()) v.releaseNote();
            }
            monoStackSize_ = 0;
            sustainPedal_ = false;
        } else if (msg.isAllSoundOff()) {
            for (auto& v : voices_) v.forceStop();
            monoStackSize_ = 0;
            sustainPedal_ = false;
        }
    }

    void handleNoteOn(int note, float vel, const EngineParams& p, uint64_t activeSeed) noexcept
    {
        const auto mode = static_cast<VoiceMode>(std::clamp(p.voiceMode, 0, 2));
        ++ageCounter_;
        const uint32_t vSeed = nextVoiceSeed(p.randLock, activeSeed);

        if (mode == VoiceMode::Mono || mode == VoiceMode::Legato) {
            for (int i = 1; i < kMaxVoices; ++i) {
                if (voices_[static_cast<size_t>(i)].isActive())
                    voices_[static_cast<size_t>(i)].releaseNote();
            }

            const bool hadHeld = (monoStackSize_ > 0);
            pushMonoNote(note, vel);

            auto& v = voices_[0];
            const bool isLegato = (mode == VoiceMode::Legato) && hadHeld && v.isActive();
            const bool doGlide = (p.glideMs > 0.1f) && (mode == VoiceMode::Mono ? hasLastNote_ : isLegato);
            const double startPitch = v.isActive() ? v.getCurrentPitchNote() : lastPlayedNote_;
            v.startNote(note, vel, ageCounter_, isLegato, doGlide, startPitch, sampleRate_, vSeed, p);
            lastPlayedNote_ = static_cast<double>(note);
            hasLastNote_ = true;
            return;
        }

        int slot = -1;
        for (int i = 0; i < kMaxVoices; ++i) {
            if (!voices_[static_cast<size_t>(i)].isActive()) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            float lowestEnv = 10.0f;
            uint64_t oldest = UINT64_MAX;
            for (int i = 0; i < kMaxVoices; ++i) {
                const auto& vc = voices_[static_cast<size_t>(i)];
                if (!vc.isHeld() && vc.getEnvValue() < lowestEnv) {
                    lowestEnv = vc.getEnvValue();
                    slot = i;
                }
            }
            if (slot < 0) {
                for (int i = 0; i < kMaxVoices; ++i) {
                    if (voices_[static_cast<size_t>(i)].getAge() < oldest) {
                        oldest = voices_[static_cast<size_t>(i)].getAge();
                        slot = i;
                    }
                }
            }
        }

        const bool doGlide = (p.glideMs > 0.1f) && hasLastNote_;
        voices_[static_cast<size_t>(slot)].startNote(note, vel, ageCounter_, false, doGlide, lastPlayedNote_, sampleRate_, vSeed, p);
        lastPlayedNote_ = static_cast<double>(note);
        hasLastNote_ = true;
    }

    void handleNoteOff(int note, const EngineParams& p) noexcept
    {
        const auto mode = static_cast<VoiceMode>(std::clamp(p.voiceMode, 0, 2));

        if (mode == VoiceMode::Mono || mode == VoiceMode::Legato) {
            removeMonoNote(note);
            auto& v = voices_[0];
            if (monoStackSize_ > 0) {
                const auto& top = monoStack_[static_cast<size_t>(monoStackSize_ - 1)];
                const bool isLegato = (mode == VoiceMode::Legato);
                const bool doGlide = (p.glideMs > 0.1f);
                const double startPitch = v.getCurrentPitchNote();
                ++ageCounter_;
                v.startNote(top.note, top.vel, ageCounter_, isLegato, doGlide, startPitch, sampleRate_, 0x501E4111u, p);
                lastPlayedNote_ = static_cast<double>(top.note);
            } else if (v.isActive()) {
                if (sustainPedal_)
                    v.setSustained(true);
                else
                    v.releaseNote();
            }
            return;
        }

        for (auto& v : voices_) {
            if (v.isActive() && v.isHeld() && v.getMidiNote() == note) {
                if (sustainPedal_)
                    v.setSustained(true);
                else
                    v.releaseNote();
            }
        }
    }

    struct MonoEntry { int note = 0; float vel = 1.0f; };

    void pushMonoNote(int note, float vel) noexcept
    {
        removeMonoNote(note);
        if (monoStackSize_ < kMonoStackMax) {
            monoStack_[static_cast<size_t>(monoStackSize_++)] = { note, vel };
        } else {
            for (int i = 1; i < kMonoStackMax; ++i)
                monoStack_[static_cast<size_t>(i - 1)] = monoStack_[static_cast<size_t>(i)];
            monoStack_[kMonoStackMax - 1] = { note, vel };
        }
    }

    void removeMonoNote(int note) noexcept
    {
        int out = 0;
        for (int i = 0; i < monoStackSize_; ++i) {
            if (monoStack_[static_cast<size_t>(i)].note != note)
                monoStack_[static_cast<size_t>(out++)] = monoStack_[static_cast<size_t>(i)];
        }
        monoStackSize_ = out;
    }

    double sampleRate_ = 48000.0;
    std::array<SolenVoice, kMaxVoices> voices_{};
    EffectsRack fxRack_;
    std::array<MicrotuningTable, kNumTuningModes> presetTunings_{};

    std::array<MonoEntry, kMonoStackMax> monoStack_{};
    int monoStackSize_ = 0;
    bool sustainPedal_ = false;
    float pitchBendNorm_ = 0.0f;
    double lastPlayedNote_ = 60.0;
    bool hasLastNote_ = false;
    uint64_t ageCounter_ = 0;
    uint64_t noteTriggerCount_ = 0;
    uint64_t randomSeed_ = 0x501E4000C0FFEE11ULL;
    uint64_t freeRngState_ = 0x9E3779B97F4A7C15ULL;

    bool smoothersPrimed_ = false;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smCutoff_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smReso_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smDrive_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smEnvAmt_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smDetune_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smWidth_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smWtPos_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smOsc1Level_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smSubLevel_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smMasterGain_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smPitchBend_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smLfo1Rate_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smLfo2Rate_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smLfoToWt_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smLfoToCut_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smEnv2ToWt_;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 4> smMacros_{};

    std::atomic<bool> swapFadeRequested_{ false };
    int swapFadeSamples_ = 0;
    int swapFadeTotal_ = 1;
    float lastOutL_ = 0.0f;
    float lastOutR_ = 0.0f;

    ScopeBuffer scope_;
};

} // namespace solen
