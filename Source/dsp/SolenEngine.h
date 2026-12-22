#pragma once
#include "Params.h"
#include "WavetableBank.h"
#include "SolenFilters.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace solen {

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
        // Start attack from current level (never snaps to 0) so rapid retrigger is 100% click-free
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
                // Smooth slightly-convex exponential attack toward 1.02 for crisp, click-free transient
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
                // Track live sustain knob smoothly without zipper noise
                const float coeff = 1.0f - std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr * 0.005)));
                value_ += (sus - value_) * coeff;
                return value_;
            }

            case Stage::Release: {
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, releaseMs)));
                const float coeff = 1.0f - std::exp(-6.9f / samples); // ~-60 dB over releaseMs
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
        filterL_.reset();
        filterR_.reset();
    }

    void startNote(int midiNote, float velocity, uint64_t age, bool legato, bool doGlide, double startPitchNote, double sr) noexcept
    {
        const bool wasActive = active_ && ampEnv_.isActive();
        if (wasActive && !legato) {
            // Smooth 3 ms crossfade from previous voice tail to eliminate any voice-steal click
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
            // Deterministic phase start: voice 0 starts at 0 for punchy, phase-locked 808s;
            // extra unison voices use fixed deterministic phase offsets so chords never flam or phase-cancel.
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
                      float pitchBendSemitones, float cutoffHz, float reso, float drive,
                      float envAmt, float detuneCents, float width, float wtPos,
                      float osc1Level, float subLevel, float& outL, float& outR) noexcept
    {
        if (!active_) {
            outL = outR = 0.0f;
            return;
        }

        const float ampVal = ampEnv_.process(sr, p.env1AttackMs, p.env1DecayMs, p.env1Sustain, p.env1ReleaseMs);
        if (!ampEnv_.isActive()) {
            active_ = false;
            outL = outR = 0.0f;
            return;
        }

        const float fltVal = fltEnv_.process(sr, p.env2AttackMs, p.env2DecayMs, p.env2Sustain, p.env2ReleaseMs);
        const float punchVal = punchEnv_.process(sr, p.punchDecayMs);

        // Smooth exponential pitch glide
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
                               + static_cast<double>(punchVal * p.punchAmtSt);
        const double baseFreq = 440.0 * std::pow(2.0, (notePitch - 69.0) / 12.0);

        const int unison = std::clamp(p.osc1Unison, 1, kMaxUnison);
        float oscL = 0.0f;
        float oscR = 0.0f;

        if (unison == 1 || detuneCents <= 0.01f) {
            const double freq = std::min(baseFreq, sr * 0.45);
            const double dt = freq / sr;
            const float s = wtBank.sample(p.osc1Table, p.osc1Wave, wtPos, phases_[0], dt);
            phases_[0] += dt;
            if (phases_[0] >= 1.0) phases_[0] -= 1.0;
            oscL = s;
            oscR = s;
        } else if (unison == 2) {
            // Exact 2-voice symmetric L/R pair (also matches Stage 1 detune behavior cleanly)
            const double detRatio = std::pow(2.0, static_cast<double>(detuneCents) / 1200.0);
            const double dt0 = std::min(baseFreq * detRatio, sr * 0.45) / sr;
            const double dt1 = std::min(baseFreq / detRatio, sr * 0.45) / sr;
            const float s0 = wtBank.sample(p.osc1Table, p.osc1Wave, wtPos, phases_[0], dt0);
            const float s1 = wtBank.sample(p.osc1Table, p.osc1Wave, wtPos, phases_[1], dt1);
            phases_[0] += dt0; if (phases_[0] >= 1.0) phases_[0] -= 1.0;
            phases_[1] += dt1; if (phases_[1] >= 1.0) phases_[1] -= 1.0;

            const float mid = 0.5f * (s0 + s1);
            const float side = 0.5f * (s0 - s1) * width;
            oscL = mid + side;
            oscR = mid - side;
        } else {
            // 3..7 voice real unison with symmetric detune spread and equal-power pan normalization
            const float norm = 1.0f / std::sqrt(static_cast<float>(unison));
            const double halfSpan = 0.5 * static_cast<double>(unison - 1);
            float sumL = 0.0f;
            float sumR = 0.0f;

            for (int u = 0; u < unison; ++u) {
                const double normPos = (static_cast<double>(u) - halfSpan) / halfSpan; // [-1, +1]
                // Slight cubic curve keeps center solid while outer voices spread richly
                const double detSpread = normPos * (0.75 + 0.25 * normPos * normPos);
                const double detRatio = std::pow(2.0, (detSpread * static_cast<double>(detuneCents)) / 1200.0);
                const double dt = std::min(baseFreq * detRatio, sr * 0.45) / sr;
                const float s = wtBank.sample(p.osc1Table, p.osc1Wave, wtPos, phases_[static_cast<size_t>(u)], dt);
                phases_[static_cast<size_t>(u)] += dt;
                if (phases_[static_cast<size_t>(u)] >= 1.0) phases_[static_cast<size_t>(u)] -= 1.0;

                const float pan = static_cast<float>(normPos) * width; // [-1, +1]
                const float gL = 0.70710678f * (1.0f - pan * 0.55f);
                const float gR = 0.70710678f * (1.0f + pan * 0.55f);
                sumL += s * gL;
                sumR += s * gR;
            }
            oscL = sumL * norm * 1.15f;
            oscR = sumR * norm * 1.15f;

            // Mono-safe lows: high-pass the Side channel at 120 Hz so sub-bass frequencies stay phase-locked mono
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

        // Separate Filter Envelope (Env 2) modulates cutoff +/- 4 octaves
        const float modOctaves = envAmt * fltVal * 4.0f;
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
    SolenFilterChannel filterL_;
    SolenFilterChannel filterR_;
};

class SolenEngine {
public:
    static constexpr int kMaxVoices = 8;

    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(8000.0, sampleRate);
        // Ensure shared wavetable bank is initialized on prepareToPlay (off audio thread)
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
        scope_.clear();
    }

    void setRandomSeed(uint64_t seed) noexcept { randomSeed_ = seed; }
    uint64_t getRandomSeed() const noexcept { return randomSeed_; }
    const ScopeBuffer& getScopeBuffer() const noexcept { return scope_; }

    // Processes an arbitrary-sized block (1 sample up to any size > prepareToPlay's maxBlockSize).
    // Output is strictly independent of block size for identical MIDI timestamps.
    void processBlock(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const EngineParams& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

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
        }

        const auto& wtBank = WavetableBank::instance();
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

            const float cutoff = smCutoff_.getNextValue();
            const float reso   = smReso_.getNextValue();
            const float drive  = smDrive_.getNextValue();
            const float envAmt = smEnvAmt_.getNextValue();
            const float detune = smDetune_.getNextValue();
            const float width  = smWidth_.getNextValue();
            const float wtPos  = smWtPos_.getNextValue();
            const float oscLvl = smOsc1Level_.getNextValue();
            const float subLvl = smSubLevel_.getNextValue();
            const float gain   = smMasterGain_.getNextValue();
            const float bendSt = smPitchBend_.getNextValue() * static_cast<float>(p.pitchBendRange);

            float sumL = 0.0f;
            float sumR = 0.0f;
            for (auto& v : voices_) {
                if (v.isActive()) {
                    float vL = 0.0f, vR = 0.0f;
                    v.renderSample(sampleRate_, p, wtBank, bendSt, cutoff, reso, drive, envAmt,
                                   detune, width, wtPos, oscLvl, subLvl, vL, vR);
                    sumL += vL;
                    sumR += vR;
                }
            }

            // Headroom scaling + transparent soft-knee safety limiter (100% linear below 0.85 so zero aliasing on clean audio)
            constexpr float kVoiceHeadroom = 0.42f;
            auto softLimit = [](float x) noexcept {
                const float a = std::abs(x);
                if (a <= 0.85f) return x;
                const float lim = 0.85f + 0.145f * std::tanh((a - 0.85f) / 0.145f);
                return (x >= 0.0f) ? lim : -lim;
            };
            float outL = softLimit(sumL * kVoiceHeadroom * gain);
            float outR = softLimit(sumR * kVoiceHeadroom * gain);

            if (!std::isfinite(outL)) outL = 0.0f;
            if (!std::isfinite(outR)) outR = 0.0f;

            chL[i] = outL;
            if (chR != nullptr) chR[i] = outR;
            scope_.push(0.5f * (outL + outR));
        }

        while (midiIt != midiEnd) {
            handleMidi((*midiIt).getMessage(), p);
            ++midiIt;
        }
    }

