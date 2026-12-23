#pragma once
#include "WavetableBank.h"
#include "FastMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace solen {

enum class OscMode : int {
    Wavetable = 0,
    FM = 1,
    Granular = 2,
    Sample = 3,
    PhysicalModel = 4
};
inline constexpr int kNumOscModes = 5;

inline const char* oscModeName(OscMode m) noexcept
{
    static constexpr const char* kNames[kNumOscModes] = {
        "Wavetable", "FM", "Granular", "Sample", "Phys Model"
    };
    const int idx = std::clamp(static_cast<int>(m), 0, kNumOscModes - 1);
    return kNames[idx];
}

enum class NoiseType : int {
    White = 0,
    Pink = 1,
    Air = 2,
    Vinyl = 3
};
inline constexpr int kNumNoiseTypes = 4;

inline const char* noiseTypeName(NoiseType t) noexcept
{
    static constexpr const char* kNames[kNumNoiseTypes] = {
        "White", "Pink", "Air", "Vinyl"
    };
    const int idx = std::clamp(static_cast<int>(t), 0, kNumNoiseTypes - 1);
    return kNames[idx];
}

// Optional user-loaded custom sample (immutable once published in RuntimePatchData).
struct CustomSample {
    std::vector<float> mono;
    double sampleRate = 48000.0;
    double rootFreqHz = 261.6255653; // C4
    bool valid = false;
};

// Built-in original procedural sample bank (6 copyright-free synthetic instruments, C4 root, 48 kHz, ~1.5 s each).
class BuiltInSampleBank {
public:
    static constexpr int kNumSamples = 6;
    static constexpr double kSampleRate = 48000.0;
    static constexpr int kLength = 72000; // 1.5 seconds
    static constexpr double kRootHz = 261.6255653005986; // C4

    static const BuiltInSampleBank& instance()
    {
        static const BuiltInSampleBank bank;
        return bank;
    }

    static const char* sampleName(int idx) noexcept
    {
        static constexpr const char* kNames[kNumSamples] = {
            "Ceramic Tine", "Glass Choir", "Analog Brass", "Bowed String", "Mallet Kalimba", "Airy Formant"
        };
        return kNames[std::clamp(idx, 0, kNumSamples - 1)];
    }

