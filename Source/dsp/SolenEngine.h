#pragma once
#include "Params.h"
#include "State.h"
#include "WavetableBank.h"
#include "SolenFilters.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace solen {

// Immutable audio-thread-safe snapshot published atomically when a generated patch or custom wavetable is loaded.
struct RuntimePatchData {
    CustomWavetable customWt;
    std::array<MacroDefinition, 4> macros{};
    bool hasMacroRoutes = false;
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

    void noteOn() noexcept
    {
        stage_ = Stage::Attack;
    }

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
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(0.5f, attackMs)));
                const float coeff = 1.0f - std::exp(-3.8f / samples);
                value_ += (1.02f - value_) * coeff;
                if (value_ >= 1.0f) {
                    value_ = 1.0f;
                    stage_ = Stage::Decay;
                }
                return value_;
            }

            case Stage::Decay: {
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, decayMs)));
                const float coeff = 1.0f - std::exp(-5.0f / samples);
                value_ += (sus - value_) * coeff;
                if (std::abs(value_ - sus) < 1.0e-4f) {
                    value_ = sus;
                    stage_ = Stage::Sustain;
                }
                return value_;
            }

            case Stage::Sustain: {
                const float coeff = 1.0f - std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr * 0.005)));
                value_ += (sus - value_) * coeff;
                return value_;
            }

            case Stage::Release: {
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, releaseMs)));
                const float coeff = 1.0f - std::exp(-6.9f / samples);
                value_ -= value_ * coeff;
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
};

// Fast exponential pitch-drop envelope for 808 Punch and transient pluck snap.
class PitchPunchEnv {
public:
    void reset() noexcept { value_ = 0.0f; active_ = false; }
    void trigger() noexcept { value_ = 1.0f; active_ = true; }

    float process(double sr, float decayMs) noexcept
    {
        if (!active_) return 0.0f;
        const float out = value_;
        const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, decayMs)));
        const float coeff = std::exp(-5.5f / samples);
        value_ *= coeff;
        if (value_ < 1.0e-4f) {
            value_ = 0.0f;
            active_ = false;
        }
        return out;
    }

private:
    float value_ = 0.0f;
    bool active_ = false;
};

// Deterministic smooth LFO (Sine, Triangle, Saw, Drift) for WT Pos and Filter Cutoff movement.
class SmoothLfo {
public:
    void reset() noexcept { phase_ = 0.0; }

