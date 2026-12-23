#pragma once
#include "ModMatrix.h"
#include "FastMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace solen {

enum class FxType : int {
    Distortion = 0,
    Chorus = 1,
    Phaser = 2,
    Delay = 3,
    Reverb = 4,
    EQ = 5,
    Compressor = 6
};
inline constexpr int kNumEffects = 7;

inline const char* fxTypeName(FxType t) noexcept
{
    static constexpr const char* kNames[kNumEffects] = {
        "DIST", "CHORUS", "PHASER", "DELAY", "REVERB", "EQ", "COMP"
    };
    const int idx = std::clamp(static_cast<int>(t), 0, kNumEffects - 1);
    return kNames[idx];
}

struct FxParams {
    // Distortion
    bool distOn = false;
    int distType = 0; // 0 = Tube, 1 = Hard Clip, 2 = Fold
    float distDrive = 0.35f;
    float distTone = 0.70f;
    float distMix = 0.50f;

    // Chorus
    bool chorusOn = false;
    float chorusRateHz = 0.9f;
    float chorusDepth = 0.45f;
    float chorusMix = 0.35f;

    // Phaser
    bool phaserOn = false;
    float phaserRateHz = 0.6f;
    float phaserDepth = 0.55f;
    float phaserFeedback = 0.45f;
    float phaserMix = 0.40f;

    // Delay
    bool delayOn = false;
    int delaySync = 0; // SyncDiv: 0=Free ms, 1..8=tempo sync
    float delayTimeMs = 320.0f;
    float delayFeedback = 0.38f;
    float delayTone = 0.65f;
    float delayMix = 0.25f;

    // Reverb
    bool reverbOn = false;
    float reverbSize = 0.55f;
    float reverbDamp = 0.45f;
    float reverbMix = 0.25f;

    // 3-Band EQ
    bool eqOn = false;
    float eqLowDb = 0.0f;
    float eqMidDb = 0.0f;
    float eqHighDb = 0.0f;

    // Compressor
    bool compOn = false;
    float compThreshDb = -14.0f;
    float compRatio = 4.0f;
    float compMakeupDb = 2.0f;
    float compMix = 1.0f;
};

// Reorderable 7-effect stereo rack. Zero allocations on audio thread, zero NaN/Inf, clean tails.
class EffectsRack {
public:
    void prepare(double sampleRate)
    {
        sr_ = std::max(8000.0, sampleRate);

        // Pre-allocate Chorus delay lines (~50 ms max)
        chorusLen_ = std::max(256, static_cast<int>(sr_ * 0.06) + 16);
        chorusBufL_.assign(static_cast<size_t>(chorusLen_), 0.0f);
        chorusBufR_.assign(static_cast<size_t>(chorusLen_), 0.0f);

        // Pre-allocate Stereo Delay lines (2.0 s max)
        delayLen_ = std::max(4096, static_cast<int>(sr_ * 2.05) + 16);
        delayBufL_.assign(static_cast<size_t>(delayLen_), 0.0f);
        delayBufR_.assign(static_cast<size_t>(delayLen_), 0.0f);

        // Pre-allocate Reverb comb + allpass lines (scaled to sample rate)
        static constexpr int kCombBase[4] = { 1116, 1188, 1277, 1356 };
        static constexpr int kApBase[2]   = { 556, 441 };
        const double scale = sr_ / 44100.0;
        for (int c = 0; c < 4; ++c) {
            const int lenL = std::max(32, static_cast<int>(std::round(kCombBase[c] * scale)));
            const int lenR = std::max(32, static_cast<int>(std::round((kCombBase[c] + 23) * scale)));
            revCombL_[static_cast<size_t>(c)].assign(static_cast<size_t>(lenL), 0.0f);
            revCombR_[static_cast<size_t>(c)].assign(static_cast<size_t>(lenR), 0.0f);
        }
        for (int a = 0; a < 2; ++a) {
            const int lenL = std::max(16, static_cast<int>(std::round(kApBase[a] * scale)));
            const int lenR = std::max(16, static_cast<int>(std::round((kApBase[a] + 19) * scale)));
            revApL_[static_cast<size_t>(a)].assign(static_cast<size_t>(lenL), 0.0f);
            revApR_[static_cast<size_t>(a)].assign(static_cast<size_t>(lenR), 0.0f);
        }

        reset();
    }

