#pragma once
#include "../Params.h"
#include "../State.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace solen {

// Fast, deterministic SplitMix64 PRNG for offline sound & wavetable generation.
class GenRng {
public:
    explicit GenRng(uint64_t seed) noexcept : state_(seed != 0 ? seed : 0x9E3779B97F4A7C15ULL) {}

    uint64_t nextU64() noexcept
    {
        uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    float nextFloat() noexcept
    {
        return static_cast<float>((nextU64() >> 40) & 0xFFFFFFULL) / static_cast<float>(0x1000000ULL);
    }

    float range(float lo, float hi) noexcept { return lo + (hi - lo) * nextFloat(); }
    int rangeInt(int lo, int hi) noexcept
    {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(nextU64() % static_cast<uint64_t>(hi - lo + 1));
    }
    bool chance(float p) noexcept { return nextFloat() < p; }

private:
    uint64_t state_;
};

class WavetableGenerator {
public:
    static constexpr int kFrames = 8;
    static constexpr int kFrameSize = 512;

    static void normalizeAndAlignFrame(float* frame, int n) noexcept
    {
        // Remove DC offset
        double mean = 0.0;
        for (int i = 0; i < n; ++i) mean += frame[i];
        mean /= static_cast<double>(n);
        for (int i = 0; i < n; ++i) frame[i] = static_cast<float>(frame[i] - mean);

        // Phase-align fundamental to sin(2*pi*i/n) so morphing WT Pos never phase-cancels
        constexpr double kTwoPi = 6.28318530717958647692;
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i) {
            const double ph = kTwoPi * static_cast<double>(i) / static_cast<double>(n);
            re += frame[i] * std::cos(ph);
            im += frame[i] * std::sin(ph);
        }
        if (re * re + im * im > 1.0e-9) {
            // Shift so fundamental is positive sine
            const double curPhase = std::atan2(re, im); // sin(ph + curPhase)
            int shift = static_cast<int>(std::round((curPhase / kTwoPi) * static_cast<double>(n)));
            shift = ((shift % n) + n) % n;
            if (shift != 0) {
                std::array<float, kFrameSize> tmp{};
                for (int i = 0; i < n; ++i)
                    tmp[static_cast<size_t>(i)] = frame[(i + shift) % n];
                std::copy(tmp.begin(), tmp.begin() + n, frame);
            }
        }

        // Peak normalize to 0.98
        float peak = 1.0e-6f;
        for (int i = 0; i < n; ++i)
            peak = std::max(peak, std::abs(frame[i]));
        const float scale = 0.98f / peak;
        for (int i = 0; i < n; ++i)
            frame[i] *= scale;
    }