private:
    static constexpr int kMonoStackMax = 32;

    void handleMidi(const juce::MidiMessage& msg, const EngineParams& p) noexcept
    {
        if (msg.isNoteOn()) {
            const int note = msg.getNoteNumber();
            const float vel = std::clamp(msg.getFloatVelocity(), 0.01f, 1.0f);
            const auto mode = static_cast<VoiceMode>(p.voiceMode);

            if (mode == VoiceMode::Poly) {
                SolenVoice* target = nullptr;
                for (auto& v : voices_) {
                    if (!v.isActive()) { target = &v; break; }
                }
                if (target == nullptr) {
                    target = &voices_[0];
                    for (auto& v : voices_) {
                        if (!v.isHeld() && target->isHeld()) {
                            target = &v;
                        } else if ((v.isHeld() == target->isHeld()) && v.getAge() < target->getAge()) {
                            target = &v;
                        }
                    }
                }
                const bool doGlide = hasLastNote_ && (p.glideMs > 0.1f);
                target->startNote(note, vel, ++ageCounter_, false, doGlide, lastPlayedNote_, sampleRate_);
                lastPlayedNote_ = static_cast<double>(note);
                hasLastNote_ = true;
            } else {
                const bool hadHeld = (monoStackSize_ > 0);
                pushMonoNote(note, vel);
                auto& v = voices_[0];
                for (int i = 1; i < kMaxVoices; ++i) {
                    if (voices_[static_cast<size_t>(i)].isActive())
                        voices_[static_cast<size_t>(i)].releaseNote();
                }
                const bool isLegato = (mode == VoiceMode::Legato) && hadHeld && v.isActive();
                const bool doGlide = (p.glideMs > 0.1f) && ((mode == VoiceMode::Legato) ? hadHeld : (hasLastNote_ || v.isActive()));
                const double startPitch = v.isActive() ? v.getCurrentPitchNote() : lastPlayedNote_;
                v.startNote(note, vel, ++ageCounter_, isLegato, doGlide, startPitch, sampleRate_);
                lastPlayedNote_ = static_cast<double>(note);
                hasLastNote_ = true;
            }
        } else if (msg.isNoteOff()) {
            const int note = msg.getNoteNumber();
            const auto mode = static_cast<VoiceMode>(p.voiceMode);

            if (mode == VoiceMode::Poly) {
                for (auto& v : voices_) {
                    if (v.isActive() && v.isHeld() && v.getMidiNote() == note) {
                        if (sustainPedal_) v.setSustained(true);
                        else v.releaseNote();
                    }
                }
            } else {
                removeMonoNote(note);
                auto& v = voices_[0];
                if (monoStackSize_ > 0) {
                    const int prevNote = monoNotes_[static_cast<size_t>(monoStackSize_ - 1)];
                    const float prevVel = monoVels_[static_cast<size_t>(monoStackSize_ - 1)];
                    const bool isLegato = (mode == VoiceMode::Legato);
                    const bool doGlide = (p.glideMs > 0.1f);
                    v.startNote(prevNote, prevVel, ++ageCounter_, isLegato, doGlide, v.getCurrentPitchNote(), sampleRate_);
                    lastPlayedNote_ = static_cast<double>(prevNote);
                } else if (v.isActive()) {
                    if (sustainPedal_) v.setSustained(true);
                    else v.releaseNote();
                }
            }
        } else if (msg.isPitchWheel()) {
            pitchBendNorm_ = static_cast<float>(msg.getPitchWheelValue() - 8192) / 8192.0f;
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
            } else if (cc == 123 || cc == 121) {
                sustainPedal_ = false;
                monoStackSize_ = 0;
                for (auto& v : voices_) {
                    if (v.isActive()) v.releaseNote();
                }
                if (cc == 121) {
                    pitchBendNorm_ = 0.0f;
                    smPitchBend_.setTargetValue(0.0f);
                }
            } else if (cc == 120) {
                sustainPedal_ = false;
                monoStackSize_ = 0;
                for (auto& v : voices_) v.forceStop();
            }
        } else if (msg.isAllNotesOff()) {
            sustainPedal_ = false;
            monoStackSize_ = 0;
            for (auto& v : voices_) {
                if (v.isActive()) v.releaseNote();
            }
        } else if (msg.isAllSoundOff()) {
            sustainPedal_ = false;
            monoStackSize_ = 0;
            for (auto& v : voices_) v.forceStop();
        }
    }

    void pushMonoNote(int note, float vel) noexcept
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

    ScopeBuffer scope_;
};

} // namespace solen
