#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Params.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace solen {

// Lock-free, allocation-free mono scope ring buffer for real-time UI display.
class ScopeBuffer {
public:
    static constexpr size_t kSize = 1024;
    static constexpr size_t kMask = kSize - 1;

    void clear() noexcept
    {
        for (auto& s : data_) s.store(0.0f, std::memory_order_relaxed);
        writePos_.store(0, std::memory_order_relaxed);
    }

    void push(float sample) noexcept
    {
        const uint32_t idx = writePos_.load(std::memory_order_relaxed);
        data_[idx & kMask].store(sample, std::memory_order_relaxed);
        writePos_.store(idx + 1u, std::memory_order_release);
    }

    void copyLatest(float* dest, size_t count) const noexcept
    {
        const uint32_t head = writePos_.load(std::memory_order_acquire);
        const uint32_t start = head - static_cast<uint32_t>(count);
        for (size_t i = 0; i < count; ++i)
            dest[i] = data_[(start + static_cast<uint32_t>(i)) & kMask].load(std::memory_order_relaxed);
    }

private:
    std::array<std::atomic<float>, kSize> data_{};
    std::atomic<uint32_t> writePos_{ 0 };
};

struct EngineParams {
    WaveShape osc1Wave = WaveShape::Saw;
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

    VoiceMode voiceMode = VoiceMode::Poly;
    float glideMs = 45.0f;
    int pitchBendRange = 12;
    float velSens = 0.70f;
    float masterGainDb = -3.0f;
};

// Deterministic xorshift64* PRNG for future randomness & locked bounces.
struct DeterministicRng {
    uint64_t state = 0x501E4A11C0DE0001ULL;

    void seed(uint64_t s) noexcept { state = (s == 0) ? 0x501E4A11C0DE0001ULL : s; }

    uint64_t nextU64() noexcept
    {
        uint64_t x = state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        state = x;
        return x * 2685821657736338717ULL;
    }

    float nextBipolar() noexcept
    {
        const uint32_t u = static_cast<uint32_t>(nextU64() >> 40);
        return (static_cast<float>(u) / 8388608.0f) - 1.0f;
    }
};

// Smooth, click-free ADSR with exponential decay/release.
class SmoothEnv {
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
        constexpr float kMinVal = 1.0e-5f;
        const float sus = juce::jlimit(0.0f, 1.0f, sustain);

        switch (stage_) {
            case Stage::Idle:
                value_ = 0.0f;
                return 0.0f;

            case Stage::Attack: {
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(0.5f, attackMs)));
                const float coeff = 1.0f - std::exp(-4.6f / samples);
                value_ += (1.02f - value_) * coeff;
                if (value_ >= 1.0f) {
                    value_ = 1.0f;
                    stage_ = Stage::Decay;
                }
                return value_;
            }

            case Stage::Decay: {
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, decayMs)));
                const float coeff = 1.0f - std::exp(-4.6f / samples);
                value_ += (sus - value_) * coeff;
                if (std::abs(value_ - sus) < 1.0e-4f) {
                    value_ = sus;
                    stage_ = Stage::Sustain;
                }
                return value_;
            }

            case Stage::Sustain: {
                const float coeff = 1.0f - std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr * 0.008)));
                value_ += (sus - value_) * coeff;
                return value_;
            }

            case Stage::Release: {
                const float samples = std::max(1.0f, static_cast<float>(sr * 0.001 * std::max(5.0f, releaseMs)));
                const float coeff = 1.0f - std::exp(-6.9f / samples);
                value_ += (0.0f - value_) * coeff;
                if (value_ <= kMinVal) {
                    value_ = 0.0f;
                    stage_ = Stage::Idle;
                }
                return value_;
            }
        }
        return value_;
    }

private:
    Stage stage_ = Stage::Idle;
    float value_ = 0.0f;
};

// Zero-Delay Feedback 4-pole (24 dB/oct) cascaded SVF low-pass filter, unconditional stability across 44.1-192 kHz.
class ZdfLowPass24 {
public:
    void reset() noexcept
    {
        ic1a_ = ic2a_ = ic1b_ = ic2b_ = 0.0f;
    }