    static EmbeddedWavetable generate(SoundType type, SoundMood mood,
                                      float brightness, float complexity, float weirdness,
                                      uint64_t seed)
    {
        GenRng rng(seed ^ 0x575447454E0001ULL);
        EmbeddedWavetable wt;
        wt.slot = 0;
        wt.frameCount = kFrames;
        wt.frameSize = kFrameSize;
        wt.samples.resize(static_cast<size_t>(kFrames * kFrameSize), 0.0f);

        const float bri = std::clamp(brightness, 0.0f, 1.0f);
        const float cmp = std::clamp(complexity, 0.0f, 1.0f);
        const float wrd = std::clamp(weirdness, 0.0f, 1.0f);

        // Choose synthesis family tailored to type & mood
        int family = 0; // 0=Spectral, 1=FM, 2=Wavefold, 3=Formant, 4=Sync
        switch (type) {
            case SoundType::S808:
                family = rng.chance(0.55f) ? 0 : 2;
                break;
            case SoundType::Bass:
                family = (mood == SoundMood::Rage || mood == SoundMood::Gritty)
                       ? (rng.chance(0.5f) ? 2 : 4)
                       : (rng.chance(0.5f) ? 0 : 1);
                break;
            case SoundType::Lead:
                family = (mood == SoundMood::Rage || mood == SoundMood::Gritty)
                       ? (rng.chance(0.5f) ? 2 : 4)
                       : (rng.chance(0.5f) ? 3 : 1);
                break;
            case SoundType::Pad:
                family = rng.chance(0.6f) ? 3 : 0;
                break;
            case SoundType::Pluck:
                family = rng.chance(0.5f) ? 4 : 1;
                break;
            case SoundType::Keys:
                family = rng.chance(0.55f) ? 0 : 1;
                break;
            case SoundType::Bell:
                family = 1;
                break;
            case SoundType::Texture:
                family = rng.chance(0.55f) ? 3 : (rng.chance(0.5f) ? 1 : 2);
                break;
            case SoundType::FX:
                family = rng.rangeInt(1, 4);
                break;
        }

        static constexpr const char* kFamilyNames[5] = {
            "Harmonic", "CrystalFM", "FoldGrit", "Formant", "SyncEdge"
        };
        wt.name = juce::String(soundTypeName(type)) + " " + kFamilyNames[family] + " "
                + juce::String::toHexString(static_cast<int>(seed & 0xFFFF)).toUpperCase();

        constexpr double kTwoPi = 6.28318530717958647692;

        // Pre-pick deterministic parameters for smooth morphing across frames 0..7
        const double oddWeight   = rng.range(0.35f, 1.0f);
        const double evenWeight  = (type == SoundType::S808) ? rng.range(0.15f, 0.55f) : rng.range(0.15f, 0.95f);
        const double rolloffBase = 1.65 - 0.80 * bri + (type == SoundType::S808 ? 0.55 : 0.0);
        const double fmRatio1    = (type == SoundType::Bell)
                                 ? static_cast<double>(rng.rangeInt(2, 5)) + (wrd > 0.35f ? rng.range(0.0f, 0.04f) : 0.0)
                                 : static_cast<double>(rng.rangeInt(1, 4));
        const double fmRatio2    = static_cast<double>(rng.rangeInt(2, 7));
        const double fmIdxStart  = rng.range(0.15f, 0.8f);
        const double fmIdxEnd    = fmIdxStart + rng.range(1.2f, 3.8f) * (0.4f + 0.6f * bri + 0.3f * cmp);
        const double foldStart   = rng.range(1.0f, 1.6f);
        const double foldEnd     = foldStart + rng.range(1.5f, 4.8f) * (0.4f + 0.6f * bri + 0.3f * wrd);
        const double formAStart  = rng.range(2.0f, 6.0f);
        const double formAEnd    = formAStart + rng.range(4.0f, 16.0f) * (0.4f + 0.6f * bri);
        const double formBStart  = rng.range(6.0f, 14.0f);
        const double formBEnd    = formBStart + rng.range(6.0f, 20.0f) * (0.3f + 0.7f * cmp);
        const double syncStart   = rng.range(1.0f, 1.8f);
        const double syncEnd     = syncStart + rng.range(2.0f, 7.5f) * (0.4f + 0.6f * bri);
        const double asymBias    = rng.range(-0.25f, 0.25f) * (0.3f + 0.7f * wrd);

        // Randomize harmonic phase offsets slightly for rich timbral variety
        std::array<double, 48> harmPhase{};
        for (size_t k = 0; k < harmPhase.size(); ++k)
            harmPhase[k] = (k == 0) ? 0.0 : rng.range(0.0f, static_cast<float>(kTwoPi)) * (0.2f + 0.6f * cmp);

        for (int f = 0; f < kFrames; ++f) {
            const double t = static_cast<double>(f) / static_cast<double>(kFrames - 1);
            float* dst = wt.samples.data() + static_cast<size_t>(f * kFrameSize);

            if (family == 0) {
                // Spectral Harmonic Sculpting
                const int maxH = std::clamp(static_cast<int>(10 + 36 * (0.3f + 0.7f * bri + 0.3f * cmp)), 8, 46);
                const double slope = std::max(0.55, rolloffBase - 0.45 * t);
                const double peakK = 2.0 + t * (4.0 + 14.0 * cmp);
                for (int i = 0; i < kFrameSize; ++i) {
                    const double ph = kTwoPi * static_cast<double>(i) / static_cast<double>(kFrameSize);
                    double s = std::sin(ph); // strong fundamental
                    for (int k = 2; k <= maxH; ++k) {
                        const double parity = (k % 2 == 1) ? oddWeight : evenWeight;
                        const double baseAmp = parity / std::pow(static_cast<double>(k), slope);
                        const double resPeak = (0.35 * cmp) * std::exp(-0.5 * std::pow((k - peakK) / 2.2, 2.0));
                        const double amp = baseAmp * (1.0 + resPeak * 2.5);
                        s += amp * std::sin(k * ph + harmPhase[static_cast<size_t>(k - 1)] * t);
                    }
                    dst[i] = static_cast<float>(s);
                }
            } else if (family == 1) {
                // Crystal FM Morphing
                const double idx1 = fmIdxStart + (fmIdxEnd - fmIdxStart) * t;
                const double idx2 = (0.25 + 0.65 * cmp) * idx1 * 0.45;
                for (int i = 0; i < kFrameSize; ++i) {
                    const double ph = kTwoPi * static_cast<double>(i) / static_cast<double>(kFrameSize);
                    const double m2 = idx2 * std::sin(fmRatio2 * ph + 0.4 * t);
                    const double m1 = idx1 * std::sin(fmRatio1 * ph + m2 * 0.5);
                    // Preserve clean fundamental weight so tuning stays rock solid
                    const double carrier = std::sin(ph + m1);
                    const double fund = (type == SoundType::Bell ? 0.35 : 0.55) * std::sin(ph);
                    dst[i] = static_cast<float>(fund + 0.75 * carrier);
                }
            } else if (family == 2) {
                // Wavefold / Asymmetric Saturation Morph
                const double fold = foldStart + (foldEnd - foldStart) * t;
                for (int i = 0; i < kFrameSize; ++i) {
                    const double ph = kTwoPi * static_cast<double>(i) / static_cast<double>(kFrameSize);
                    const double base = std::sin(ph)
                                      + 0.28 * evenWeight * std::sin(2.0 * ph)
                                      + 0.18 * oddWeight * std::sin(3.0 * ph)
                                      + asymBias * t;
                    const double folded = std::sin(fold * base);
                    const double sat = std::tanh(fold * 0.85 * base);
                    const double mix = (type == SoundType::S808) ? 0.35 : (0.55 + 0.35 * wrd);
                    dst[i] = static_cast<float>(0.45 * std::sin(ph) + (1.0 - mix) * sat + mix * folded);
                }
            } else if (family == 3) {
                // Formant / Vowel Spectral Sweep
                const double cA = formAStart + (formAEnd - formAStart) * t;
                const double cB = formBStart + (formBEnd - formBStart) * t;
                const double bw = 1.8 + 2.2 * (1.0 - wrd * 0.5);
                for (int i = 0; i < kFrameSize; ++i) {
                    const double ph = kTwoPi * static_cast<double>(i) / static_cast<double>(kFrameSize);
                    double s = 0.85 * std::sin(ph);
                    for (int k = 2; k <= 36; ++k) {
                        const double fA = std::exp(-0.5 * std::pow((k - cA) / bw, 2.0));
                        const double fB = 0.65 * std::exp(-0.5 * std::pow((k - cB) / (bw * 1.3), 2.0));
                        const double floorH = 0.18 / std::pow(static_cast<double>(k), 1.35);
                        const double amp = floorH + (0.65 * fA + 0.45 * fB) / std::sqrt(static_cast<double>(k));
                        s += amp * std::sin(k * ph + harmPhase[static_cast<size_t>(k - 1)] * 0.5);
                    }
                    dst[i] = static_cast<float>(s);
                }
            } else {
                // Virtual Hard-Sync Edge Sweep
                const double ratio = syncStart + (syncEnd - syncStart) * t;
                for (int i = 0; i < kFrameSize; ++i) {
                    const double u = static_cast<double>(i) / static_cast<double>(kFrameSize);
                    // Windowed sync pulse avoids discontinuity aliasing while keeping iconic sync bite
                    const double win = std::sin(3.14159265358979323846 * u);
                    const double syncPh = kTwoPi * std::fmod(u * ratio, 1.0);
                    const double s = 0.45 * std::sin(kTwoPi * u) + 0.75 * win * std::sin(syncPh);
                    dst[i] = static_cast<float>(s);
                }
            }

            normalizeAndAlignFrame(dst, kFrameSize);
        }

        return wt;
    }