    void reset() noexcept
    {
        std::fill(chorusBufL_.begin(), chorusBufL_.end(), 0.0f);
        std::fill(chorusBufR_.begin(), chorusBufR_.end(), 0.0f);
        chorusWrite_ = 0;
        chorusPhase_ = 0.0;

        std::fill(delayBufL_.begin(), delayBufL_.end(), 0.0f);
        std::fill(delayBufR_.begin(), delayBufR_.end(), 0.0f);
        delayWrite_ = 0;
        delayLpL_ = delayLpR_ = 0.0f;

        for (int c = 0; c < 4; ++c) {
            std::fill(revCombL_[static_cast<size_t>(c)].begin(), revCombL_[static_cast<size_t>(c)].end(), 0.0f);
            std::fill(revCombR_[static_cast<size_t>(c)].begin(), revCombR_[static_cast<size_t>(c)].end(), 0.0f);
            revCombPosL_[static_cast<size_t>(c)] = 0;
            revCombPosR_[static_cast<size_t>(c)] = 0;
            revCombLpL_[static_cast<size_t>(c)] = 0.0f;
            revCombLpR_[static_cast<size_t>(c)] = 0.0f;
        }
        for (int a = 0; a < 2; ++a) {
            std::fill(revApL_[static_cast<size_t>(a)].begin(), revApL_[static_cast<size_t>(a)].end(), 0.0f);
            std::fill(revApR_[static_cast<size_t>(a)].begin(), revApR_[static_cast<size_t>(a)].end(), 0.0f);
            revApPosL_[static_cast<size_t>(a)] = 0;
            revApPosR_[static_cast<size_t>(a)] = 0;
        }

        distLpL_ = distLpR_ = 0.0f;
        phaserPhase_ = 0.0;
        phaserFbL_ = phaserFbR_ = 0.0f;
        for (auto& s : phaserApL_) s = 0.0f;
        for (auto& s : phaserApR_) s = 0.0f;

        for (auto& b : eqL_) b.reset();
        for (auto& b : eqR_) b.reset();
        lastEqLow_ = lastEqMid_ = lastEqHigh_ = -999.0f;

        compEnv_ = 0.0f;
    }

    void processBlock(float* chL, float* chR, int numSamples,
                      const FxParams& p,
                      const std::array<int, kNumEffects>& order,
                      double bpm) noexcept
    {
        if (numSamples <= 0 || chL == nullptr)
            return;

        // If mono buffer, mirror to a small scratch? In stereo (normal case), chR != nullptr.
        // We handle chR == nullptr safely by operating on L only.
        for (int slot = 0; slot < kNumEffects; ++slot) {
            const int fxId = std::clamp(order[static_cast<size_t>(slot)], 0, kNumEffects - 1);
            switch (static_cast<FxType>(fxId)) {
                case FxType::Distortion:
                    if (p.distOn && p.distMix > 0.0005f)
                        processDistortion(chL, chR, numSamples, p);
                    break;
                case FxType::Chorus:
                    if (p.chorusOn && p.chorusMix > 0.0005f)
                        processChorus(chL, chR, numSamples, p);
                    break;
                case FxType::Phaser:
                    if (p.phaserOn && p.phaserMix > 0.0005f)
                        processPhaser(chL, chR, numSamples, p);
                    break;
                case FxType::Delay:
                    if (p.delayOn && p.delayMix > 0.0005f)
                        processDelay(chL, chR, numSamples, p, bpm);
                    break;
                case FxType::Reverb:
                    if (p.reverbOn && p.reverbMix > 0.0005f)
                        processReverb(chL, chR, numSamples, p);
                    break;
                case FxType::EQ:
                    if (p.eqOn)
                        processEQ(chL, chR, numSamples, p);
                    break;
                case FxType::Compressor:
                    if (p.compOn && p.compMix > 0.0005f)
                        processCompressor(chL, chR, numSamples, p);
                    break;
            }
        }
    }

private:
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() noexcept { z1 = z2 = 0.0f; }