    const std::vector<float>& getSamples(int idx) const noexcept
    {
        return bank_[static_cast<size_t>(std::clamp(idx, 0, kNumSamples - 1))];
    }

private:
    BuiltInSampleBank()
    {
        constexpr double twoPi = 6.283185307179586476925286766559;
        for (int s = 0; s < kNumSamples; ++s) {
            auto& buf = bank_[static_cast<size_t>(s)];
            buf.resize(kLength, 0.0f);
            float peak = 1.0e-5f;

            for (int i = 0; i < kLength; ++i) {
                const double t = static_cast<double>(i) / kSampleRate;
                const double ph = twoPi * kRootHz * t;
                double v = 0.0;

                switch (s) {
                    case 0: { // Ceramic Tine (warm Rhodes-like electric piano)
                        const double bodyEnv = 0.30 + 0.70 * std::exp(-t * 0.9);
                        const double tineEnv = std::exp(-t * 12.0);
                        v = 0.72 * std::sin(ph) * bodyEnv
                          + 0.22 * std::sin(2.0 * ph + 0.3 * std::sin(ph * 7.0) * tineEnv) * std::exp(-t * 2.2)
                          + 0.14 * std::sin(3.0 * ph) * std::exp(-t * 4.0)
                          + 0.18 * std::sin(14.0 * ph) * tineEnv;
                        break;
                    }
                    case 1: { // Glass Choir (shimmering harmonic bell-pad)
                        const double attack = std::min(1.0, t / 0.06);
                        const double decay = std::exp(-t * 0.7);
                        const double vib = 0.003 * std::sin(twoPi * 4.5 * t);
                        v = attack * decay * (
                            0.55 * std::sin(ph * (1.0 + vib))
                          + 0.30 * std::sin(ph * 2.002)
                          + 0.22 * std::sin(ph * 3.005)
                          + 0.14 * std::sin(ph * 4.996) * std::exp(-t * 1.8)
                          + 0.10 * std::sin(ph * 6.01) * std::exp(-t * 2.4));
                        break;
                    }
                    case 2: { // Analog Brass (rich band-limited additive saw stack with slight detune)
                        const double attack = std::min(1.0, t / 0.045);
                        const double bright = 0.4 + 0.6 * std::exp(-t * 1.6);
                        for (int h = 1; h <= 14; ++h) {
                            const double amp = (1.0 / h) * std::pow(bright, h * 0.35);
                            v += amp * (0.55 * std::sin(ph * h) + 0.45 * std::sin(ph * h * 1.0035 + 0.5 * h));
                        }
                        v *= attack * 0.45;
                        break;
                    }
                    case 3: { // Bowed Ceramic String (odd/even rich sustained bow texture)
                        const double attack = std::min(1.0, t / 0.09);
                        const double vib = 0.0045 * std::sin(twoPi * 5.2 * t);
                        for (int h = 1; h <= 12; ++h) {
                            const double weight = (h % 2 == 1 ? 1.0 : 0.65) / std::pow(static_cast<double>(h), 1.15);
                            v += weight * std::sin(ph * h * (1.0 + vib) + 0.3 * h);
                        }
                        v *= attack * 0.55;
                        break;
                    }
                    case 4: { // Mallet Kalimba (wooden resonant pluck with overtone knock)
                        const double body = 0.35 + 0.65 * std::exp(-t * 1.4);
                        const double knock = std::exp(-t * 28.0);
                        v = 0.78 * std::sin(ph) * body
                          + 0.28 * std::sin(ph * 2.756) * std::exp(-t * 9.0)
                          + 0.16 * std::sin(ph * 5.404) * std::exp(-t * 18.0)
                          + 0.20 * std::sin(ph * 9.1) * knock;
                        break;
                    }
                    case 5:
                    default: { // Airy Formant (vocal-like harmonic cluster)
                        const double attack = std::min(1.0, t / 0.05);
                        const double lfo = std::sin(twoPi * 2.2 * t);
                        const double f1 = 3.0 + 0.8 * lfo;
                        const double f2 = 7.5 - 1.0 * lfo;
                        for (int h = 1; h <= 14; ++h) {
                            const double g1 = std::exp(-0.45 * (h - f1) * (h - f1));
                            const double g2 = 0.6 * std::exp(-0.35 * (h - f2) * (h - f2));
                            v += (0.25 / h + 0.45 * g1 + 0.35 * g2) * std::sin(ph * h);
                        }
                        v *= attack * 0.4;
                        break;
                    }
                }

                // Short fade-out at end to prevent loop click
                if (i > kLength - 1024) {
                    const double fade = static_cast<double>(kLength - i) / 1024.0;
                    v *= fade;
                }
                buf[static_cast<size_t>(i)] = static_cast<float>(v);
                peak = std::max(peak, std::abs(buf[static_cast<size_t>(i)]));
            }

            const float norm = 0.90f / peak;
            for (float& x : buf)
                x *= norm;
        }
    }

    std::array<std::vector<float>, kNumSamples> bank_{};
};

// Per-voice multi-mode oscillator DSP (zero audio-thread allocations).
class OscSlotDSP {
public:
    static constexpr int kMaxUnison = 7;
    static constexpr int kMaxGrains = 6;
    static constexpr int kPhysBufSize = 2048; // supports down to ~21 Hz @ 44.1 kHz, ~43 Hz @ 88.2 kHz

    void reset() noexcept
    {
        phases_.fill(0.0);
        modPhases_.fill(0.0);
        samplePos_ = 0.0;
        physBuf_.fill(0.0f);
        physWrite_ = 0;
        physLp_ = 0.0f;
        physExciteLeft_ = 0;
        for (auto& g : grains_)
            g = {};
        grainSpawnTimer_ = 0.0;
    }

    void noteOn(uint32_t& rngState, float startPos, bool resetPhase = true) noexcept
    {
        if (resetPhase) {
            for (int u = 0; u < kMaxUnison; ++u) {
                phases_[static_cast<size_t>(u)] = (u == 0) ? 0.0 : nextUni(rngState);
                modPhases_[static_cast<size_t>(u)] = 0.0;
            }
        }
        samplePos_ = static_cast<double>(std::clamp(startPos, 0.0f, 0.85f)) * BuiltInSampleBank::kLength;

        // Arm textbook Karplus-Strong pluck excitation burst (injected directly into waveguide)
        physBuf_.fill(0.0f);
        physWrite_ = 0;
        physLp_ = 0.0f;
        physExciteLeft_ = 96;

        // Seed granular grains
        for (int i = 0; i < kMaxGrains; ++i) {
            grains_[static_cast<size_t>(i)].active = false;
        }
        grainSpawnTimer_ = 0.0;
    }