    float process(double sr, float rateHz, int shape) noexcept
    {
        constexpr double kTwoPi = 6.28318530717958647692;
        const double inc = std::clamp(static_cast<double>(rateHz), 0.01, 40.0) / sr;
        const double p = phase_;
        phase_ += inc;
        if (phase_ >= 1.0) phase_ -= std::floor(phase_);

        switch (shape) {
            case 0: // Sine
                return static_cast<float>(std::sin(kTwoPi * p));
            case 1: { // Triangle
                const double t = p * 4.0;
                if (t < 1.0) return static_cast<float>(t);
                if (t < 3.0) return static_cast<float>(2.0 - t);
                return static_cast<float>(t - 4.0);
            }
            case 2: // Softened Saw (downward ramp)
                return static_cast<float>(1.0 - 2.0 * p);
            case 3: // Drift (smooth quasi-organic multi-harmonic motion)
            default: {
                const double a = std::sin(kTwoPi * p);
                const double b = std::sin(kTwoPi * (p * 1.6180339 + 0.17));
                const double c = std::sin(kTwoPi * (p * 0.471 + 0.53));
                return static_cast<float>(0.50 * a + 0.30 * b + 0.20 * c);
            }
        }
    }

private:
    double phase_ = 0.0;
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
        velocity_ = 0.0f;
        age_ = 0;
        phases_.fill(0.0);
        phaseSub_ = 0.0;
        currentPitchNote_ = 60.0;
        targetPitchNote_ = 60.0;
        stealFadeSamples_ = 0;
        stealLastL_ = stealLastR_ = 0.0f;
        sideLpState_ = 0.0f;
        ampEnv_.reset();
        fltEnv_.reset();
        punchEnv_.reset();
        lfo_.reset();
        filterL_.reset();
        filterR_.reset();
    }

    void startNote(int midiNote, float velocity, uint64_t age, bool legato, bool doGlide, double startPitchNote, double sr) noexcept
    {
        const bool wasActive = active_ && ampEnv_.isActive();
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

        if (doGlide) {
            currentPitchNote_ = startPitchNote;
        } else {
            currentPitchNote_ = targetPitchNote_;
        }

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
            punchEnv_.trigger();
            lfo_.reset();
        }
        active_ = true;
    }

    void releaseNote() noexcept
    {
        held_ = false;
        sustained_ = false;
        ampEnv_.noteOff();
        fltEnv_.noteOff();
    }

    void forceStop() noexcept
    {
        held_ = false;
        sustained_ = false;
        ampEnv_.reset();
        fltEnv_.reset();
        punchEnv_.reset();
        lfo_.reset();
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
                      const CustomWavetable* customWt,
                      float pitchBendSemitones, float cutoffHz, float reso, float drive,
                      float envAmt, float detuneCents, float width, float wtPos,
                      float osc1Level, float subLevel,
                      float lfoRateHz, float lfoToWt, float lfoToCut, float env2ToWt,
                      float punchAmtSt, float env1DecayMs, float env1ReleaseMs,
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
        const float lfoVal = (std::abs(lfoToWt) > 1.0e-5f || std::abs(lfoToCut) > 1.0e-5f)
                           ? lfo_.process(sr, lfoRateHz, p.lfo1Shape)
                           : 0.0f;

        if (std::abs(targetPitchNote_ - currentPitchNote_) > 1.0e-5) {
            if (p.glideMs <= 0.1f) {
                currentPitchNote_ = targetPitchNote_;
            } else {
                const double tau = sr * 0.001 * static_cast<double>(p.glideMs) * 0.25;
                const double coeff = 1.0 - std::exp(-1.0 / std::max(1.0, tau));
                currentPitchNote_ += (targetPitchNote_ - currentPitchNote_) * coeff;
            }
        }

        const double notePitch = currentPitchNote_
                               + static_cast<double>(pitchBendSemitones)
                               + static_cast<double>(punchVal * punchAmtSt);
        const double baseFreq = 440.0 * std::pow(2.0, (notePitch - 69.0) / 12.0);

        // Modulated WT position (clamped to [0, 1])
        const float modWtPos = std::clamp(wtPos + lfoVal * lfoToWt * 0.5f + fltVal * env2ToWt, 0.0f, 1.0f);
        const bool useCustom = (p.osc1WtSource == 1 && customWt != nullptr && customWt->valid);

        auto sampleOsc = [&](double ph, double dt) noexcept -> float {
            if (useCustom)
                return customWt->sample(modWtPos, ph, dt);
            return wtBank.sample(p.osc1Table, p.osc1Wave, modWtPos, ph, dt);
        };

        const int unison = std::clamp(p.osc1Unison, 1, kMaxUnison);
        float oscL = 0.0f;
        float oscR = 0.0f;

        if (unison == 1 || detuneCents <= 0.01f) {
            const double freq = std::min(baseFreq, sr * 0.45);
            const double dt = freq / sr;
            const float s = sampleOsc(phases_[0], dt);
            phases_[0] += dt;
            if (phases_[0] >= 1.0) phases_[0] -= 1.0;
            oscL = s;
            oscR = s;
        } else if (unison == 2) {
            const double detRatio = std::pow(2.0, static_cast<double>(detuneCents) / 1200.0);
            const double dt0 = std::min(baseFreq * detRatio, sr * 0.45) / sr;
            const double dt1 = std::min(baseFreq / detRatio, sr * 0.45) / sr;
            const float s0 = sampleOsc(phases_[0], dt0);
            const float s1 = sampleOsc(phases_[1], dt1);
            phases_[0] += dt0; if (phases_[0] >= 1.0) phases_[0] -= 1.0;
            phases_[1] += dt1; if (phases_[1] >= 1.0) phases_[1] -= 1.0;

            const float mid = 0.5f * (s0 + s1);
            const float side = 0.5f * (s0 - s1) * width;
            oscL = mid + side;
            oscR = mid - side;
        } else {
            const float norm = 1.0f / std::sqrt(static_cast<float>(unison));
            const double halfSpan = 0.5 * static_cast<double>(unison - 1);
            float sumL = 0.0f;
            float sumR = 0.0f;

            for (int u = 0; u < unison; ++u) {
                const double normPos = (static_cast<double>(u) - halfSpan) / halfSpan;
                const double detSpread = normPos * (0.75 + 0.25 * normPos * normPos);
                const double detRatio = std::pow(2.0, (detSpread * static_cast<double>(detuneCents)) / 1200.0);
                const double dt = std::min(baseFreq * detRatio, sr * 0.45) / sr;
                const float s = sampleOsc(phases_[static_cast<size_t>(u)], dt);
                phases_[static_cast<size_t>(u)] += dt;
                if (phases_[static_cast<size_t>(u)] >= 1.0) phases_[static_cast<size_t>(u)] -= 1.0;

                const float pan = static_cast<float>(normPos) * width;
                const float gL = 0.70710678f * (1.0f - pan * 0.55f);
                const float gR = 0.70710678f * (1.0f + pan * 0.55f);
                sumL += s * gL;
                sumR += s * gR;
            }
            oscL = sumL * norm * 1.15f;
            oscR = sumR * norm * 1.15f;

            if (width > 0.01f) {
                const float mid = 0.5f * (oscL + oscR);
                const float side = 0.5f * (oscL - oscR);
                const float hpCoeff = static_cast<float>(1.0 - std::exp(-2.0 * 3.1415926535 * 120.0 / sr));
                sideLpState_ += (side - sideLpState_) * hpCoeff;
                const float sideClean = side - sideLpState_;
                oscL = mid + sideClean;
                oscR = mid - sideClean;
            }
        }

        // Phase-locked mono Sub oscillator (1 octave below fundamental, always mono-safe)
        constexpr double kTwoPi = 6.28318530717958647692;
        const double dtSub = std::min(baseFreq * 0.5, sr * 0.45) / sr;
        const float subSig = static_cast<float>(std::sin(kTwoPi * phaseSub_));
        phaseSub_ += dtSub;
        if (phaseSub_ >= 1.0) phaseSub_ -= 1.0;

        const float velGain = (1.0f - p.velSens) + p.velSens * velocity_;

        // Filter Envelope (Env 2) + LFO1 modulate cutoff
        const float modOctaves = envAmt * fltVal * 4.0f + lfoVal * lfoToCut * 3.2f;
        const float modCutoff = std::clamp(cutoffHz * std::pow(2.0f, modOctaves), 20.0f, static_cast<float>(sr * 0.44));

        const float inL = oscL * osc1Level + subSig * subLevel;
        const float inR = oscR * osc1Level + subSig * subLevel;

        const auto fType = static_cast<FilterType>(std::clamp(p.fltType, 0, 4));
        const auto sMode = static_cast<SplitMode>(std::clamp(p.fltSplitMode, 0, 2));
        const bool os2x = (p.qualityMode == 0);

        float filtL = filterL_.process(inL, modCutoff, reso, drive, fType, sMode, sr, os2x, -1.0f);
        float filtR = filterR_.process(inR, modCutoff, reso, drive, fType, sMode, sr, os2x, +1.0f);

        float curL = filtL * ampVal * velGain;
        float curR = filtR * ampVal * velGain;

        if (stealFadeSamples_ > 0) {
            const float t = static_cast<float>(stealFadeSamples_) / static_cast<float>(stealFadeTotal_);
            curL = curL * (1.0f - t) + stealLastL_ * t;
            curR = curR * (1.0f - t) + stealLastR_ * t;
            --stealFadeSamples_;
        }

        stealLastL_ = curL;
        stealLastR_ = curR;
        outL = curL;
        outR = curR;
    }

