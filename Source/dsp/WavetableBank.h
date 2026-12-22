#pragma once
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
#include "../State.h"

namespace solen {

class WavetableBank {
public:
    static constexpr int kFftOrder      = 12;
    static constexpr int kTableSize     = 1 << kFftOrder; // 4096
    static constexpr int kTableStride   = kTableSize + 4; // [-1, 0..2047, 2048, 2049, 2050]
    static constexpr int kMipLevels     = 19;
    static constexpr int kNumTables     = 8;
    static constexpr int kFramesPerWt   = 8;

    static constexpr std::array<int, kMipLevels> kMipMaxHarmonics = {
        512, 384, 288, 216, 162, 121, 91, 68, 51, 38, 28, 21, 16, 12, 9, 6, 4, 2, 1
    };

    struct FrameMipmaps {
        // Contiguous storage: kMipLevels * kTableStride floats
        std::vector<float> data;

        const float* mipPtr(int level) const noexcept
        {
            return data.data() + static_cast<size_t>(level) * kTableStride;
        }
    };

    static const WavetableBank& instance()
    {
        static const WavetableBank bank;
        return bank;
    }

    // Build a single frame's complete band-limited mipmap pyramid from complex harmonic coefficients (1..512).
    static FrameMipmaps buildFrameFromHarmonics(const std::array<std::complex<float>, 513>& harm,
                                                juce::dsp::FFT& fft)
    {
        FrameMipmaps fm;
        fm.data.resize(static_cast<size_t>(kMipLevels) * kTableStride, 0.0f);

        std::vector<std::complex<float>> spec(kTableSize);
        std::vector<std::complex<float>> time(kTableSize);

        // Compute normalization peak from the full-bandwidth (level 0) waveform so all mipmaps match level smoothly
        float normScale = 1.0f;
        for (int m = 0; m < kMipLevels; ++m) {
            std::fill(spec.begin(), spec.end(), std::complex<float>{ 0.0f, 0.0f });
            const int maxH = kMipMaxHarmonics[static_cast<size_t>(m)];
            for (int k = 1; k <= maxH; ++k) {
                spec[static_cast<size_t>(k)] = harm[static_cast<size_t>(k)];
                spec[static_cast<size_t>(kTableSize - k)] = std::conj(harm[static_cast<size_t>(k)]);
            }

            fft.perform(spec.data(), time.data(), true);

            if (m == 0) {
                float peak = 1e-6f;
                for (int i = 0; i < kTableSize; ++i)
                    peak = std::max(peak, std::abs(time[static_cast<size_t>(i)].real()));
                normScale = 1.0f / peak;
            }

            float* dst = fm.data.data() + static_cast<size_t>(m) * kTableStride;
            for (int i = 0; i < kTableSize; ++i)
                dst[i + 1] = time[static_cast<size_t>(i)].real() * normScale;

            // Guard samples for branchless 4-point cubic interpolation
            dst[0]              = dst[kTableSize];
            dst[kTableSize + 1] = dst[1];
            dst[kTableSize + 2] = dst[2];
            dst[kTableSize + 3] = dst[3];
        }
        return fm;
    }

    // Build a frame from a raw time-domain single cycle (length N), removing DC and band-limiting cleanly.
    static FrameMipmaps buildFrameFromTimeDomain(const std::vector<float>& rawCycle, juce::dsp::FFT& fft)
    {
        std::vector<std::complex<float>> time(kTableSize);
        std::vector<std::complex<float>> spec(kTableSize);

        const int srcN = static_cast<int>(rawCycle.size());
        double mean = 0.0;
        for (int i = 0; i < kTableSize; ++i) {
            const double srcPos = (static_cast<double>(i) / kTableSize) * srcN;
            const int i0 = static_cast<int>(srcPos) % srcN;
            const int i1 = (i0 + 1) % srcN;
            const float f = static_cast<float>(srcPos - std::floor(srcPos));
            const float v = rawCycle[static_cast<size_t>(i0)] * (1.0f - f) + rawCycle[static_cast<size_t>(i1)] * f;
            time[static_cast<size_t>(i)] = { v, 0.0f };
            mean += v;
        }
        mean /= kTableSize;
        for (int i = 0; i < kTableSize; ++i)
            time[static_cast<size_t>(i)] = { static_cast<float>(time[static_cast<size_t>(i)].real() - mean), 0.0f };

        fft.perform(time.data(), spec.data(), false);

        std::array<std::complex<float>, 513> harm{};
        for (int k = 1; k <= 512; ++k)
            harm[static_cast<size_t>(k)] = spec[static_cast<size_t>(k)];

        return buildFrameFromHarmonics(harm, fft);
    }