    // Render one stereo sample pair for this oscillator slot.
    inline void processSample(OscMode mode,
                              double freqHz,
                              double sampleRate,
                              int tableIdx,
                              int legacyWaveIdx,
                              float wtPos,
                              float detuneCents,
                              int unisonCount,
                              float width,
                              bool useCustomWt,
                              const WavetableBank& wtBank,
                              const CustomWavetable* customWt,
                              const CustomSample* customSample,
                              uint32_t& rngState,
                              float& outL,
                              float& outR) noexcept
    {
        outL = 0.0f;
        outR = 0.0f;
        const double safeFreq = std::clamp(freqHz, 8.0, sampleRate * 0.45);
        const double invSr = 1.0 / sampleRate;
        const int uCount = std::clamp(unisonCount, 1, kMaxUnison);

        switch (mode) {
            case OscMode::Wavetable: {
                updateUnisonCache(uCount, detuneCents, width, false);
                const float pos = std::clamp(wtPos, 0.0f, 1.0f);

                for (int u = 0; u < uCount; ++u) {
                    const double uFreq = safeFreq * uniDetRatio_[static_cast<size_t>(u)];
                    const double inc = std::clamp(uFreq * invSr, 1.0e-6, 0.49);

                    double ph = phases_[static_cast<size_t>(u)];
                    const float s = (useCustomWt && customWt != nullptr && customWt->valid)
                                  ? customWt->sample(pos, ph, inc)
                                  : wtBank.sample(tableIdx, legacyWaveIdx, pos, ph, inc);
                    ph += inc;
                    if (ph >= 1.0) ph -= std::floor(ph);
                    phases_[static_cast<size_t>(u)] = ph;

                    outL += s * uniGainL_[static_cast<size_t>(u)];
                    outR += s * uniGainR_[static_cast<size_t>(u)];
                }
                break;
            }

            case OscMode::FM: {
                // Musical 2-op Phase Modulation with harmonic ratio selected by tableIdx (0..7)
                // and FM depth/index controlled by wtPos (0..1 -> 0..5.5 rad), slight feedback for grit.
                static constexpr double kRatios[8] = { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 7.0 };
                const double ratio = kRatios[std::clamp(tableIdx, 0, 7)];
                // Reduce FM index slightly at very high notes to prevent aliasing
                const double nyqTaper = std::clamp(1.0 - (safeFreq * ratio) / (sampleRate * 0.35), 0.08, 1.0);
                const double fmIndex = static_cast<double>(std::clamp(wtPos, 0.0f, 1.0f)) * 5.2 * nyqTaper;
                constexpr double twoPi = 6.283185307179586476925286766559;

                const int fmUni = std::min(uCount, 3);
                updateUnisonCache(fmUni, detuneCents, width, true);
                const auto& lut = FastSinLUT::instance();
                const double fmPhaseScale = fmIndex / twoPi;

                for (int u = 0; u < fmUni; ++u) {
                    const double uFreq = safeFreq * uniDetRatio_[static_cast<size_t>(u)];
                    const double cInc = std::clamp(uFreq * invSr, 1.0e-6, 0.48);
                    const double mInc = std::clamp(uFreq * ratio * invSr, 1.0e-6, 0.48);

                    double cPh = phases_[static_cast<size_t>(u)];
                    double mPh = modPhases_[static_cast<size_t>(u)];

                    const double modSig = static_cast<double>(lut.sinPhase(mPh));
                    const float s = lut.sinPhase(cPh + fmPhaseScale * modSig);

                    cPh += cInc;
                    if (cPh >= 1.0) cPh -= std::floor(cPh);
                    mPh += mInc;
                    if (mPh >= 1.0) mPh -= std::floor(mPh);

                    phases_[static_cast<size_t>(u)] = cPh;
                    modPhases_[static_cast<size_t>(u)] = mPh;

                    outL += s * uniGainL_[static_cast<size_t>(u)];
                    outR += s * uniGainR_[static_cast<size_t>(u)];
                }
                break;
            }

            case OscMode::Sample: {
                const float* data = nullptr;
                int len = 0;
                double srcSr = BuiltInSampleBank::kSampleRate;
                double rootHz = BuiltInSampleBank::kRootHz;

                if (customSample != nullptr && customSample->valid && customSample->mono.size() > 64) {
                    data = customSample->mono.data();
                    len = static_cast<int>(customSample->mono.size());
                    srcSr = customSample->sampleRate;
                    rootHz = customSample->rootFreqHz;
                } else {
                    const auto& buf = BuiltInSampleBank::instance().getSamples(tableIdx % BuiltInSampleBank::kNumSamples);
                    data = buf.data();
                    len = static_cast<int>(buf.size());
                }

                const double rate = (safeFreq / rootHz) * (srcSr / sampleRate);
                const int loopStart = std::min(len - 32, static_cast<int>(std::clamp(wtPos, 0.0f, 0.70f) * len * 0.5f));
                const int loopLen = std::max(64, len - loopStart - 4);

                if (samplePos_ >= static_cast<double>(len - 2))
                    samplePos_ = static_cast<double>(loopStart) + std::fmod(samplePos_ - loopStart, static_cast<double>(loopLen));
                if (samplePos_ < 0.0)
                    samplePos_ = 0.0;

                const float s = cubicSample(data, len, samplePos_);
                samplePos_ += rate;

                // Subtle stereo spread from detune/width using slight dual read if unison > 1
                if (uCount > 1 && width > 0.05f) {
                    const double offsetPos = std::fmod(samplePos_ + 211.0 + detuneCents * 5.0, static_cast<double>(len - 4));
                    const float s2 = cubicSample(data, len, offsetPos);
                    outL = s * (1.0f - 0.3f * width) + s2 * (0.3f * width);
                    outR = s2 * (1.0f - 0.3f * width) + s * (0.3f * width);
                } else {
                    outL = s;
                    outR = s;
                }
                break;
            }

            case OscMode::Granular: {
                const float* data = nullptr;
                int len = 0;
                double srcSr = BuiltInSampleBank::kSampleRate;
                double rootHz = BuiltInSampleBank::kRootHz;

                if (customSample != nullptr && customSample->valid && customSample->mono.size() > 64) {
                    data = customSample->mono.data();
                    len = static_cast<int>(customSample->mono.size());
                    srcSr = customSample->sampleRate;
                    rootHz = customSample->rootFreqHz;
                } else {
                    const auto& buf = BuiltInSampleBank::instance().getSamples(tableIdx % BuiltInSampleBank::kNumSamples);
                    data = buf.data();
                    len = static_cast<int>(buf.size());
                }

                // Grain size ~45–95 ms, spawn interval ~18–32 ms
                const double grainDurSamples = sampleRate * (0.055 + 0.035 * (1.0 - std::clamp(detuneCents / 40.0f, 0.0f, 1.0f)));
                const double spawnInterval = grainDurSamples / 3.2;

                grainSpawnTimer_ -= 1.0;
                if (grainSpawnTimer_ <= 0.0) {
                    grainSpawnTimer_ = spawnInterval;
                    // Find an inactive grain slot
                    for (int g = 0; g < kMaxGrains; ++g) {
                        auto& gr = grains_[static_cast<size_t>(g)];
                        if (!gr.active) {
                            gr.active = true;
                            gr.age = 0.0;
                            gr.duration = grainDurSamples;
                            const float scatter = (nextUni(rngState) - 0.5f) * 0.06f * (0.3f + detuneCents / 40.0f);
                            const float posNorm = std::clamp(wtPos * 0.78f + scatter, 0.0f, 0.85f);
                            gr.readPos = static_cast<double>(posNorm) * static_cast<double>(len - 256);
                            const float pitchJitter = (nextUni(rngState) - 0.5f) * detuneCents * 0.45f;
                            gr.rate = (safeFreq / rootHz) * std::pow(2.0, pitchJitter / 1200.0) * (srcSr / sampleRate);
                            gr.pan = std::clamp(0.5f + (nextUni(rngState) - 0.5f) * 0.9f * width, 0.0f, 1.0f);
                            gr.panL = std::cos(gr.pan * 1.5707963f);
                            gr.panR = std::sin(gr.pan * 1.5707963f);
                            break;
                        }
                    }
                }

                const auto& lut = FastSinLUT::instance();
                float sumL = 0.0f, sumR = 0.0f;
                for (int g = 0; g < kMaxGrains; ++g) {
                    auto& gr = grains_[static_cast<size_t>(g)];
                    if (!gr.active) continue;

                    const double tNorm = gr.age / std::max(1.0, gr.duration);
                    if (tNorm >= 1.0) {
                        gr.active = false;
                        continue;
                    }
                    // Smooth Hann window
                    const float win = 0.5f - 0.5f * lut.cosPhase(tNorm);
                    if (gr.readPos >= static_cast<double>(len - 3))
                        gr.readPos = std::fmod(gr.readPos, static_cast<double>(len - 4));
                    const float s = cubicSample(data, len, gr.readPos) * win;
                    gr.readPos += gr.rate;
                    gr.age += 1.0;

                    sumL += s * gr.panL;
                    sumR += s * gr.panR;
                }

                outL = sumL * 0.72f;
                outR = sumR * 0.72f;
                break;
            }

            case OscMode::PhysicalModel: {
                // Karplus-Strong plucked/bowed string & mallet waveguide resonator.
                // Delay length tracks pitch precisely with fractional interpolation.
                const double delaySamples = std::clamp(sampleRate / safeFreq, 4.0, static_cast<double>(kPhysBufSize - 4));
                double readIdx = static_cast<double>(physWrite_) - delaySamples;
                while (readIdx < 0.0) readIdx += static_cast<double>(kPhysBufSize);

                const int i0 = static_cast<int>(readIdx) & (kPhysBufSize - 1);
                const int i1 = (i0 + 1) & (kPhysBufSize - 1);
                const float frac = static_cast<float>(readIdx - std::floor(readIdx));
                const float delayed = physBuf_[static_cast<size_t>(i0)]
                                    + frac * (physBuf_[static_cast<size_t>(i1)] - physBuf_[static_cast<size_t>(i0)]);

                // Material brightness controlled by wtPos (0 = warm nylon/wood, 1 = bright steel/bell)
                const float dampCoeff = 0.12f + 0.82f * std::clamp(wtPos, 0.0f, 1.0f);
                physLp_ = physLp_ + dampCoeff * (delayed - physLp_);

                // Pitch-compensated feedback for natural sustain across the keyboard
                const float decayBase = 0.992f + 0.0068f * std::clamp(static_cast<float>(tableIdx) / 7.0f, 0.0f, 1.0f);
                const float fb = std::clamp(decayBase, 0.985f, 0.9988f);
                float excite = 0.0f;
                if (physExciteLeft_ > 0) {
                    const float n = nextUni(rngState) * 2.0f - 1.0f;
                    const float env = std::sin(3.14159265f * static_cast<float>(physExciteLeft_) / 96.0f);
                    excite = n * env * 1.45f;
                    --physExciteLeft_;
                }
                float nextVal = excite + physLp_ * fb;

                // Soft-clip safeguard inside feedback loop
                if (!std::isfinite(nextVal)) nextVal = 0.0f;
                nextVal = std::clamp(nextVal, -2.0f, 2.0f);

                physBuf_[static_cast<size_t>(physWrite_)] = nextVal;
                physWrite_ = (physWrite_ + 1) & (kPhysBufSize - 1);

                // Subtle stereo body resonance via 2nd tap
                const int bodyTap = (physWrite_ - static_cast<int>(delaySamples * 0.37)) & (kPhysBufSize - 1);
                const float body = physBuf_[static_cast<size_t>(bodyTap)];
                outL = std::clamp(delayed * 2.1f + body * 0.35f * width, -1.5f, 1.5f);
                outR = std::clamp(delayed * 2.1f - body * 0.35f * width, -1.5f, 1.5f);
                break;
            }
        }
    }

private:
    struct Grain {
        bool active = false;
        double readPos = 0.0;
        double rate = 1.0;
        double age = 0.0;
        double duration = 2000.0;
        float pan = 0.5f;
        float panL = 0.70710678f;
        float panR = 0.70710678f;
    };