private:
    bool active_ = false;
    bool held_ = false;
    bool sustained_ = false;
    int midiNote_ = -1;
    float velocity_ = 0.0f;
    uint64_t age_ = 0;

    std::array<double, kMaxUnison> phases_{};
    double phaseSub_ = 0.0;
    double currentPitchNote_ = 60.0;
    double targetPitchNote_ = 60.0;

    int stealFadeSamples_ = 0;
    int stealFadeTotal_ = 1;
    float stealLastL_ = 0.0f;
    float stealLastR_ = 0.0f;
    float sideLpState_ = 0.0f;

    SmoothADSR ampEnv_;
    SmoothADSR fltEnv_;
    PitchPunchEnv punchEnv_;
    SmoothLfo lfo_;
    SolenFilterChannel filterL_;
    SolenFilterChannel filterR_;
};

class SolenEngine {
public:
    static constexpr int kMaxVoices = 8;

    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(8000.0, sampleRate);
        (void) WavetableBank::instance();
        reset();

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
        smLfoRate_.reset(sampleRate_, smoothSec);
        smLfoToWt_.reset(sampleRate_, smoothSec);
        smLfoToCut_.reset(sampleRate_, smoothSec);
        smEnv2ToWt_.reset(sampleRate_, smoothSec);
        for (auto& sm : smMacros_)
            sm.reset(sampleRate_, smoothSec);
        smoothersPrimed_ = false;
    }

    void reset() noexcept
    {
        for (auto& v : voices_)
            v.reset();
        monoStackSize_ = 0;
        sustainPedal_ = false;
        pitchBendNorm_ = 0.0f;
        lastPlayedNote_ = 60.0;
        hasLastNote_ = false;
        ageCounter_ = 0;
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
            smLfoRate_.setCurrentAndTargetValue(p.lfo1RateHz);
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
            smLfoRate_.setTargetValue(p.lfo1RateHz);
            smLfoToWt_.setTargetValue(p.lfo1ToWt);
            smLfoToCut_.setTargetValue(p.lfo1ToCut);
            smEnv2ToWt_.setTargetValue(p.env2ToWt);
            for (int m = 0; m < 4; ++m)
                smMacros_[static_cast<size_t>(m)].setTargetValue(p.macros[static_cast<size_t>(m)]);
        }

        const auto& wtBank = WavetableBank::instance();
        const CustomWavetable* customWt = (patchData != nullptr && patchData->customWt.valid)
                                        ? &patchData->customWt : nullptr;
        const bool applyMacros = (patchData != nullptr && patchData->hasMacroRoutes);

        float* chL = buffer.getWritePointer(0);
        float* chR = (numCh > 1) ? buffer.getWritePointer(1) : nullptr;
        for (int ch = 2; ch < numCh; ++ch)
            buffer.clear(ch, 0, numSamples);

        auto midiIt = midi.cbegin();
        const auto midiEnd = midi.cend();

        for (int i = 0; i < numSamples; ++i) {
            while (midiIt != midiEnd && (*midiIt).samplePosition <= i) {
                handleMidi((*midiIt).getMessage(), p);
                ++midiIt;
            }

            float cutoff   = smCutoff_.getNextValue();
            float reso     = smReso_.getNextValue();
            float drive    = smDrive_.getNextValue();
            float envAmt   = smEnvAmt_.getNextValue();
            float detune   = smDetune_.getNextValue();
            float width    = smWidth_.getNextValue();
            float wtPos    = smWtPos_.getNextValue();
            float oscLvl   = smOsc1Level_.getNextValue();
            float subLvl   = smSubLevel_.getNextValue();
            float gain     = smMasterGain_.getNextValue();
            float bendSt   = smPitchBend_.getNextValue() * static_cast<float>(p.pitchBendRange);
            float lfoRate  = smLfoRate_.getNextValue();
            float lfoToWt  = smLfoToWt_.getNextValue();
            float lfoToCut = smLfoToCut_.getNextValue();
            float env2ToWt = smEnv2ToWt_.getNextValue();
            float punchAmt = p.punchAmtSt;
            float env1Dec  = p.env1DecayMs;
            float env1Rel  = p.env1ReleaseMs;

            float mVal[4] = {
                smMacros_[0].getNextValue(),
                smMacros_[1].getNextValue(),
                smMacros_[2].getNextValue(),
                smMacros_[3].getNextValue()
            };

            if (applyMacros) {
                float cutOct = 0.0f;
                float lfoRateOct = 0.0f;
                float decOct = 0.0f;
                float relOct = 0.0f;
                for (int m = 0; m < 4; ++m) {
                    const float delta = (mVal[m] - 0.5f) * 2.0f; // [-1, +1], 0 at center
                    if (std::abs(delta) < 1.0e-5f) continue;
                    const auto& def = patchData->macros[static_cast<size_t>(m)];
                    for (const auto& rt : def.routes) {
                        if (rt.target == MacroTarget::None || std::abs(rt.depth) < 1.0e-5f)
                            continue;
                        const float v = delta * rt.depth;
                        switch (rt.target) {
                            case MacroTarget::CutoffOct:    cutOct += v; break;
                            case MacroTarget::WtPos:        wtPos += v; break;
                            case MacroTarget::Drive:        drive += v; break;
                            case MacroTarget::Reso:         reso += v; break;
                            case MacroTarget::Detune:       detune += v; break;
                            case MacroTarget::Width:        width += v; break;
                            case MacroTarget::SubLevel:     subLvl += v; break;
                            case MacroTarget::PunchAmt:     punchAmt += v; break;
                            case MacroTarget::EnvAmt:       envAmt += v; break;
                            case MacroTarget::LfoRate:      lfoRateOct += v; break;
                            case MacroTarget::LfoToWt:      lfoToWt += v; break;
                            case MacroTarget::LfoToCut:     lfoToCut += v; break;
                            case MacroTarget::Env2ToWt:     env2ToWt += v; break;
                            case MacroTarget::Env1DecayMul: decOct += v; break;
                            case MacroTarget::Env1RelMul:   relOct += v; break;
                            default: break;
                        }
                    }
                }
                if (std::abs(cutOct) > 1.0e-5f)
                    cutoff = std::clamp(cutoff * std::pow(2.0f, cutOct), 20.0f, 20000.0f);
                if (std::abs(lfoRateOct) > 1.0e-5f)
                    lfoRate = std::clamp(lfoRate * std::pow(2.0f, lfoRateOct), 0.05f, 16.0f);
                if (std::abs(decOct) > 1.0e-5f)
                    env1Dec = std::clamp(env1Dec * std::pow(2.0f, decOct), 5.0f, 4000.0f);
                if (std::abs(relOct) > 1.0e-5f)
                    env1Rel = std::clamp(env1Rel * std::pow(2.0f, relOct), 5.0f, 4000.0f);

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
                    v.renderSample(sampleRate_, p, wtBank, customWt, bendSt, cutoff, reso, drive,
                                   envAmt, detune, width, wtPos, oscLvl, subLvl,
                                   lfoRate, lfoToWt, lfoToCut, env2ToWt, punchAmt, env1Dec, env1Rel,
                                   vl, vr);
                    mixL += vl;
                    mixR += vr;
                }
            }

            constexpr float kVoiceHeadroom = 0.42f;
            auto softLimit = [](float x) noexcept {
                const float a = std::abs(x);
                if (a <= 0.85f) return x;
                const float lim = 0.85f + 0.145f * std::tanh((a - 0.85f) / 0.145f);
                return (x >= 0.0f) ? lim : -lim;
            };
            float outL = softLimit(mixL * kVoiceHeadroom * gain);
            float outR = softLimit(mixR * kVoiceHeadroom * gain);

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

    void handleMidi(const juce::MidiMessage& msg, const EngineParams& p) noexcept
    {
        if (msg.isNoteOn()) {
            const int note = msg.getNoteNumber();
            const float vel = std::clamp(msg.getFloatVelocity(), 0.0f, 1.0f);
            if (vel <= 0.0f) {
                handleNoteOff(note, p);
                return;
            }
            handleNoteOn(note, vel, p);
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

    void handleNoteOn(int note, float vel, const EngineParams& p) noexcept
    {
        const auto mode = static_cast<VoiceMode>(std::clamp(p.voiceMode, 0, 2));
        ++ageCounter_;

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
            v.startNote(note, vel, ageCounter_, isLegato, doGlide, startPitch, sampleRate_);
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
                const auto& v = voices_[static_cast<size_t>(i)];
                if (!v.isHeld() && v.getEnvValue() < lowestEnv) {
                    lowestEnv = v.getEnvValue();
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
        if (slot < 0) slot = 0;

        const bool doGlide = (p.glideMs > 0.1f) && hasLastNote_;
        voices_[static_cast<size_t>(slot)].startNote(note, vel, ageCounter_, false, doGlide, lastPlayedNote_, sampleRate_);
        lastPlayedNote_ = static_cast<double>(note);
        hasLastNote_ = true;
    }

    void handleNoteOff(int note, const EngineParams& p) noexcept
    {
        const auto mode = static_cast<VoiceMode>(std::clamp(p.voiceMode, 0, 2));

        if (mode == VoiceMode::Mono || mode == VoiceMode::Legato) {
            const int prevTop = (monoStackSize_ > 0) ? monoNotes_[static_cast<size_t>(monoStackSize_ - 1)] : -1;
            removeMonoNote(note);

            if (monoStackSize_ > 0) {
                const int newTop = monoNotes_[static_cast<size_t>(monoStackSize_ - 1)];
                const float newVel = monoVels_[static_cast<size_t>(monoStackSize_ - 1)];
                if (newTop != prevTop) {
                    auto& v = voices_[0];
                    const bool isLegato = (mode == VoiceMode::Legato) && v.isActive();
                    const bool doGlide = (p.glideMs > 0.1f);
                    const double startPitch = v.isActive() ? v.getCurrentPitchNote() : lastPlayedNote_;
                    ++ageCounter_;
                    v.startNote(newTop, newVel, ageCounter_, isLegato, doGlide, startPitch, sampleRate_);
                    lastPlayedNote_ = static_cast<double>(newTop);
                }
            } else {
                auto& v = voices_[0];
                if (v.isActive()) {
                    if (sustainPedal_)
                        v.setSustained(true);
                    else
                        v.releaseNote();
                }
            }
            return;
        }

        for (auto& v : voices_) {
            if (v.isActive() && v.getMidiNote() == note && v.isHeld()) {
                if (sustainPedal_)
                    v.setSustained(true);
                else
                    v.releaseNote();
            }
        }
    }

    void pushMonoNote(int note, float vel) noexcept
    {
        removeMonoNote(note);
        if (monoStackSize_ >= kMonoStackMax) {
            for (int i = 1; i < kMonoStackMax; ++i) {
                monoNotes_[static_cast<size_t>(i - 1)] = monoNotes_[static_cast<size_t>(i)];
                monoVels_[static_cast<size_t>(i - 1)] = monoVels_[static_cast<size_t>(i)];
            }
            monoStackSize_ = kMonoStackMax - 1;
        }
        monoNotes_[static_cast<size_t>(monoStackSize_)] = note;
        monoVels_[static_cast<size_t>(monoStackSize_)] = vel;
        ++monoStackSize_;
    }

    void removeMonoNote(int note) noexcept
    {
        for (int i = 0; i < monoStackSize_; ++i) {
            if (monoNotes_[static_cast<size_t>(i)] == note) {
                for (int j = i; j + 1 < monoStackSize_; ++j) {
                    monoNotes_[static_cast<size_t>(j)] = monoNotes_[static_cast<size_t>(j + 1)];
                    monoVels_[static_cast<size_t>(j)] = monoVels_[static_cast<size_t>(j + 1)];
                }
                --monoStackSize_;
                break;
            }
        }
    }

    double sampleRate_ = 48000.0;
    std::array<SolenVoice, kMaxVoices> voices_{};
    std::array<int, kMonoStackMax> monoNotes_{};
    std::array<float, kMonoStackMax> monoVels_{};
    int monoStackSize_ = 0;
    bool sustainPedal_ = false;
    float pitchBendNorm_ = 0.0f;
    double lastPlayedNote_ = 60.0;
    bool hasLastNote_ = false;
    uint64_t ageCounter_ = 0;
    uint64_t randomSeed_ = 0x501E4A11C0DE0001ULL;

    std::atomic<bool> swapFadeRequested_{ false };
    int swapFadeSamples_ = 0;
    int swapFadeTotal_ = 1;
    float lastOutL_ = 0.0f;
    float lastOutR_ = 0.0f;

    bool smoothersPrimed_ = false;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smCutoff_;
    juce::SmoothedValue<float> smReso_;
    juce::SmoothedValue<float> smDrive_;
    juce::SmoothedValue<float> smEnvAmt_;
    juce::SmoothedValue<float> smDetune_;
    juce::SmoothedValue<float> smWidth_;
    juce::SmoothedValue<float> smWtPos_;
    juce::SmoothedValue<float> smOsc1Level_;
    juce::SmoothedValue<float> smSubLevel_;
    juce::SmoothedValue<float> smMasterGain_;
    juce::SmoothedValue<float> smPitchBend_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smLfoRate_;
    juce::SmoothedValue<float> smLfoToWt_;
    juce::SmoothedValue<float> smLfoToCut_;
    juce::SmoothedValue<float> smEnv2ToWt_;
    std::array<juce::SmoothedValue<float>, 4> smMacros_;

    ScopeBuffer scope_;
};

} // namespace solen
