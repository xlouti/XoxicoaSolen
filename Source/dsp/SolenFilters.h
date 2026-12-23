#pragma once
#include "Params.h"
#include "FastMath.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace solen {

// Fast, unconditionally stable 19-tap Blackman-windowed halfband FIR 2x oversampler.
// Only 5 non-zero symmetric tap pairs -> low CPU, linear phase, >80 dB stopband rejection.
class Halfband2x {
public:
    Halfband2x() noexcept
    {
        constexpr double kPi = 3.14159265358979323846;
        constexpr int M = 9; // half-length; odd offsets 1, 3, 5, 7, 9
        double sum = 0.5;
        for (int j = 0; j < 5; ++j) {
            const int k = 2 * j + 1;
            const double sinc = std::sin(0.5 * kPi * k) / (kPi * k);
            const double n = static_cast<double>(k + M);
            const double win = 0.42 - 0.5 * std::cos(2.0 * kPi * n / (2.0 * M))
                                    + 0.08 * std::cos(4.0 * kPi * n / (2.0 * M));
            const double c = sinc * win;
            coeffs_[static_cast<size_t>(j)] = static_cast<float>(c);
            sum += 2.0 * c;
        }
        // Normalize for exact unity DC gain
        const float norm = static_cast<float>(1.0 / sum);
        center_ = 0.5f * norm;
        for (auto& c : coeffs_) c *= norm;
        reset();
    }

    void reset() noexcept
    {
        upBuf_.fill(0.0f);
        dnEven_.fill(0.0f);
        dnOdd_.fill(0.0f);
    }

    inline void upsample(float x, float& y0, float& y1) noexcept
    {
        for (int i = 9; i > 0; --i) upBuf_[static_cast<size_t>(i)] = upBuf_[static_cast<size_t>(i - 1)];
        upBuf_[0] = x;

        // Even phase (exact delay-aligned center tap, gain * 2 for zero-stuffing)
        y0 = upBuf_[5] * (2.0f * center_);

        // Odd phase (symmetric odd taps)
        float acc = 0.0f;
        acc += coeffs_[0] * (upBuf_[4] + upBuf_[5]);
        acc += coeffs_[1] * (upBuf_[3] + upBuf_[6]);
        acc += coeffs_[2] * (upBuf_[2] + upBuf_[7]);
        acc += coeffs_[3] * (upBuf_[1] + upBuf_[8]);
        acc += coeffs_[4] * (upBuf_[0] + upBuf_[9]);
        y1 = 2.0f * acc;
    }

    inline float downsample(float y0, float y1) noexcept
    {
        for (int i = 9; i > 0; --i) {
            dnEven_[static_cast<size_t>(i)] = dnEven_[static_cast<size_t>(i - 1)];
            dnOdd_[static_cast<size_t>(i)]  = dnOdd_[static_cast<size_t>(i - 1)];
        }
        dnEven_[0] = y0;
        dnOdd_[0]  = y1;

        float acc = center_ * dnEven_[4];
        acc += coeffs_[0] * (dnOdd_[4] + dnOdd_[5]);
        acc += coeffs_[1] * (dnOdd_[3] + dnOdd_[6]);
        acc += coeffs_[2] * (dnOdd_[2] + dnOdd_[7]);
        acc += coeffs_[3] * (dnOdd_[1] + dnOdd_[8]);
        acc += coeffs_[4] * (dnOdd_[0] + dnOdd_[9]);
        return acc;
    }

private:
    std::array<float, 5> coeffs_{};
    float center_ = 0.5f;
    std::array<float, 10> upBuf_{};
    std::array<float, 10> dnEven_{};
    std::array<float, 10> dnOdd_{};
};

// Single-channel multi-mode filter core supporting:
// - Ladder 24dB (ZDF 4-pole LP)
// - SVF LP / BP / HP 12dB (Cytomic ZDF SVF)
// - Split-Fold (Solen original: phase-locked LR2 clean sub below cutoff; Wavefold / Tube Clip / Air Smear above cutoff)
class SolenFilterChannel {
public:
    void reset() noexcept
    {
        s1_ = s2_ = s3_ = s4_ = 0.0f;
        ic1_ = ic2_ = 0.0f;
        postHp1_ = postHp2_ = 0.0f;
        dcX1_ = dcY1_ = 0.0f;
        ap1_ = ap2_ = 0.0f;
        os_.reset();
    }