    inline void updateUnisonCache(int uCount, float detuneCents, float width, bool isFm) noexcept
    {
        if (uCount == cachedUniCount_ && isFm == cachedUniIsFm_
            && std::abs(detuneCents - cachedUniDet_) < 1.0e-5f
            && std::abs(width - cachedUniWidth_) < 1.0e-5f)
            return;
        cachedUniCount_ = uCount;
        cachedUniIsFm_ = isFm;
        cachedUniDet_ = detuneCents;
        cachedUniWidth_ = width;
        static constexpr float kUniSpread[7] = { 0.0f, -1.0f, 1.0f, -0.55f, 0.55f, -0.82f, 0.82f };
        static constexpr float kFmSpread[3]  = { 0.0f, -1.0f, 1.0f };
        const float normGain = 1.0f / std::sqrt(static_cast<float>(uCount));
        for (int u = 0; u < uCount; ++u) {
            const float spread = (uCount == 1) ? 0.0f : (isFm ? kFmSpread[u] : kUniSpread[u]);
            const double cents = static_cast<double>(spread * detuneCents);
            uniDetRatio_[static_cast<size_t>(u)] = (std::abs(cents) > 1.0e-6) ? std::pow(2.0, cents / 1200.0) : 1.0;
            const float pan = std::clamp(0.5f + 0.48f * spread * width, 0.0f, 1.0f);
            uniGainL_[static_cast<size_t>(u)] = std::cos(pan * 1.5707963f) * 1.41421356f * normGain;
            uniGainR_[static_cast<size_t>(u)] = std::sin(pan * 1.5707963f) * 1.41421356f * normGain;
        }
    }