    static EmbeddedWavetable mutate(const EmbeddedWavetable& base, float amount, uint64_t seed)
    {
        if (base.frameCount != kFrames || base.frameSize != kFrameSize ||
            static_cast<int>(base.samples.size()) < kFrames * kFrameSize)
            return generate(SoundType::Lead, SoundMood::Rage, 0.6f, 0.5f, 0.3f, seed);

        GenRng rng(seed ^ 0x4D5554415445ULL);
        EmbeddedWavetable out = base;
        out.name = base.name.upToFirstOccurrenceOf(" M", false, false) + " M"
                 + juce::String::toHexString(static_cast<int>(seed & 0xFFF)).toUpperCase();

        const float amt = std::clamp(amount, 0.05f, 0.65f);
        constexpr double kTwoPi = 6.28318530717958647692;
        const int h1 = rng.rangeInt(2, 6);
        const int h2 = rng.rangeInt(3, 11);
        const float w1 = rng.range(-0.45f, 0.45f) * amt;
        const float w2 = rng.range(-0.30f, 0.30f) * amt;
        const float foldAmt = 1.0f + rng.range(0.0f, 1.6f) * amt;

        for (int f = 0; f < kFrames; ++f) {
            const float t = static_cast<float>(f) / static_cast<float>(kFrames - 1);
            float* dst = out.samples.data() + static_cast<size_t>(f * kFrameSize);
            for (int i = 0; i < kFrameSize; ++i) {
                const double ph = kTwoPi * static_cast<double>(i) / static_cast<double>(kFrameSize);
                float v = dst[i];
                v = std::tanh(v * foldAmt) + w1 * (0.4f + 0.6f * t) * static_cast<float>(std::sin(h1 * ph))
                  + w2 * t * static_cast<float>(std::sin(h2 * ph));
                dst[i] = v;
            }
            normalizeAndAlignFrame(dst, kFrameSize);
        }
        return out;
    }