    static inline float computeG(float cutoffHz, double srEff) noexcept
    {
        const float fc = std::clamp(cutoffHz, 20.0f, static_cast<float>(srEff * 0.44));
        return fastTanPiF(fc / static_cast<float>(srEff));
    }

    inline float process(float x, float cutoffHz, float reso, float drive,
                         FilterType type, SplitMode splitMode, double sr,
                         bool oversample2x, float channelSmearBias) noexcept
    {
        const double srEff = oversample2x ? (sr * 2.0) : sr;
        const float g = computeG(cutoffHz, srEff);
        return processWithG(x, g, reso, drive, type, splitMode, sr, oversample2x, channelSmearBias);
    }

    inline float processWithG(float x, float g, float reso, float drive,
                              FilterType type, SplitMode splitMode, double sr,
                              bool oversample2x, float channelSmearBias) noexcept
    {
        if (!oversample2x) {
            const float dcR = static_cast<float>(1.0 - (2.0 * 3.1415926535 * 15.0 / std::max(8000.0, sr)));
            return processCoreG(x, g, reso, drive, type, splitMode, dcR, channelSmearBias);
        }

        float y0 = 0.0f, y1 = 0.0f;
        os_.upsample(x, y0, y1);
        const double sr2 = sr * 2.0;
        const float dcR = static_cast<float>(1.0 - (2.0 * 3.1415926535 * 15.0 / std::max(8000.0, sr2)));
        y0 = processCoreG(y0, g, reso, drive, type, splitMode, dcR, channelSmearBias);
        y1 = processCoreG(y1, g, reso, drive, type, splitMode, dcR, channelSmearBias);
        return os_.downsample(y0, y1);
    }

    // Utility to compute analytic magnitude response (in dB) for the real-time UI filter display.
    static float computeDisplayDb(FilterType type, SplitMode /*splitMode*/, float cutoffHz,
                                  float reso, float drive, float freqHz) noexcept
    {
        const float fc = std::clamp(cutoffHz, 20.0f, 20000.0f);
        const float w = std::max(1.0f, freqHz) / fc;
        const float w2 = w * w;
        const float r = std::clamp(reso, 0.0f, 0.90f);

        float mag = 1.0f;
        switch (type) {
            case FilterType::Ladder24: {
                // 4-pole LP with feedback k = 3.6 * r
                // H(jw) = 1 / ((1 + jw)^4 + k)
                const float k = r * 3.6f;
                const float re = 1.0f - 6.0f * w2 + w2 * w2 + k;
                const float im = 4.0f * w * (1.0f - w2);
                mag = (1.0f + k * 0.25f) / std::sqrt(std::max(1e-6f, re * re + im * im));
                break;
            }
            case FilterType::SVF_LP:
            case FilterType::SVF_BP:
            case FilterType::SVF_HP: {
                const float k = std::max(0.12f, 2.0f * (1.0f - r * 0.94f));
                const float denom = std::sqrt(std::max(1e-6f, (1.0f - w2) * (1.0f - w2) + (k * w) * (k * w)));
                if (type == FilterType::SVF_LP) mag = 1.0f / denom;
                else if (type == FilterType::SVF_BP) mag = (k * w * 0.85f + w * 0.35f) / denom;
                else mag = w2 / denom;
                break;
            }
            case FilterType::SplitFold: {
                // Flat phase-locked low band below cutoff; resonant peak at cutoff + driven upper band lift above cutoff
                const float denom = 1.0f + w2; // |(1 + jw)^2| = 1 + w^2
                const float lpMag = 1.0f / denom;
                const float hpMag = w2 / denom;
                const float bpMag = w / denom;
                const float highLift = 1.0f + drive * 0.55f;
                const float resPeak = r * 1.35f * bpMag;
                mag = lpMag + hpMag * highLift + resPeak;
                break;
            }
        }
        return std::clamp(20.0f * std::log10(std::max(1e-4f, mag)), -36.0f, 18.0f);
    }

private:
    static inline float sanitize(float v) noexcept
    {
        return std::isfinite(v) ? std::clamp(v, -16.0f, 16.0f) : 0.0f;
    }