    // 4-point Catmull-Rom cubic lookup on a single mipmap level.
    static inline float lookupCubic(const float* mipData, double phase) noexcept
    {
        const double pos = phase * static_cast<double>(kTableSize);
        const int idx = static_cast<int>(pos) & (kTableSize - 1);
        const float f = static_cast<float>(pos - std::floor(pos));
        const float* p = mipData + 1 + idx;
        const float y0 = p[-1];
        const float y1 = p[0];
        const float y2 = p[1];
        const float y3 = p[2];

        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    // Sample a single frame with guaranteed anti-aliased mipmap selection and smooth mip crossfade.
    static inline float sampleFrame(const FrameMipmaps& fm, double phase, double dt) noexcept
    {
        // Never allow any harmonic above 0.465 * sampleRate -> guarantees zero foldover aliasing.
        const double maxSafeH = 0.465 / std::max(1.0e-7, dt);

        int m = kMipLevels - 1;
        for (int i = 0; i < kMipLevels; ++i) {
            if (static_cast<double>(kMipMaxHarmonics[static_cast<size_t>(i)]) <= maxSafeH) {
                m = i;
                break;
            }
        }

        const float s0 = lookupCubic(fm.mipPtr(m), phase);
        if (m + 1 < kMipLevels) {
            // Smoothly fade toward the next darker mipmap near the lower edge of this mip's safe band
            const double hiH = static_cast<double>(kMipMaxHarmonics[static_cast<size_t>(m)]);
            const double ratio = maxSafeH / std::max(1.0, hiH); // >= 1.0
            if (ratio < 1.18) {
                const float blend = static_cast<float>((1.18 - ratio) / 0.18);
                const float s1 = lookupCubic(fm.mipPtr(m + 1), phase);
                return s0 * (1.0f - blend) + s1 * blend;
            }
        }
        return s0;
    }

    // Sample any table (0 = Classic, 1..7 = original wavetables) with smooth wavetable position morphing.
    // waveIdx (0..3) selects the Classic base wave when tableIdx == 0, and provides spectral/harmonic tinting on tables 1..7.
    inline float sample(int tableIdx, int waveIdx, float wtPos, double phase, double dt) const noexcept
    {
        const int tIdx = std::clamp(tableIdx, 0, kNumTables - 1);
        const int wIdx = std::clamp(waveIdx, 0, 3);
        const float pos = std::clamp(wtPos, 0.0f, 1.0f);

        if (tIdx == 0) {
            // Classic mode: at wtPos == 0, exact pure band-limited Sine / Tri / Saw / Square (100% Stage 1 compatible).
            // Turning wtPos > 0 morphs smoothly from the selected classic wave through the rest of the classic set + pulse.
            if (pos <= 1.0e-5f)
                return sampleFrame(classicFrames_[static_cast<size_t>(wIdx)], phase, dt);

            const float scaled = pos * 4.0f;
            const int seg = std::min(3, static_cast<int>(scaled));
            const float frac = scaled - static_cast<float>(seg);
            const int idxA = (seg == 0) ? wIdx : ((wIdx + seg) % 5);
            const int idxB = (wIdx + seg + 1) % 5;
            const float a = sampleFrame(classicFrames_[static_cast<size_t>(idxA)], phase, dt);
            const float b = sampleFrame(classicFrames_[static_cast<size_t>(idxB)], phase, dt);
            return a * (1.0f - frac) + b * frac;
        }

        const auto& frames = tables_[static_cast<size_t>(tIdx - 1)];
        const float scaled = pos * static_cast<float>(kFramesPerWt - 1);
        const int f0 = std::min(kFramesPerWt - 2, static_cast<int>(scaled));
        const float frac = scaled - static_cast<float>(f0);

        const float s0 = sampleFrame(frames[static_cast<size_t>(f0)], phase, dt);
        const float s1 = sampleFrame(frames[static_cast<size_t>(f0 + 1)], phase, dt);
        float out = s0 * (1.0f - frac) + s1 * frac;

        // Wave selector remains genuinely audible on all wavetables as a subtle-to-clear layer blend:
        // 0 = Pure table, 1 = Warm (+Tri body), 2 = Bright (+Saw edge), 3 = Hollow (+Square odd body)
        if (wIdx > 0) {
            const float layer = sampleFrame(classicFrames_[static_cast<size_t>(wIdx)], phase, dt);
            out = out * 0.78f + layer * 0.28f;
        }
        return out;
    }

    // Fill a display buffer for the live UI wavetable scope using the exact same wavetable data.
    void fillDisplayWaveform(int tableIdx, int waveIdx, float wtPos, float* dst, int numPoints) const noexcept
    {
        if (numPoints <= 0 || dst == nullptr) return;
        const double displayDt = 1.0 / 256.0; // Shows rich harmonic detail cleanly
        for (int i = 0; i < numPoints; ++i) {
            const double ph = static_cast<double>(i) / static_cast<double>(numPoints);
            dst[i] = sample(tableIdx, waveIdx, wtPos, ph, displayDt);
        }
    }

private:
    WavetableBank()
    {
        juce::dsp::FFT fft(kFftOrder);
        constexpr double kPi = 3.14159265358979323846;

        // --- Classic Frames: 0=Sine, 1=Triangle, 2=Saw, 3=Square, 4=Narrow Pulse (20%) ---
        {
            // 0: Sine
            std::array<std::complex<float>, 513> h{};
            h[1] = { 0.0f, -1.0f };
            classicFrames_[0] = buildFrameFromHarmonics(h, fft);

            // 1: Triangle (odd harmonics (-1)^((k-1)/2) / k^2)
            h.fill({ 0.0f, 0.0f });
            for (int k = 1; k <= 512; k += 2) {
                const float sign = (((k - 1) / 2) % 2 == 0) ? 1.0f : -1.0f;
                h[static_cast<size_t>(k)] = { 0.0f, -sign / static_cast<float>(k * k) };
            }
            classicFrames_[1] = buildFrameFromHarmonics(h, fft);

            // 2: Saw (all harmonics 1/k, rising ramp 2*phase - 1 matching Stage 1 polarity)
            h.fill({ 0.0f, 0.0f });
            for (int k = 1; k <= 512; ++k) {
                h[static_cast<size_t>(k)] = { 0.0f, 1.0f / static_cast<float>(k) };
            }
            classicFrames_[2] = buildFrameFromHarmonics(h, fft);

            // 3: Square (odd harmonics 1/k)
            h.fill({ 0.0f, 0.0f });
            for (int k = 1; k <= 512; k += 2) {
                h[static_cast<size_t>(k)] = { 0.0f, -1.0f / static_cast<float>(k) };
            }
            classicFrames_[3] = buildFrameFromHarmonics(h, fft);

            // 4: Narrow Pulse (duty = 0.22)
            h.fill({ 0.0f, 0.0f });
            const double duty = 0.22;
            for (int k = 1; k <= 512; ++k) {
                const float amp = static_cast<float>(std::sin(kPi * k * duty) / (kPi * k));
                h[static_cast<size_t>(k)] = { 0.0f, -amp };
            }
            classicFrames_[4] = buildFrameFromHarmonics(h, fft);
        }

        // --- Table 1: Solen Formant (warm vocal formant sweep for pluggnb chords & leads) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            const double f1 = 2.5 + t * 5.5;
            const double f2 = 9.0 + std::sin(t * kPi) * 14.0;
            std::array<std::complex<float>, 513> h{};
            for (int k = 1; k <= 128; ++k) {
                const double base = 1.0 / std::pow(static_cast<double>(k), 0.85);
                const double g1 = std::exp(-0.5 * std::pow((k - f1) / 1.8, 2.0));
                const double g2 = std::exp(-0.5 * std::pow((k - f2) / 3.2, 2.0));
                const float amp = static_cast<float>(base * (0.25 + 1.4 * g1 + 0.9 * g2));
                h[static_cast<size_t>(k)] = { 0.0f, -amp };
            }
            tables_[0][static_cast<size_t>(f)] = buildFrameFromHarmonics(h, fft);
        }

        // --- Table 2: Rage Saw (aggressive supersaw / hyper-buzz harmonics for 150-170 BPM rage) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            std::array<std::complex<float>, 513> h{};
            for (int k = 1; k <= 256; ++k) {
                const double roll = 1.0 / std::pow(static_cast<double>(k), 0.95 - 0.35 * t);
                const double comb = 0.65 + 0.35 * std::cos(k * (0.4 + t * 1.9));
                const double buzz = (k % 3 == 0) ? (1.0 + 0.7 * t) : 1.0;
                const double ph = (k == 1) ? -kPi * 0.5 : (-kPi * 0.5 + t * 0.65 * std::sin(k * 1.31));
                const double amp = roll * comb * buzz;
                h[static_cast<size_t>(k)] = {
                    static_cast<float>(amp * std::cos(ph)),
                    static_cast<float>(amp * std::sin(ph))
                };
            }
            tables_[1][static_cast<size_t>(f)] = buildFrameFromHarmonics(h, fft);
        }