    int cachedUniCount_ = -1;
    bool cachedUniIsFm_ = false;
    float cachedUniDet_ = -999.0f;
    float cachedUniWidth_ = -999.0f;
    std::array<double, kMaxUnison> uniDetRatio_{};
    std::array<float, kMaxUnison> uniGainL_{};
    std::array<float, kMaxUnison> uniGainR_{};

    static inline float nextUni(uint32_t& state) noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    }

    static inline float cubicSample(const float* data, int len, double pos) noexcept
    {
        const int idx = std::clamp(static_cast<int>(pos), 0, len - 2);
        const float f = static_cast<float>(pos - static_cast<double>(idx));
        const float y0 = data[std::max(0, idx - 1)];
        const float y1 = data[idx];
        const float y2 = data[std::min(len - 1, idx + 1)];
        const float y3 = data[std::min(len - 1, idx + 2)];
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    std::array<double, kMaxUnison> phases_{};
    std::array<double, kMaxUnison> modPhases_{};
    double samplePos_ = 0.0;

    std::array<float, kPhysBufSize> physBuf_{};
    int physWrite_ = 0;
    float physLp_ = 0.0f;
    int physExciteLeft_ = 0;

    std::array<Grain, kMaxGrains> grains_{};
    double grainSpawnTimer_ = 0.0;
};