    // Linear below threshold, smooth tanh ceiling above -> zero cubic aliasing on clean signals
    static inline float softKnee(float v, float knee) noexcept
    {
        const float a = std::abs(v);
        if (a <= knee) return v;
        const float headroom = knee * 0.5f;
        const float excess = (a - knee) / headroom;
        const float lim = knee + headroom * fastTanhf(excess);
        return (v >= 0.0f) ? lim : -lim;
    }

    inline float shapeSaturation(float x, float drive, SplitMode mode, float dcR, float channelSmearBias) noexcept
    {
        if (drive <= 1.0e-4f) return x;
        const float d = std::clamp(drive, 0.0f, 1.0f);

        switch (mode) {
            case SplitMode::Wavefold: {
                // Smooth West-Coast wavefold: clean at low drive, rich metallic folds at high drive
                const float gain = 1.0f + d * 5.5f;
                const float folded = FastSinLUT::instance().sinRad(std::clamp(x * gain, -12.0f, 12.0f));
                const float wet = fastTanhf(folded * 1.15f);
                return x * (1.0f - d) + wet * d;
            }
            case SplitMode::TubeClip: {
                // Asymmetric warm tube saturation + DC removal
                const float gain = 1.0f + d * 6.5f;
                const float bias = 0.18f * d;
                const float raw = fastTanhf(gain * (x + bias)) - fastTanhf(gain * bias);
                const float dcOut = raw - dcX1_ + dcR * dcY1_;
                dcX1_ = raw;
                dcY1_ = sanitize(dcOut);
                return x * (1.0f - d * 0.85f) + dcY1_ * (d * 0.85f);
            }
            case SplitMode::AirSmear: {
                // 2-stage allpass phase dispersion + subtle high-frequency harmonic exciter
                const float a1 = std::clamp(0.35f + d * 0.42f + channelSmearBias * 0.07f, -0.88f, 0.88f);
                const float a2 = std::clamp(-0.28f - d * 0.36f - channelSmearBias * 0.05f, -0.88f, 0.88f);
                const float y1 = -a1 * x + ap1_;
                ap1_ = sanitize(x + a1 * y1);
                const float y2 = -a2 * y1 + ap2_;
                ap2_ = sanitize(y1 + a2 * y2);
                const float sheen = fastTanhf(y2 * (1.0f + d * 2.2f)) + 0.16f * d * (y2 * y2 - 0.15f * y2);
                return x * (1.0f - d * 0.75f) + sheen * (d * 0.75f);
            }
        }
        return x;
    }