        // --- Table 3: Sub 808 (pure phase-locked sine -> tape warmth -> Spinz punch -> growl) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            std::vector<float> cycle(kTableSize);
            const double drive = 1.0 + t * t * 9.0;
            for (int i = 0; i < kTableSize; ++i) {
                const double ph = 2.0 * kPi * static_cast<double>(i) / kTableSize;
                const double s = std::sin(ph) + 0.18 * t * std::sin(2.0 * ph) + 0.12 * t * t * std::sin(3.0 * ph);
                cycle[static_cast<size_t>(i)] = static_cast<float>(std::tanh(drive * s));
            }
            tables_[2][static_cast<size_t>(f)] = buildFrameFromTimeDomain(cycle, fft);
        }

        // --- Table 4: Plugg Bell (crystalline FM-style bell overtones for pluggnb melodies) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            std::vector<float> cycle(kTableSize);
            const double modIndex = 0.25 + t * 4.2;
            const double ratio = (f < 4) ? 2.0 : 3.0;
            const double ratio2 = 5.0;
            for (int i = 0; i < kTableSize; ++i) {
                const double ph = 2.0 * kPi * static_cast<double>(i) / kTableSize;
                const double m1 = modIndex * std::sin(ratio * ph);
                const double m2 = (0.35 * t) * std::sin(ratio2 * ph);
                cycle[static_cast<size_t>(i)] = static_cast<float>(std::sin(ph + m1 + m2));
            }
            tables_[3][static_cast<size_t>(f)] = buildFrameFromTimeDomain(cycle, fft);
        }

        // --- Table 5: Hollow Glass (woody odd-harmonic core sweeping into airy upper partials) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            std::array<std::complex<float>, 513> h{};
            for (int k = 1; k <= 192; ++k) {
                double amp = 0.0;
                if (k % 2 == 1) {
                    amp = 1.0 / std::pow(static_cast<double>(k), 1.15 - 0.35 * t);
                } else if (k >= 6) {
                    amp = t * 0.45 * std::exp(-0.5 * std::pow((k - (8.0 + 18.0 * t)) / 4.5, 2.0));
                }
                h[static_cast<size_t>(k)] = { 0.0f, -static_cast<float>(amp) };
            }
            tables_[4][static_cast<size_t>(f)] = buildFrameFromHarmonics(h, fft);
        }

        // --- Table 6: Metallic Fold (wavefolded harmonic series from warm brass to sharp bite) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            std::vector<float> cycle(kTableSize);
            const double gain = 1.0 + t * 5.2;
            for (int i = 0; i < kTableSize; ++i) {
                const double ph = 2.0 * kPi * static_cast<double>(i) / kTableSize;
                const double x = std::sin(ph) + 0.25 * t * std::sin(2.0 * ph);
                cycle[static_cast<size_t>(i)] = static_cast<float>(std::sin(gain * x));
            }
            tables_[5][static_cast<size_t>(f)] = buildFrameFromTimeDomain(cycle, fft);
        }

        // --- Table 7: Digital Grit (tine-like stepped harmonic comb for plucks and synth keys) ---
        for (int f = 0; f < kFramesPerWt; ++f) {
            const double t = static_cast<double>(f) / (kFramesPerWt - 1);
            std::vector<float> cycle(kTableSize);
            const double steps = 32.0 - t * 25.0; // 32 levels down to 7 levels
            for (int i = 0; i < kTableSize; ++i) {
                const double ph = 2.0 * kPi * static_cast<double>(i) / kTableSize;
                const double base = 0.75 * std::sin(ph) + 0.25 * std::sin(3.0 * ph);
                const double q = std::round(base * steps) / steps;
                cycle[static_cast<size_t>(i)] = static_cast<float>(base * (1.0 - t * 0.75) + q * (t * 0.75));
            }
            tables_[6][static_cast<size_t>(f)] = buildFrameFromTimeDomain(cycle, fft);
        }
    }

    std::array<FrameMipmaps, 5> classicFrames_;
    std::array<std::array<FrameMipmaps, kFramesPerWt>, kNumTables - 1> tables_;
};