    static EmbeddedWavetable breed(const EmbeddedWavetable& a, const EmbeddedWavetable& b,
                                   float blend, uint64_t seed)
    {
        if (a.frameCount != kFrames || a.frameSize != kFrameSize ||
            b.frameCount != kFrames || b.frameSize != kFrameSize)
            return generate(SoundType::Lead, SoundMood::Pluggnb, 0.55f, 0.55f, 0.25f, seed);

        GenRng rng(seed ^ 0x4252454544ULL);
        EmbeddedWavetable out;
        out.slot = 0;
        out.frameCount = kFrames;
        out.frameSize = kFrameSize;
        out.samples.resize(static_cast<size_t>(kFrames * kFrameSize), 0.0f);
        out.name = "Hybrid " + juce::String::toHexString(static_cast<int>(seed & 0xFFFF)).toUpperCase();

        const float baseBlend = std::clamp(blend, 0.2f, 0.8f);
        const float tilt = rng.range(-0.22f, 0.22f);

        for (int f = 0; f < kFrames; ++f) {
            const float t = static_cast<float>(f) / static_cast<float>(kFrames - 1);
            const float wB = std::clamp(baseBlend + tilt * (t - 0.5f), 0.1f, 0.9f);
            const float wA = 1.0f - wB;
            const float* sA = a.samples.data() + static_cast<size_t>(f * kFrameSize);
            const float* sB = b.samples.data() + static_cast<size_t>(f * kFrameSize);
            float* dst = out.samples.data() + static_cast<size_t>(f * kFrameSize);
            for (int i = 0; i < kFrameSize; ++i)
                dst[i] = sA[i] * wA + sB[i] * wB;
            normalizeAndAlignFrame(dst, kFrameSize);
        }
        return out;
    }
};

} // namespace solen