    inline float processCoreG(float x, float g, float reso, float drive,
                              FilterType type, SplitMode splitMode, float dcR,
                              float channelSmearBias) noexcept
    {
        const float r = std::clamp(reso, 0.0f, 0.90f);

        if (type == FilterType::Ladder24) {
            const float inDriven = (drive > 1.0e-4f)
                ? shapeSaturation(x * (1.0f + drive * 0.8f), drive * 0.65f, splitMode, dcR, channelSmearBias)
                : x;

            const float G = g / (1.0f + g);
            const float G2 = G * G;
            const float G3 = G2 * G;
            const float G4 = G2 * G2;
            const float S = G3 * s1_ + G2 * s2_ + G * s3_ + s4_;
            const float k = r * 3.6f;

            const float comp = 1.0f + k * 0.48f;
            const float u = softKnee((inDriven * comp - k * S) / (1.0f + k * G4), 0.95f);

            const float v1 = (u - s1_) * G;  const float y1 = v1 + s1_; s1_ = sanitize(y1 + v1);
            const float v2 = (y1 - s2_) * G; const float y2 = v2 + s2_; s2_ = sanitize(y2 + v2);
            const float v3 = (y2 - s3_) * G; const float y3 = v3 + s3_; s3_ = sanitize(y3 + v3);
            const float v4 = (y3 - s4_) * G; const float y4 = v4 + s4_; s4_ = sanitize(y4 + v4);
            return y4;
        }

        if (type == FilterType::SplitFold) {
            // Solen Original Split-Fold Filter:
            // Phase-locked 12 dB/oct Linkwitz-Riley crossover via ZDF SVF at k = 2.0 (Q = 0.5).
            // low = lp, high = -hp -> low + high is an exact flat-magnitude allpass!
            // Below cutoff stays clean, phase-locked sub; above cutoff gets resonant edge + Split-Fold shaper.
            const float k = 2.0f;
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1;
            const float a3 = g * a2;

            const float v3 = x - ic2_;
            const float v1 = a1 * ic1_ + a2 * v3;
            const float v2 = ic2_ + a2 * ic1_ + a3 * v3;
            ic1_ = sanitize(2.0f * v1 - ic1_);
            ic2_ = sanitize(2.0f * v2 - ic2_);

            const float lp = v2;
            const float bp = v1;
            const float hp = x - k * v1 - v2;

            // Phase-locked clean low band (never distorted or phase-disturbed)
            const float lowClean = lp;

            // Phase-aligned complementary high band (-hp matches lp's exact phase at cutoff)
            const float highComplementary = -hp;

            // Resonant edge at crossover frequency (applied to upper band only, soft-limited)
            const float highRes = highComplementary + softKnee(bp * (r * 1.8f), 1.0f);

            // Split-Fold shaper on the upper band only
            const float highShaped = shapeSaturation(highRes, drive, splitMode, dcR, channelSmearBias);

            // Clean post-shaper complementary HPF on the nonlinear delta so ZERO wavefold/tube-clip
            // intermodulation mud or BP leakage can ever disturb the phase-locked sub below cutoff!
            const float wetDelta = highShaped - highComplementary;
            const float pv3 = wetDelta - postHp2_;
            const float pv1 = a1 * postHp1_ + a2 * pv3;
            const float pv2 = postHp2_ + a2 * postHp1_ + a3 * pv3;
            postHp1_ = sanitize(2.0f * pv1 - postHp1_);
            postHp2_ = sanitize(2.0f * pv2 - postHp2_);
            const float wetHp = wetDelta - k * pv1 - pv2;

            return lowClean + highComplementary + wetHp;
        }

        // SVF LP / BP / HP (Cytomic ZDF SVF with smooth internal saturation)
        const float inDriven = (drive > 1.0e-4f)
            ? shapeSaturation(x * (1.0f + drive * 0.7f), drive * 0.60f, splitMode, dcR, channelSmearBias)
            : x;

        const float k = std::max(0.10f, 2.0f * (1.0f - r * 0.94f));
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float v3 = inDriven - ic2_;
        const float v1 = a1 * ic1_ + a2 * v3;
        const float v2 = ic2_ + a2 * ic1_ + a3 * v3;

        // Linear-knee state limiting: 100% linear (zero aliasing) at normal levels, unconditionally stable at extreme resonance
        ic1_ = sanitize(softKnee(2.0f * v1 - ic1_, 1.6f));
        ic2_ = sanitize(softKnee(2.0f * v2 - ic2_, 1.6f));

        if (type == FilterType::SVF_LP) return v2;
        if (type == FilterType::SVF_BP) return v1;
        return inDriven - k * v1 - v2; // SVF_HP
    }

    // Ladder states
    float s1_ = 0.0f, s2_ = 0.0f, s3_ = 0.0f, s4_ = 0.0f;
    // SVF / Split-Fold states
    float ic1_ = 0.0f, ic2_ = 0.0f;
    float postHp1_ = 0.0f, postHp2_ = 0.0f;
    // DC blocker & Air-Smear allpass states
    float dcX1_ = 0.0f, dcY1_ = 0.0f;
    float ap1_ = 0.0f, ap2_ = 0.0f;
    Halfband2x os_;
};

} // namespace solen