    float process(float x, float cutoffHz, float reso, double sr) noexcept
    {
        const float nyquist = static_cast<float>(sr * 0.45);
        const float fc = juce::jlimit(20.0f, std::min(20000.0f, nyquist), cutoffHz);
        const float g = std::tan(3.14159265358979323846f * fc / static_cast<float>(sr));
        // Map reso [0..0.90] to stable damping k [2.0..0.18]
        const float r = juce::jlimit(0.0f, 0.90f, reso);
        const float k = 2.0f - 1.82f * r;
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        // Stage 1 (12 dB/oct)
        const float v3a = x - ic2a_;
        const float v1a = a1 * ic1a_ + a2 * v3a;
        const float v2a = ic2a_ + a2 * ic1a_ + a3 * v3a;
        ic1a_ = 2.0f * v1a - ic1a_;
        ic2a_ = 2.0f * v2a - ic2a_;
        const float stage1 = std::tanh(v2a);

        // Stage 2 (12 dB/oct -> 24 dB/oct total) with gentle damping so resonance stays musical
        const float k2 = 2.0f - 1.15f * r;
        const float b1 = 1.0f / (1.0f + g * (g + k2));
        const float b2 = g * b1;
        const float b3 = g * b2;

        const float v3b = stage1 - ic2b_;
        const float v1b = b1 * ic1b_ + b2 * v3b;
        const float v2b = ic2b_ + b2 * ic1b_ + b3 * v3b;
        ic1b_ = 2.0f * v1b - ic1b_;
        ic2b_ = 2.0f * v2b - ic2b_;

        return v2b;
    }

private:
    float ic1a_ = 0.0f, ic2a_ = 0.0f;
    float ic1b_ = 0.0f, ic2b_ = 0.0f;
};

// PolyBLEP residual for anti-aliased discontinuities.
inline float polyBlep(double t, double dt) noexcept
{
    if (dt <= 0.0) return 0.0f;
    if (t < dt) {
        const double x = t / dt;
        return static_cast<float>(x + x - x * x - 1.0);
    }
    if (t > 1.0 - dt) {
        const double x = (t - 1.0) / dt;
        return static_cast<float>(x * x + x + x + 1.0);
    }
    return 0.0f;
}

class SolenVoice {
public:
    void reset() noexcept
    {
        active_ = false;
        held_ = false;
        sustained_ = false;
        midiNote_ = -1;
        velocity_ = 0.0f;
        age_ = 0;
        phaseL_ = phaseR_ = phaseSub_ = 0.0;
        triStateL_ = triStateR_ = 0.0f;
        currentPitchNote_ = 60.0;
        targetPitchNote_ = 60.0;
        stealFadeSamples_ = 0;
        stealLastL_ = stealLastR_ = 0.0f;
        env_.reset();
        filterL_.reset();
        filterR_.reset();
    }