// Lightweight musical noise generator (White, Pink, Air/HP, Vinyl) with 1-pole tone control.
class NoiseGenerator {
public:
    void reset() noexcept
    {
        b0_ = b1_ = b2_ = lp_ = hpPrev_ = 0.0f;
    }

    inline float process(NoiseType type, float tone, uint32_t& rngState) noexcept
    {
        const float white = nextUni(rngState) * 2.0f - 1.0f;
        float out = white;

        switch (type) {
            case NoiseType::White:
                out = white * 0.65f;
                break;

            case NoiseType::Pink:
                b0_ = 0.99765f * b0_ + white * 0.0990460f;
                b1_ = 0.96300f * b1_ + white * 0.2965164f;
                b2_ = 0.57000f * b2_ + white * 1.0526913f;
                out = (b0_ + b1_ + b2_ + white * 0.1848f) * 0.22f;
                break;

            case NoiseType::Air: {
                const float hp = white - hpPrev_;
                hpPrev_ = white * 0.88f;
                out = hp * 0.55f;
                break;
            }

            case NoiseType::Vinyl: {
                b0_ = 0.985f * b0_ + white * 0.08f;
                const float popTrig = nextUni(rngState);
                const float crackle = (popTrig > 0.9988f) ? ((nextUni(rngState) * 2.0f - 1.0f) * 1.4f) : 0.0f;
                out = b0_ * 0.35f + crackle;
                break;
            }
        }

        // Tone control (0 = dark lowpass, 1 = full bright)
        const float alpha = 0.04f + 0.94f * std::clamp(tone, 0.0f, 1.0f);
        lp_ += alpha * (out - lp_);
        return lp_;
    }

private:
    static inline float nextUni(uint32_t& state) noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    }

    float b0_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f;
    float lp_ = 0.0f, hpPrev_ = 0.0f;
};

} // namespace solen