// Runtime band-limited custom wavetable built from an EmbeddedWavetable (generated in code and persisted in state).
struct CustomWavetable {
    static constexpr int kFrames = WavetableBank::kFramesPerWt;
    bool valid = false;
    juce::String name;
    std::array<WavetableBank::FrameMipmaps, kFrames> frames{};

    static CustomWavetable buildFromEmbedded(const EmbeddedWavetable& emb)
    {
        CustomWavetable cw;
        if (emb.frameCount <= 0 || emb.frameSize < 32 ||
            static_cast<int>(emb.samples.size()) < emb.frameCount * emb.frameSize)
            return cw;

        juce::dsp::FFT fft(WavetableBank::kFftOrder);
        cw.name = emb.name;
        std::vector<float> cycle(static_cast<size_t>(emb.frameSize));
        for (int f = 0; f < kFrames; ++f) {
            const int srcF = std::min(f, emb.frameCount - 1);
            const float* src = emb.samples.data() + static_cast<size_t>(srcF) * static_cast<size_t>(emb.frameSize);
            std::copy(src, src + emb.frameSize, cycle.begin());
            cw.frames[static_cast<size_t>(f)] = WavetableBank::buildFrameFromTimeDomain(cycle, fft);
        }
        cw.valid = true;
        return cw;
    }

    inline float sample(float wtPos, double phase, double dt) const noexcept
    {
        if (!valid) return 0.0f;
        const float pos = std::clamp(wtPos, 0.0f, 1.0f);
        const float scaled = pos * static_cast<float>(kFrames - 1);
        const int f0 = std::min(kFrames - 2, static_cast<int>(scaled));
        const float frac = scaled - static_cast<float>(f0);
        const float a = WavetableBank::sampleFrame(frames[static_cast<size_t>(f0)], phase, dt);
        const float b = WavetableBank::sampleFrame(frames[static_cast<size_t>(f0 + 1)], phase, dt);
        return a * (1.0f - frac) + b * frac;
    }

    void fillPreviewWave(float wtPos, float* dst, int numPoints) const noexcept
    {
        if (!valid || numPoints <= 0) return;
        const double dt = 1.0 / 256.0;
        for (int i = 0; i < numPoints; ++i) {
            const double ph = static_cast<double>(i) / static_cast<double>(numPoints);
            dst[i] = sample(wtPos, ph, dt);
        }
    }
};

} // namespace solen