    void startNote(int midiNote, float velocity, uint64_t age, bool legato, bool doGlide, double startPitchNote, double sr) noexcept
    {
        const bool wasActive = active_ && env_.isActive();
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
            // Phase reset on fresh non-legato hit for rock-solid, consistent 808 transients
            phaseL_ = 0.0;
            phaseR_ = 0.0;
            phaseSub_ = 0.0;
            triStateL_ = 0.0f;
            triStateR_ = 0.0f;
            filterL_.reset();
            filterR_.reset();
            env_.noteOn();
        }
        active_ = true;
    }

    void releaseNote() noexcept
    {
        held_ = false;
        sustained_ = false;
        env_.noteOff();
    }

    void forceStop() noexcept
    {
        held_ = false;
        sustained_ = false;
        env_.reset();
        active_ = false;
    }

    bool isActive() const noexcept { return active_; }
    bool isHeld() const noexcept { return held_; }
    bool isSustained() const noexcept { return sustained_; }
    void setSustained(bool s) noexcept { sustained_ = s; }
    int getMidiNote() const noexcept { return midiNote_; }
    uint64_t getAge() const noexcept { return age_; }
    double getCurrentPitchNote() const noexcept { return currentPitchNote_; }
    float getEnvValue() const noexcept { return env_.getValue(); }

    void renderSample(double sr, const EngineParams& p, float pitchBendSemitones,
                      float cutoffHz, float reso, float envAmt, float detuneCents,
                      float osc1Level, float subLevel, float& outL, float& outR) noexcept
    {
        if (!active_) {
            outL = outR = 0.0f;
            return;
        }

        const float envVal = env_.process(sr, p.env1AttackMs, p.env1DecayMs, p.env1Sustain, p.env1ReleaseMs);
        if (!env_.isActive()) {
            active_ = false;
            outL = outR = 0.0f;
            return;
        }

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

        const double noteWithBend = currentPitchNote_ + static_cast<double>(pitchBendSemitones);
        const double baseFreq = 440.0 * std::pow(2.0, (noteWithBend - 69.0) / 12.0);
        const double detuneRatio = std::pow(2.0, static_cast<double>(detuneCents) / 1200.0);

        const double freqL = std::min(baseFreq * detuneRatio, sr * 0.45);
        const double freqR = std::min(baseFreq / detuneRatio, sr * 0.45);
        const double freqSub = std::min(baseFreq * 0.5, sr * 0.45);

        const double dtL = freqL / sr;
        const double dtR = freqR / sr;
        const double dtSub = freqSub / sr;

        const float oscL = generateOsc(p.osc1Wave, phaseL_, dtL, triStateL_);
        const float oscR = (detuneCents > 0.01f)
            ? generateOsc(p.osc1Wave, phaseR_, dtR, triStateR_)
            : oscL;

        constexpr double kTwoPi = 6.28318530717958647692;
        const float subSig = static_cast<float>(std::sin(kTwoPi * phaseSub_));

        phaseL_ += dtL; if (phaseL_ >= 1.0) phaseL_ -= 1.0;
        phaseR_ += dtR; if (phaseR_ >= 1.0) phaseR_ -= 1.0;
        phaseSub_ += dtSub; if (phaseSub_ >= 1.0) phaseSub_ -= 1.0;

        const float velGain = (1.0f - p.velSens) + p.velSens * velocity_;

        // Filter cutoff modulated by envelope (+/- 4 octaves) and subtle velocity tracking
        const float envOctaves = envAmt * envVal * 4.0f + (velocity_ - 0.5f) * p.velSens * 0.6f;
        const float modCutoff = cutoffHz * std::pow(2.0f, envOctaves);

        const float rawL = oscL * osc1Level + subSig * subLevel;
        const float rawR = oscR * osc1Level + subSig * subLevel;

        float fL = filterL_.process(rawL, modCutoff, reso, sr) * envVal * velGain * 0.35f;
        float fR = (detuneCents > 0.01f)
            ? filterR_.process(rawR, modCutoff, reso, sr) * envVal * velGain * 0.35f
            : fL;

        if (stealFadeSamples_ > 0) {
            const float fade = static_cast<float>(stealFadeSamples_) / static_cast<float>(stealFadeTotal_);
            fL = fL * (1.0f - fade) + stealLastL_ * fade;
            fR = fR * (1.0f - fade) + stealLastR_ * fade;
            --stealFadeSamples_;
        }

        stealLastL_ = fL;
        stealLastR_ = fR;
        outL = fL;
        outR = fR;
    }

private:
    static float generateOsc(WaveShape shape, double phase, double dt, float& triState) noexcept
    {
        constexpr double kTwoPi = 6.28318530717958647692;
        switch (shape) {
            case WaveShape::Sine:
                return static_cast<float>(std::sin(kTwoPi * phase));

            case WaveShape::Saw: {
                float s = static_cast<float>(2.0 * phase - 1.0);
                s -= polyBlep(phase, dt);
                return s;
            }

            case WaveShape::Square: {
                float s = (phase < 0.5) ? 1.0f : -1.0f;
                s += polyBlep(phase, dt);
                double p2 = phase + 0.5;
                if (p2 >= 1.0) p2 -= 1.0;
                s -= polyBlep(p2, dt);
                return s;
            }

            case WaveShape::Triangle: {
                // Leaky integration of band-limited PolyBLEP square wave
                float sq = (phase < 0.5) ? 1.0f : -1.0f;
                sq += polyBlep(phase, dt);
                double p2 = phase + 0.5;
                if (p2 >= 1.0) p2 -= 1.0;
                sq -= polyBlep(p2, dt);
                const float gain = static_cast<float>(4.0 * dt);
                triState = gain * sq + (1.0f - gain * 0.02f) * triState;
                return juce::jlimit(-1.0f, 1.0f, triState);
            }
        }
        return 0.0f;
    }

    bool active_ = false;
    bool held_ = false;
    bool sustained_ = false;
    int midiNote_ = -1;
    float velocity_ = 0.0f;
    uint64_t age_ = 0;

    double phaseL_ = 0.0;
    double phaseR_ = 0.0;
    double phaseSub_ = 0.0;
    float triStateL_ = 0.0f;
    float triStateR_ = 0.0f;

    double currentPitchNote_ = 60.0;
    double targetPitchNote_ = 60.0;

    int stealFadeSamples_ = 0;
    int stealFadeTotal_ = 1;
    float stealLastL_ = 0.0f;
    float stealLastR_ = 0.0f;

    SmoothEnv env_;
    ZdfLowPass24 filterL_;
    ZdfLowPass24 filterR_;
};