        inline float process(float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void setLowShelf(double sr, double freq, double gainDb) noexcept
        {
            const double A = std::pow(10.0, gainDb / 40.0);
            const double w0 = 6.283185307179586 * freq / sr;
            const double cosw = std::cos(w0), sinw = std::sin(w0);
            const double alpha = sinw * 0.5 * std::sqrt(2.0);
            const double twoSqrtA = 2.0 * std::sqrt(A) * alpha;
            const double a0 = (A + 1.0) + (A - 1.0) * cosw + twoSqrtA;
            b0 = static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cosw + twoSqrtA)) / a0);
            b1 = static_cast<float>((2.0 * A * ((A - 1.0) - (A + 1.0) * cosw)) / a0);
            b2 = static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cosw - twoSqrtA)) / a0);
            a1 = static_cast<float>((-2.0 * ((A - 1.0) + (A + 1.0) * cosw)) / a0);
            a2 = static_cast<float>(((A + 1.0) + (A - 1.0) * cosw - twoSqrtA) / a0);
        }

        void setPeak(double sr, double freq, double q, double gainDb) noexcept
        {
            const double A = std::pow(10.0, gainDb / 40.0);
            const double w0 = 6.283185307179586 * freq / sr;
            const double cosw = std::cos(w0), sinw = std::sin(w0);
            const double alpha = sinw / (2.0 * q);
            const double a0 = 1.0 + alpha / A;
            b0 = static_cast<float>((1.0 + alpha * A) / a0);
            b1 = static_cast<float>((-2.0 * cosw) / a0);
            b2 = static_cast<float>((1.0 - alpha * A) / a0);
            a1 = static_cast<float>((-2.0 * cosw) / a0);
            a2 = static_cast<float>((1.0 - alpha / A) / a0);
        }

        void setHighShelf(double sr, double freq, double gainDb) noexcept
        {
            const double A = std::pow(10.0, gainDb / 40.0);
            const double w0 = 6.283185307179586 * freq / sr;
            const double cosw = std::cos(w0), sinw = std::sin(w0);
            const double alpha = sinw * 0.5 * std::sqrt(2.0);
            const double twoSqrtA = 2.0 * std::sqrt(A) * alpha;
            const double a0 = (A + 1.0) - (A - 1.0) * cosw + twoSqrtA;
            b0 = static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cosw + twoSqrtA)) / a0);
            b1 = static_cast<float>((-2.0 * A * ((A - 1.0) + (A + 1.0) * cosw)) / a0);
            b2 = static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cosw - twoSqrtA)) / a0);
            a1 = static_cast<float>((2.0 * ((A - 1.0) - (A + 1.0) * cosw)) / a0);
            a2 = static_cast<float>(((A + 1.0) - (A - 1.0) * cosw - twoSqrtA) / a0);
        }
    };

    static inline float readLinear(const std::vector<float>& buf, int len, double pos) noexcept
    {
        while (pos < 0.0) pos += static_cast<double>(len);
        while (pos >= static_cast<double>(len)) pos -= static_cast<double>(len);
        const int i0 = static_cast<int>(pos);
        const int i1 = (i0 + 1 < len) ? (i0 + 1) : 0;
        const float f = static_cast<float>(pos - static_cast<double>(i0));
        return buf[static_cast<size_t>(i0)] + f * (buf[static_cast<size_t>(i1)] - buf[static_cast<size_t>(i0)]);
    }

    void processDistortion(float* chL, float* chR, int n, const FxParams& p) noexcept
    {
        const float drive = 1.0f + std::clamp(p.distDrive, 0.0f, 1.0f) * 18.0f;
        const float mix = std::clamp(p.distMix, 0.0f, 1.0f);
        const float toneAlpha = 0.08f + 0.88f * std::clamp(p.distTone, 0.0f, 1.0f);
        const float comp = 1.0f / (1.0f + 0.25f * std::log(drive));

        auto shape = [&](float x) noexcept -> float {
            const float d = x * drive;
            switch (p.distType) {
                case 1: return std::clamp(d, -1.0f, 1.0f);
                case 2: return FastSinLUT::instance().sinRad(std::clamp(d, -8.0f, 8.0f));
                case 0:
                default: return fastTanhf(d);
            }
        };

        for (int i = 0; i < n; ++i) {
            const float inL = chL[i];
            distLpL_ += toneAlpha * (shape(inL) * comp - distLpL_);
            chL[i] = inL * (1.0f - mix) + distLpL_ * mix;

            if (chR != nullptr) {
                const float inR = chR[i];
                distLpR_ += toneAlpha * (shape(inR) * comp - distLpR_);
                chR[i] = inR * (1.0f - mix) + distLpR_ * mix;
            }
        }
    }

    void processChorus(float* chL, float* chR, int n, const FxParams& p) noexcept
    {
        if (chorusLen_ <= 4) return;
        const double inc = std::clamp(static_cast<double>(p.chorusRateHz), 0.05, 8.0) / sr_;
        const double baseDelay = sr_ * 0.014;
        const double modAmp = sr_ * 0.009 * std::clamp(static_cast<double>(p.chorusDepth), 0.0, 1.0);
        const float mix = std::clamp(p.chorusMix, 0.0f, 1.0f);
        const auto& lut = FastSinLUT::instance();

        for (int i = 0; i < n; ++i) {
            const float inL = chL[i];
            const float inR = (chR != nullptr) ? chR[i] : inL;

            chorusBufL_[static_cast<size_t>(chorusWrite_)] = inL;
            chorusBufR_[static_cast<size_t>(chorusWrite_)] = inR;

            const double dL = baseDelay + modAmp * static_cast<double>(lut.sinPhase(chorusPhase_));
            const double dR = baseDelay + modAmp * static_cast<double>(lut.cosPhase(chorusPhase_));

            const float wL = readLinear(chorusBufL_, chorusLen_, static_cast<double>(chorusWrite_) - dL);
            const float wR = readLinear(chorusBufR_, chorusLen_, static_cast<double>(chorusWrite_) - dR);

            chL[i] = inL * (1.0f - mix * 0.5f) + wL * mix * 0.75f;
            if (chR != nullptr)
                chR[i] = inR * (1.0f - mix * 0.5f) + wR * mix * 0.75f;

            chorusWrite_ = (chorusWrite_ + 1) % chorusLen_;
            chorusPhase_ += inc;
            if (chorusPhase_ >= 1.0) chorusPhase_ -= 1.0;
        }
    }

    void processPhaser(float* chL, float* chR, int n, const FxParams& p) noexcept
    {
        const double inc = std::clamp(static_cast<double>(p.phaserRateHz), 0.05, 8.0) / sr_;
        const float depth = std::clamp(p.phaserDepth, 0.0f, 1.0f);
        const float fb = std::clamp(p.phaserFeedback, 0.0f, 0.85f);
        const float mix = std::clamp(p.phaserMix, 0.0f, 1.0f);
        const auto& lut = FastSinLUT::instance();
        const float invSr = 1.0f / static_cast<float>(sr_);
        const float maxFClamp = static_cast<float>(sr_ * 0.4);

        for (int i = 0; i < n; ++i) {
            const float lfoL = 0.5f + 0.5f * lut.sinPhase(phaserPhase_);
            const float lfoR = 0.5f + 0.5f * lut.cosPhase(phaserPhase_);
            const float minF = 240.0f, maxF = 2600.0f;
            const float fL = minF + (maxF - minF) * (0.15f + 0.85f * depth * lfoL);
            const float fR = minF + (maxF - minF) * (0.15f + 0.85f * depth * lfoR);

            const float wL = fastTanPiF(std::min(fL, maxFClamp) * invSr);
            const float aL = (1.0f - wL) / (1.0f + wL);

            float yL = chL[i] + phaserFbL_ * fb;
            for (int s = 0; s < 4; ++s) {
                const float out = -aL * yL + phaserApL_[static_cast<size_t>(s)];
                phaserApL_[static_cast<size_t>(s)] = yL + aL * out;
                yL = out;
            }
            phaserFbL_ = std::clamp(yL, -2.0f, 2.0f);
            chL[i] = chL[i] * (1.0f - mix * 0.5f) + yL * mix * 0.6f;

            if (chR != nullptr) {
                const float wR = fastTanPiF(std::min(fR, maxFClamp) * invSr);
                const float aR = (1.0f - wR) / (1.0f + wR);
                float yR = chR[i] + phaserFbR_ * fb;
                for (int s = 0; s < 4; ++s) {
                    const float out = -aR * yR + phaserApR_[static_cast<size_t>(s)];
                    phaserApR_[static_cast<size_t>(s)] = yR + aR * out;
                    yR = out;
                }
                phaserFbR_ = std::clamp(yR, -2.0f, 2.0f);
                chR[i] = chR[i] * (1.0f - mix * 0.5f) + yR * mix * 0.6f;
            }

            phaserPhase_ += inc;
            if (phaserPhase_ >= 1.0) phaserPhase_ -= 1.0;
        }
    }

    void processDelay(float* chL, float* chR, int n, const FxParams& p, double bpm) noexcept
    {
        if (delayLen_ <= 16) return;
        const double sec = syncDivToSeconds(p.delaySync, p.delayTimeMs, bpm);
        const double dSamplesL = std::clamp(sec * sr_, 4.0, static_cast<double>(delayLen_ - 8));
        const double dSamplesR = std::clamp(sec * 0.75 * sr_, 4.0, static_cast<double>(delayLen_ - 8)); // subtle stereo bounce
        const float fb = std::clamp(p.delayFeedback, 0.0f, 0.88f);
        const float toneAlpha = 0.08f + 0.88f * std::clamp(p.delayTone, 0.0f, 1.0f);
        const float mix = std::clamp(p.delayMix, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i) {
            const float inL = chL[i];
            const float inR = (chR != nullptr) ? chR[i] : inL;

            const float rdL = readLinear(delayBufL_, delayLen_, static_cast<double>(delayWrite_) - dSamplesL);
            const float rdR = readLinear(delayBufR_, delayLen_, static_cast<double>(delayWrite_) - dSamplesR);

            delayLpL_ += toneAlpha * (rdL - delayLpL_);
            delayLpR_ += toneAlpha * (rdR - delayLpR_);

            // Ping-pong cross-feed
            delayBufL_[static_cast<size_t>(delayWrite_)] = std::clamp(inL + delayLpR_ * fb, -4.0f, 4.0f);
            delayBufR_[static_cast<size_t>(delayWrite_)] = std::clamp(inR + delayLpL_ * fb, -4.0f, 4.0f);

            chL[i] = inL * (1.0f - mix * 0.45f) + delayLpL_ * mix;
            if (chR != nullptr)
                chR[i] = inR * (1.0f - mix * 0.45f) + delayLpR_ * mix;

            delayWrite_ = (delayWrite_ + 1) % delayLen_;
        }
    }

    void processReverb(float* chL, float* chR, int n, const FxParams& p) noexcept
    {
        const float fb = 0.70f + 0.25f * std::clamp(p.reverbSize, 0.0f, 1.0f);
        const float damp = 0.10f + 0.65f * std::clamp(p.reverbDamp, 0.0f, 1.0f);
        const float mix = std::clamp(p.reverbMix, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i) {
            const float inL = chL[i];
            const float inR = (chR != nullptr) ? chR[i] : inL;
            const float inMono = (inL + inR) * 0.22f;

            float sumL = 0.0f, sumR = 0.0f;
            for (int c = 0; c < 4; ++c) {
                auto& bufL = revCombL_[static_cast<size_t>(c)];
                int& posL = revCombPosL_[static_cast<size_t>(c)];
                const float outL = bufL[static_cast<size_t>(posL)];
                revCombLpL_[static_cast<size_t>(c)] = outL * (1.0f - damp) + revCombLpL_[static_cast<size_t>(c)] * damp;
                bufL[static_cast<size_t>(posL)] = std::clamp(inMono + revCombLpL_[static_cast<size_t>(c)] * fb, -4.0f, 4.0f);
                posL = (posL + 1) % static_cast<int>(bufL.size());
                sumL += outL;

                auto& bufR = revCombR_[static_cast<size_t>(c)];
                int& posR = revCombPosR_[static_cast<size_t>(c)];
                const float outR = bufR[static_cast<size_t>(posR)];
                revCombLpR_[static_cast<size_t>(c)] = outR * (1.0f - damp) + revCombLpR_[static_cast<size_t>(c)] * damp;
                bufR[static_cast<size_t>(posR)] = std::clamp(inMono + revCombLpR_[static_cast<size_t>(c)] * fb, -4.0f, 4.0f);
                posR = (posR + 1) % static_cast<int>(bufR.size());
                sumR += outR;
            }

            // 2 series allpass diffusers
            for (int a = 0; a < 2; ++a) {
                auto& apL = revApL_[static_cast<size_t>(a)];
                int& pL = revApPosL_[static_cast<size_t>(a)];
                const float bufOutL = apL[static_cast<size_t>(pL)];
                apL[static_cast<size_t>(pL)] = sumL + bufOutL * 0.5f;
                sumL = bufOutL - sumL * 0.5f;
                pL = (pL + 1) % static_cast<int>(apL.size());

                auto& apR = revApR_[static_cast<size_t>(a)];
                int& pR = revApPosR_[static_cast<size_t>(a)];
                const float bufOutR = apR[static_cast<size_t>(pR)];
                apR[static_cast<size_t>(pR)] = sumR + bufOutR * 0.5f;
                sumR = bufOutR - sumR * 0.5f;
                pR = (pR + 1) % static_cast<int>(apR.size());
            }

            chL[i] = inL * (1.0f - mix * 0.5f) + sumL * mix;
            if (chR != nullptr)
                chR[i] = inR * (1.0f - mix * 0.5f) + sumR * mix;
        }
    }

    void processEQ(float* chL, float* chR, int n, const FxParams& p) noexcept
    {
        if (std::abs(p.eqLowDb - lastEqLow_) > 0.01f
            || std::abs(p.eqMidDb - lastEqMid_) > 0.01f
            || std::abs(p.eqHighDb - lastEqHigh_) > 0.01f) {
            eqL_[0].setLowShelf(sr_, 120.0, p.eqLowDb);
            eqR_[0].setLowShelf(sr_, 120.0, p.eqLowDb);
            eqL_[1].setPeak(sr_, 1200.0, 0.9, p.eqMidDb);
            eqR_[1].setPeak(sr_, 1200.0, 0.9, p.eqMidDb);
            eqL_[2].setHighShelf(sr_, 6000.0, p.eqHighDb);
            eqR_[2].setHighShelf(sr_, 6000.0, p.eqHighDb);
            lastEqLow_ = p.eqLowDb;
            lastEqMid_ = p.eqMidDb;
            lastEqHigh_ = p.eqHighDb;
        }

        for (int i = 0; i < n; ++i) {
            float l = chL[i];
            l = eqL_[0].process(l);
            l = eqL_[1].process(l);
            l = eqL_[2].process(l);
            chL[i] = l;

            if (chR != nullptr) {
                float r = chR[i];
                r = eqR_[0].process(r);
                r = eqR_[1].process(r);
                r = eqR_[2].process(r);
                chR[i] = r;
            }
        }
    }

    void processCompressor(float* chL, float* chR, int n, const FxParams& p) noexcept
    {
        const float threshLin = std::pow(10.0f, std::clamp(p.compThreshDb, -40.0f, 0.0f) / 20.0f);
        const float ratio = std::clamp(p.compRatio, 1.0f, 16.0f);
        const float makeup = std::pow(10.0f, std::clamp(p.compMakeupDb, -6.0f, 18.0f) / 20.0f);
        const float mix = std::clamp(p.compMix, 0.0f, 1.0f);
        const float attCoeff = 1.0f - std::exp(-1.0f / static_cast<float>(sr_ * 0.006));
        const float relCoeff = 1.0f - std::exp(-1.0f / static_cast<float>(sr_ * 0.110));

        for (int i = 0; i < n; ++i) {
            const float inL = chL[i];
            const float inR = (chR != nullptr) ? chR[i] : inL;
            const float det = std::max(std::abs(inL), std::abs(inR));

            const float coeff = (det > compEnv_) ? attCoeff : relCoeff;
            compEnv_ += coeff * (det - compEnv_);

            float gain = 1.0f;
            if (compEnv_ > threshLin && compEnv_ > 1.0e-6f) {
                const float overDb = 20.0f * std::log10(compEnv_ / threshLin);
                const float redDb = overDb * (1.0f - 1.0f / ratio);
                gain = fastExp2f(-redDb * 0.16609640474f);
            }
            const float wetGain = gain * makeup;

            chL[i] = inL * (1.0f - mix) + inL * wetGain * mix;
            if (chR != nullptr)
                chR[i] = inR * (1.0f - mix) + inR * wetGain * mix;
        }
    }

    double sr_ = 48000.0;

    // Distortion
    float distLpL_ = 0.0f, distLpR_ = 0.0f;

    // Chorus
    std::vector<float> chorusBufL_, chorusBufR_;
    int chorusLen_ = 0, chorusWrite_ = 0;
    double chorusPhase_ = 0.0;

    // Phaser
    double phaserPhase_ = 0.0;
    float phaserFbL_ = 0.0f, phaserFbR_ = 0.0f;
    std::array<float, 4> phaserApL_{}, phaserApR_{};

    // Delay
    std::vector<float> delayBufL_, delayBufR_;
    int delayLen_ = 0, delayWrite_ = 0;
    float delayLpL_ = 0.0f, delayLpR_ = 0.0f;

    // Reverb
    std::array<std::vector<float>, 4> revCombL_{}, revCombR_{};
    std::array<int, 4> revCombPosL_{}, revCombPosR_{};
    std::array<float, 4> revCombLpL_{}, revCombLpR_{};
    std::array<std::vector<float>, 2> revApL_{}, revApR_{};
    std::array<int, 2> revApPosL_{}, revApPosR_{};

    // EQ
    std::array<Biquad, 3> eqL_{}, eqR_{};
    float lastEqLow_ = -999.0f, lastEqMid_ = -999.0f, lastEqHigh_ = -999.0f;

    // Compressor
    float compEnv_ = 0.0f;
};

} // namespace solen