class SolenEngine {
public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kDefaultPolyphony = 8;
    static constexpr int kMonoStackMax = 32;

    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        reset();
        const double smoothSec = 0.012;
        smCutoff_.reset(sampleRate_, smoothSec);
        smReso_.reset(sampleRate_, smoothSec);
        smEnvAmt_.reset(sampleRate_, smoothSec);
        smDetune_.reset(sampleRate_, smoothSec);
        smOsc1Level_.reset(sampleRate_, smoothSec);
        smSubLevel_.reset(sampleRate_, smoothSec);
        smMasterGain_.reset(sampleRate_, smoothSec);
        smPitchBend_.reset(sampleRate_, 0.006);
        smoothInitialized_ = false;
    }

    void reset() noexcept
    {
        for (auto& v : voices_) v.reset();
        monoStackSize_ = 0;
        sustainPedal_ = false;
        pitchBendNorm_ = 0.0f;
        lastPlayedPitch_ = 60.0;
        hasLastPitch_ = false;
        noteAgeCounter_ = 0;
        scope_.clear();
        smoothInitialized_ = false;
    }

    void setRandomSeed(uint64_t seed) noexcept { rng_.seed(seed); }

    ScopeBuffer& getScopeBuffer() noexcept { return scope_; }
    const ScopeBuffer& getScopeBuffer() const noexcept { return scope_; }

    // Safe for ANY block size (1 sample up to arbitrarily large blocks > prepareToPlay's estimate).
    void processBlock(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const EngineParams& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0)
            return;

        // Clear any channels > 2
        for (int ch = 2; ch < numChannels; ++ch)
            buffer.clear(ch, 0, numSamples);

        const float masterLin = juce::Decibels::decibelsToGain(p.masterGainDb);
        if (!smoothInitialized_) {
            smCutoff_.setCurrentAndTargetValue(p.fltCutoffHz);
            smReso_.setCurrentAndTargetValue(p.fltReso);
            smEnvAmt_.setCurrentAndTargetValue(p.fltEnvAmt);
            smDetune_.setCurrentAndTargetValue(p.osc1DetuneCents);
            smOsc1Level_.setCurrentAndTargetValue(p.osc1Level);
            smSubLevel_.setCurrentAndTargetValue(p.subLevel);
            smMasterGain_.setCurrentAndTargetValue(masterLin);
            smPitchBend_.setCurrentAndTargetValue(pitchBendNorm_ * static_cast<float>(p.pitchBendRange));
            smoothInitialized_ = true;
        } else {
            smCutoff_.setTargetValue(p.fltCutoffHz);
            smReso_.setTargetValue(p.fltReso);
            smEnvAmt_.setTargetValue(p.fltEnvAmt);
            smDetune_.setTargetValue(p.osc1DetuneCents);
            smOsc1Level_.setTargetValue(p.osc1Level);
            smSubLevel_.setTargetValue(p.subLevel);
            smMasterGain_.setTargetValue(masterLin);
        }

        float* left = buffer.getWritePointer(0);
        float* right = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        int cursor = 0;
        for (const auto meta : midi) {
            const int evPos = juce::jlimit(0, numSamples, meta.samplePosition);
            if (evPos > cursor) {
                renderSpan(left, right, cursor, evPos - cursor, p);
                cursor = evPos;
            }
            handleMidiEvent(meta.getMessage(), p);
        }

        if (cursor < numSamples)
            renderSpan(left, right, cursor, numSamples - cursor, p);
    }

private:
    void handleMidiEvent(const juce::MidiMessage& msg, const EngineParams& p) noexcept
    {
        if (msg.isNoteOn()) {
            const float vel = msg.getFloatVelocity();
            if (vel <= 0.0f) {
                handleNoteOff(msg.getNoteNumber(), p);
            } else {
                handleNoteOn(msg.getNoteNumber(), vel, p);
            }
        } else if (msg.isNoteOff()) {
            handleNoteOff(msg.getNoteNumber(), p);
        } else if (msg.isPitchWheel()) {
            pitchBendNorm_ = (static_cast<float>(msg.getPitchWheelValue()) - 8192.0f) / 8192.0f;
            smPitchBend_.setTargetValue(pitchBendNorm_ * static_cast<float>(p.pitchBendRange));
        } else if (msg.isController()) {
            const int cc = msg.getControllerNumber();
            const int val = msg.getControllerValue();
            if (cc == 64) { // Sustain pedal
                const bool down = (val >= 64);
                if (sustainPedal_ && !down) {
                    for (auto& v : voices_) {
                        if (v.isActive() && v.isSustained())
                            v.releaseNote();
                    }
                }
                sustainPedal_ = down;
            } else if (cc == 123 || cc == 121) { // All Notes Off / Reset All Controllers
                sustainPedal_ = false;
                monoStackSize_ = 0;
                for (auto& v : voices_) {
                    if (v.isActive())
                        v.releaseNote();
                }
                if (cc == 121) {
                    pitchBendNorm_ = 0.0f;
                    smPitchBend_.setTargetValue(0.0f);
                }
            } else if (cc == 120) { // All Sound Off
                sustainPedal_ = false;
                monoStackSize_ = 0;
                for (auto& v : voices_)
                    v.forceStop();
            }
        } else if (msg.isAllNotesOff()) {
            sustainPedal_ = false;
            monoStackSize_ = 0;
            for (auto& v : voices_) {
                if (v.isActive())
                    v.releaseNote();
            }
        } else if (msg.isAllSoundOff()) {
            sustainPedal_ = false;
            monoStackSize_ = 0;
            for (auto& v : voices_)
                v.forceStop();
        }
    }

    void pushMonoNote(int note, float vel) noexcept
    {
        // Remove if already present
        for (int i = 0; i < monoStackSize_; ++i) {
            if (monoNotes_[i] == note) {
                for (int j = i; j + 1 < monoStackSize_; ++j) {
                    monoNotes_[j] = monoNotes_[j + 1];
                    monoVels_[j] = monoVels_[j + 1];
                }
                --monoStackSize_;
                break;
            }
        }
        if (monoStackSize_ >= kMonoStackMax) {
            for (int i = 1; i < kMonoStackMax; ++i) {
                monoNotes_[i - 1] = monoNotes_[i];
                monoVels_[i - 1] = monoVels_[i];
            }
            monoStackSize_ = kMonoStackMax - 1;
        }
        monoNotes_[monoStackSize_] = note;
        monoVels_[monoStackSize_] = vel;
        ++monoStackSize_;
    }

    void removeMonoNote(int note) noexcept
    {
        for (int i = 0; i < monoStackSize_; ++i) {
            if (monoNotes_[i] == note) {
                for (int j = i; j + 1 < monoStackSize_; ++j) {
                    monoNotes_[j] = monoNotes_[j + 1];
                    monoVels_[j] = monoVels_[j + 1];
                }
                --monoStackSize_;
                break;
            }
        }
    }

    void handleNoteOn(int note, float vel, const EngineParams& p) noexcept
    {
        ++noteAgeCounter_;

        if (p.voiceMode == VoiceMode::Mono || p.voiceMode == VoiceMode::Legato) {
            // Stop any extra poly voices cleanly if mode was just switched
            for (int i = 1; i < kMaxVoices; ++i) {
                if (voices_[i].isActive())
                    voices_[i].releaseNote();
            }

            const bool overlap = (monoStackSize_ > 0) && voices_[0].isActive();
            const double startPitch = overlap
                ? voices_[0].getCurrentPitchNote()
                : (hasLastPitch_ ? lastPlayedPitch_ : static_cast<double>(note));

            pushMonoNote(note, vel);

            const bool legato = (p.voiceMode == VoiceMode::Legato) && overlap;
            const bool doGlide = overlap && (p.glideMs > 0.1f);
            voices_[0].startNote(note, vel, noteAgeCounter_, legato, doGlide, startPitch, sampleRate_);
            lastPlayedPitch_ = static_cast<double>(note);
            hasLastPitch_ = true;
            return;
        }

        // Polyphonic mode (up to kDefaultPolyphony voices)
        int chosen = -1;
        // 1. Reuse voice playing the exact same note
        for (int i = 0; i < kDefaultPolyphony; ++i) {
            if (voices_[i].isActive() && voices_[i].getMidiNote() == note) {
                chosen = i;
                break;
            }
        }
        // 2. Find free voice
        if (chosen < 0) {
            for (int i = 0; i < kDefaultPolyphony; ++i) {
                if (!voices_[i].isActive()) {
                    chosen = i;
                    break;
                }
            }
        }
        // 3. Steal quietest released voice, else oldest voice
        if (chosen < 0) {
            float minEnv = 2.0f;
            for (int i = 0; i < kDefaultPolyphony; ++i) {
                if (!voices_[i].isHeld() && voices_[i].getEnvValue() < minEnv) {
                    minEnv = voices_[i].getEnvValue();
                    chosen = i;
                }
            }
        }
        if (chosen < 0) {
            uint64_t oldest = UINT64_MAX;
            for (int i = 0; i < kDefaultPolyphony; ++i) {
                if (voices_[i].getAge() < oldest) {
                    oldest = voices_[i].getAge();
                    chosen = i;
                }
            }
        }

        const bool doGlide = hasLastPitch_ && (p.glideMs > 0.1f);
        voices_[chosen].startNote(note, vel, noteAgeCounter_, false, doGlide,
                                  hasLastPitch_ ? lastPlayedPitch_ : static_cast<double>(note),
                                  sampleRate_);
        lastPlayedPitch_ = static_cast<double>(note);
        hasLastPitch_ = true;
    }

    void handleNoteOff(int note, const EngineParams& p) noexcept
    {
        if (p.voiceMode == VoiceMode::Mono || p.voiceMode == VoiceMode::Legato) {
            const bool wasTop = (monoStackSize_ > 0 && monoNotes_[monoStackSize_ - 1] == note);
            removeMonoNote(note);

            if (monoStackSize_ > 0 && wasTop) {
                const int prevNote = monoNotes_[monoStackSize_ - 1];
                const float prevVel = monoVels_[monoStackSize_ - 1];
                const bool legato = (p.voiceMode == VoiceMode::Legato);
                const bool doGlide = (p.glideMs > 0.1f);
                voices_[0].startNote(prevNote, prevVel, ++noteAgeCounter_, legato, doGlide,
                                     voices_[0].getCurrentPitchNote(), sampleRate_);
                lastPlayedPitch_ = static_cast<double>(prevNote);
            } else if (monoStackSize_ == 0) {
                if (sustainPedal_) {
                    voices_[0].setSustained(true);
                } else {
                    voices_[0].releaseNote();
                }
            }
            return;
        }

        for (int i = 0; i < kDefaultPolyphony; ++i) {
            if (voices_[i].isActive() && voices_[i].isHeld() && voices_[i].getMidiNote() == note) {
                if (sustainPedal_) {
                    voices_[i].setSustained(true);
                } else {
                    voices_[i].releaseNote();
                }
            }
        }
    }

    void renderSpan(float* left, float* right, int startSample, int count, const EngineParams& p) noexcept
    {
        for (int i = 0; i < count; ++i) {
            const float cutoff = smCutoff_.getNextValue();
            const float reso = smReso_.getNextValue();
            const float envAmt = smEnvAmt_.getNextValue();
            const float detune = smDetune_.getNextValue();
            const float osc1Lvl = smOsc1Level_.getNextValue();
            const float subLvl = smSubLevel_.getNextValue();
            const float master = smMasterGain_.getNextValue();
            const float bendSt = smPitchBend_.getNextValue();

            float sumL = 0.0f;
            float sumR = 0.0f;

            for (int v = 0; v < kMaxVoices; ++v) {
                if (voices_[v].isActive()) {
                    float vL = 0.0f, vR = 0.0f;
                    voices_[v].renderSample(sampleRate_, p, bendSt, cutoff, reso, envAmt,
                                            detune, osc1Lvl, subLvl, vL, vR);
                    sumL += vL;
                    sumR += vR;
                }
            }

            // Gentle safety soft-clipper so polyphonic chords never hard-clip above 0 dBFS
            const float outL = std::tanh(sumL * master * 0.95f);
            const float outR = std::tanh(sumR * master * 0.95f);

            const int idx = startSample + i;
            left[idx] = outL;
            if (right != nullptr)
                right[idx] = outR;

            scope_.push(0.5f * (outL + outR));
        }
    }

    double sampleRate_ = 44100.0;
    std::array<SolenVoice, kMaxVoices> voices_;
    std::array<int, kMonoStackMax> monoNotes_{};
    std::array<float, kMonoStackMax> monoVels_{};
    int monoStackSize_ = 0;

    bool sustainPedal_ = false;
    float pitchBendNorm_ = 0.0f;
    double lastPlayedPitch_ = 60.0;
    bool hasLastPitch_ = false;
    uint64_t noteAgeCounter_ = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smCutoff_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smReso_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smEnvAmt_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smDetune_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smOsc1Level_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smSubLevel_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smMasterGain_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smPitchBend_;
    bool smoothInitialized_ = false;

    DeterministicRng rng_;
    ScopeBuffer scope_;
};

} // namespace solen
