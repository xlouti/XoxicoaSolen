#pragma once
#include "../Params.h"
#include "../dsp/SolenEngine.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace solen {

enum class RejectReason : int {
    None = 0,
    NaNOrInf,
    Silent,
    Clipping,
    Detuned,
    Harsh,
    Muddy,
    Clicks,
    UnbalancedRange,
    MonoPhase,
    NearDuplicate
};

inline const char* rejectReasonName(RejectReason r) noexcept
{
    switch (r) {
        case RejectReason::None:            return "Passed";
        case RejectReason::NaNOrInf:        return "NaN/Inf";
        case RejectReason::Silent:          return "Silent";
        case RejectReason::Clipping:        return "Clipping";
        case RejectReason::Detuned:         return "Detuned";
        case RejectReason::Harsh:           return "Harsh";
        case RejectReason::Muddy:           return "Muddy";
        case RejectReason::Clicks:          return "Clicks";
        case RejectReason::UnbalancedRange: return "UnbalancedRange";
        case RejectReason::MonoPhase:       return "MonoPhase";
        case RejectReason::NearDuplicate:   return "NearDuplicate";
    }
    return "Unknown";
}

struct AudioFingerprint {
    static constexpr int kDim = 24;
    std::array<float, kDim> vec{};
    bool valid = false;

    static float cosineSimilarity(const AudioFingerprint& a, const AudioFingerprint& b) noexcept
    {
        if (!a.valid || !b.valid) return 0.0f;
        double dot = 0.0, na = 0.0, nb = 0.0;
        for (int i = 0; i < kDim; ++i) {
            dot += static_cast<double>(a.vec[static_cast<size_t>(i)]) * b.vec[static_cast<size_t>(i)];
            na  += static_cast<double>(a.vec[static_cast<size_t>(i)]) * a.vec[static_cast<size_t>(i)];
            nb  += static_cast<double>(b.vec[static_cast<size_t>(i)]) * b.vec[static_cast<size_t>(i)];
        }
        if (na < 1.0e-12 || nb < 1.0e-12) return 0.0f;
        return static_cast<float>(dot / std::sqrt(na * nb));
    }
};

struct ScoreReport {
    bool passed = false;
    RejectReason rejectReason = RejectReason::None;
    float totalScore = 0.0f; // 0 .. 100

    float rmsDb = -100.0f;
    float peakDb = -100.0f;
    float lowRmsDb = -100.0f;
    float midRmsDb = -100.0f;
    float highRmsDb = -100.0f;
    float rangeSpreadDb = 0.0f;

    float clippedFraction = 0.0f;
    float tuningCentsError = 0.0f;
    float harshnessRatio = 0.0f;
    float mudRatio = 0.0f;
    float subRatio = 0.0f;
    float clickMetric = 0.0f;
    float stereoCorrelation = 1.0f;

    AudioFingerprint fingerprint;
};

class AudioScorer {
public:
    static constexpr double kScoreSampleRate = 24000.0;

    static void getProbeNotes(SoundType type, int& lowNote, int& midNote, int& highNote,
                              float& holdSec, float& tailSec) noexcept
    {
        switch (type) {
            case SoundType::S808:
                lowNote = 36; midNote = 41; highNote = 48; holdSec = 0.45f; tailSec = 0.12f; break;
            case SoundType::Bass:
                lowNote = 38; midNote = 45; highNote = 55; holdSec = 0.40f; tailSec = 0.10f; break;
            case SoundType::Pad:
            case SoundType::Texture:
                lowNote = 48; midNote = 60; highNote = 67; holdSec = 0.65f; tailSec = 0.15f; break;
            case SoundType::FX:
                lowNote = 36; midNote = 60; highNote = 79; holdSec = 0.45f; tailSec = 0.12f; break;
            default: // Lead, Pluck, Keys, Bell
                lowNote = 48; midNote = 60; highNote = 72; holdSec = 0.40f; tailSec = 0.12f; break;
        }
    }

    static juce::AudioBuffer<float> renderNoteOffline(SolenEngine& engine, const EngineParams& baseParams,
                                                      const RuntimePatchData* patchData,
                                                      int midiNote, float velocity,
                                                      float holdSec, float tailSec,
                                                      double sr = kScoreSampleRate)
    {
        EngineParams p = baseParams;
        p.qualityMode = 1; // Eco 1x for fast offline scoring (identical tonal balance, 2x faster)

        const int holdSamples = static_cast<int>(holdSec * sr);
        const int totalSamples = static_cast<int>((holdSec + tailSec) * sr);
        juce::AudioBuffer<float> buf(2, totalSamples);
        buf.clear();

        engine.prepare(sr);

        const int block = 256;
        for (int pos = 0; pos < totalSamples; pos += block) {
            const int n = std::min(block, totalSamples - pos);
            juce::AudioBuffer<float> sub(buf.getArrayOfWritePointers(), 2, pos, n);
            juce::MidiBuffer midi;
            if (pos == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, midiNote, velocity), 0);
            if (holdSamples >= pos && holdSamples < pos + n)
                midi.addEvent(juce::MidiMessage::noteOff(1, midiNote), holdSamples - pos);
            engine.processBlock(sub, midi, p, patchData);
        }
        return buf;
    }

    // Score a single already-rendered stereo buffer (used both by the full scorer and by bad-sound unit tests).
    static ScoreReport scoreSingleBuffer(const juce::AudioBuffer<float>& buf, SoundType type,
                                         int targetMidiNote, double sr = kScoreSampleRate,
                                         int noteOffSample = -1)
    {
        ScoreReport rep;
        const int n = buf.getNumSamples();
        if (n < 256 || buf.getNumChannels() < 1) {
            rep.rejectReason = RejectReason::Silent;
            return rep;
        }

        const float* L = buf.getReadPointer(0);
        const float* R = (buf.getNumChannels() > 1) ? buf.getReadPointer(1) : L;

        double sumSq = 0.0;
        double sumLR = 0.0, sumLL = 0.0, sumRR = 0.0;
        float peak = 0.0f;
        int clipped = 0;

        for (int i = 0; i < n; ++i) {
            const float l = L[i];
            const float r = R[i];
            if (!std::isfinite(l) || !std::isfinite(r)) {
                rep.rejectReason = RejectReason::NaNOrInf;
                return rep;
            }
            const float m = 0.5f * (l + r);
            sumSq += static_cast<double>(m) * m;
            sumLL += static_cast<double>(l) * l;
            sumRR += static_cast<double>(r) * r;
            sumLR += static_cast<double>(l) * r;
            const float a = std::max(std::abs(l), std::abs(r));
            peak = std::max(peak, a);
            if (a >= 0.992f) ++clipped;
        }

        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(n)));
        rep.rmsDb = 20.0f * std::log10(std::max(1.0e-7f, rms));
        rep.peakDb = 20.0f * std::log10(std::max(1.0e-7f, peak));
        rep.clippedFraction = static_cast<float>(clipped) / static_cast<float>(n);
        rep.stereoCorrelation = (sumLL > 1.0e-12 && sumRR > 1.0e-12)
                              ? static_cast<float>(sumLR / std::sqrt(sumLL * sumRR))
                              : 1.0f;

        if (rms < 0.004f || peak < 0.015f || rep.rmsDb < -46.0f) {
            rep.rejectReason = RejectReason::Silent;
            return rep;
        }
        if (peak > 1.005f || rep.clippedFraction > 0.008f) {
            rep.rejectReason = RejectReason::Clipping;
            return rep;
        }

        // Click / discontinuity detection (after initial 5 ms transient):
        // Compare max sample-to-sample jump against RMS derivative so true pops spike while smooth HF tones don't.
        const int bodyStart = std::min(n - 1, static_cast<int>(sr * 0.005));
        float maxStep = 0.0f;
        double sumStepSq = 0.0;
        int stepCount = 0;
        for (int i = bodyStart + 1; i < n; ++i) {
            const float dL = std::abs(L[i] - L[i - 1]);
            const float dR = std::abs(R[i] - R[i - 1]);
            const float d = std::max(dL, dR);
            maxStep = std::max(maxStep, d);
            sumStepSq += static_cast<double>(d) * d;
            ++stepCount;
        }
        if (noteOffSample > 2 && noteOffSample + 4 < n) {
            for (int i = noteOffSample - 1; i <= noteOffSample + 3; ++i) {
                const float d = std::max(std::abs(L[i] - L[i - 1]), std::abs(R[i] - R[i - 1]));
                maxStep = std::max(maxStep, d * 1.2f);
            }
        }
        const float rmsStep = static_cast<float>(std::sqrt(sumStepSq / std::max(1, stepCount)));
        const float stepPeakRatio = maxStep / std::max(0.05f, peak);
        const float stepCrest = maxStep / std::max(1.0e-4f, rmsStep);
        // Only treat as a click if BOTH absolute jump is large AND it spikes sharply above local derivative RMS
        rep.clickMetric = (stepCrest > 6.5f) ? stepPeakRatio : (stepPeakRatio * 0.35f);

        // Spectral analysis (2048-point Hann-windowed FFT over the sustained body)
        constexpr int kFftOrder = 11;
        constexpr int kFftSize = 1 << kFftOrder; // 2048
        juce::dsp::FFT localFft(kFftOrder);

        // Pick analysis window where note is active (after 80ms for pads/textures, 45ms otherwise)
        const int winStart = std::min(std::max(0, n - kFftSize),
                                      static_cast<int>(sr * ((type == SoundType::Pad || type == SoundType::Texture) ? 0.22 : 0.05)));
        std::vector<std::complex<float>> time(kFftSize);
        std::vector<std::complex<float>> freq(kFftSize);
        constexpr double kTwoPi = 6.28318530717958647692;
        for (int i = 0; i < kFftSize; ++i) {
            const int idx = winStart + i;
            const float s = (idx < n) ? 0.5f * (L[idx] + R[idx]) : 0.0f;
            const float w = static_cast<float>(0.5 * (1.0 - std::cos(kTwoPi * i / (kFftSize - 1))));
            time[static_cast<size_t>(i)] = { s * w, 0.0f };
        }
        localFft.perform(time.data(), freq.data(), false);

        double totalE = 1.0e-12;
        double subE = 0.0;   // 25..120 Hz
        double mudE = 0.0;   // 180..420 Hz
        double harshE = 0.0; // 3500..10500 Hz
        std::array<double, 16> bandE{};

        const double binHz = sr / static_cast<double>(kFftSize);
        const double fMin = 30.0;
        const double fMax = std::min(10500.0, sr * 0.46);
        const double logSpan = std::log(fMax / fMin);

        for (int k = 1; k < kFftSize / 2; ++k) {
            const double f = static_cast<double>(k) * binHz;
            const double mag2 = static_cast<double>(std::norm(freq[static_cast<size_t>(k)]));
            totalE += mag2;
            if (f >= 25.0 && f <= 120.0) subE += mag2;
            if (f >= 180.0 && f <= 420.0) mudE += mag2;
            if (f >= 3500.0 && f <= 10500.0) harshE += mag2;

            if (f >= fMin && f <= fMax) {
                const int b = std::clamp(static_cast<int>(16.0 * std::log(f / fMin) / logSpan), 0, 15);
                bandE[static_cast<size_t>(b)] += mag2;
            }
        }

        rep.subRatio = static_cast<float>(subE / totalE);
        rep.mudRatio = static_cast<float>(mudE / totalE);
        rep.harshnessRatio = static_cast<float>(harshE / totalE);

        // Build 24-dim audio fingerprint: log-spectral shape (with upper-band detail boosted so sub-heavy
        // 808s/basses with distinct upper harmonics/saturation aren't collapsed into one vector) + envelope + stats.
        double bandNorm = 1.0e-12;
        for (int b = 0; b < 16; ++b) {
            const double boost = (b >= 3) ? 180.0 : 25.0;
            const double v = std::log1p(bandE[static_cast<size_t>(b)] / totalE * boost);
            rep.fingerprint.vec[static_cast<size_t>(b)] = static_cast<float>(v);
            bandNorm += v * v;
        }
        const float invBN = 1.0f / static_cast<float>(std::sqrt(bandNorm));
        for (int b = 0; b < 16; ++b)
            rep.fingerprint.vec[static_cast<size_t>(b)] *= invBN;

        const int segLen = std::max(1, n / 4);
        for (int s = 0; s < 4; ++s) {
            double segE = 0.0;
            const int i0 = s * segLen;
            const int i1 = std::min(n, i0 + segLen);
            for (int i = i0; i < i1; ++i) {
                const float m = 0.5f * (L[i] + R[i]);
                segE += static_cast<double>(m) * m;
            }
            rep.fingerprint.vec[static_cast<size_t>(16 + s)] =
                static_cast<float>(std::sqrt(segE / std::max(1, i1 - i0)) / std::max(0.01f, peak));
        }
        rep.fingerprint.vec[20] = rep.harshnessRatio;
        rep.fingerprint.vec[21] = rep.mudRatio;
        rep.fingerprint.vec[22] = rep.subRatio;
        rep.fingerprint.vec[23] = 0.5f * (1.0f - rep.stereoCorrelation);
        rep.fingerprint.valid = true;

        // Pitch / tuning estimation via normalized autocorrelation on steady body
        const double targetFreq = 440.0 * std::pow(2.0, (static_cast<double>(targetMidiNote) - 69.0) / 12.0);
        rep.tuningCentsError = estimateTuningErrorCents(L, R, n, sr, targetFreq, type);

        // --- Per-type rejection gates ---
        const float harshLimit = (type == SoundType::S808 || type == SoundType::Bass || type == SoundType::Pad) ? 0.36f
                               : (type == SoundType::FX ? 0.72f : 0.58f);
        if (rep.harshnessRatio > harshLimit) {
            rep.rejectReason = RejectReason::Harsh;
            return rep;
        }

        const float clickLimit = (type == SoundType::FX) ? 1.45f : ((type == SoundType::Pluck || type == SoundType::Bell) ? 1.15f : 0.95f);
        if (rep.clickMetric > clickLimit) {
            rep.rejectReason = RejectReason::Clicks;
            return rep;
        }

        const float centsLimit = (type == SoundType::FX) ? 200.0f
                               : (type == SoundType::Texture ? 95.0f
                               : (type == SoundType::Bell ? 55.0f : 38.0f));
        if (rep.tuningCentsError > centsLimit) {
            rep.rejectReason = RejectReason::Detuned;
            return rep;
        }

        const bool fundInMudBand = (targetFreq >= 175.0 && targetFreq <= 430.0);
        const float mudLimit = (type == SoundType::S808) ? 0.42f
                             : (type == SoundType::Bass) ? 0.55f
                             : (fundInMudBand ? 0.92f : 0.62f);
        if (rep.mudRatio > mudLimit) {
            rep.rejectReason = RejectReason::Muddy;
            return rep;
        }

        if (type == SoundType::S808 && rep.stereoCorrelation < 0.70f) {
            rep.rejectReason = RejectReason::MonoPhase;
            return rep;
        }
        if (type == SoundType::Bass && rep.stereoCorrelation < 0.30f) {
            rep.rejectReason = RejectReason::MonoPhase;
            return rep;
        }

        // Compute musical quality score (0..100)
        float score = 78.0f;
        // Loudness sweet spot (-20 .. -7 dBFS RMS)
        const float rmsIdeal = (type == SoundType::Pad || type == SoundType::Texture) ? -16.0f : -12.0f;
        score -= std::min(18.0f, std::abs(rep.rmsDb - rmsIdeal) * 1.1f);
        // Tuning precision bonus
        if (type != SoundType::FX && type != SoundType::Texture)
            score += std::max(-12.0f, 8.0f - rep.tuningCentsError * 0.35f);
        // Headroom cleanliness
        if (rep.peakDb > -0.3f) score -= 6.0f;
        // Harshness / mud balance
        score -= rep.harshnessRatio * (type == SoundType::S808 || type == SoundType::Pad ? 18.0f : 8.0f);
        if (type == SoundType::S808) {
            // Reward strong sub energy and tight mono phase
            score += std::min(14.0f, rep.subRatio * 24.0f);
            score += (rep.stereoCorrelation - 0.7f) * 10.0f;
        } else if (type == SoundType::Bass) {
            score += std::min(10.0f, rep.subRatio * 18.0f);
        }

        rep.totalScore = std::clamp(score, 0.0f, 100.0f);
        rep.passed = true;
        rep.rejectReason = RejectReason::None;
        return rep;
    }

    // Full 3-note (low/mid/high) evaluation of a candidate patch.
    static ScoreReport evaluatePatch(SolenEngine& engine, const EngineParams& params,
                                     const RuntimePatchData* patchData, SoundType type)
    {
        int lowN = 48, midN = 60, highN = 72;
        float holdSec = 0.40f, tailSec = 0.12f;
        getProbeNotes(type, lowN, midN, highN, holdSec, tailSec);

        const int holdSamples = static_cast<int>(holdSec * kScoreSampleRate);

        // Render mid note first — fast-reject if mid fails!
        auto midBuf = renderNoteOffline(engine, params, patchData, midN, 0.85f, holdSec, tailSec, kScoreSampleRate);
        ScoreReport rep = scoreSingleBuffer(midBuf, type, midN, kScoreSampleRate, holdSamples);
        rep.midRmsDb = rep.rmsDb;
        if (!rep.passed)
            return rep;

        // Render low & high notes for keyboard playability check
        auto lowBuf  = renderNoteOffline(engine, params, patchData, lowN,  0.85f, holdSec * 0.75f, tailSec * 0.75f, kScoreSampleRate);
        auto highBuf = renderNoteOffline(engine, params, patchData, highN, 0.85f, holdSec * 0.75f, tailSec * 0.75f, kScoreSampleRate);

        auto measureRmsPeak = [](const juce::AudioBuffer<float>& b, float& outRmsDb, float& outPeak) -> bool {
            const int n = b.getNumSamples();
            const float* L = b.getReadPointer(0);
            const float* R = (b.getNumChannels() > 1) ? b.getReadPointer(1) : L;
            double sum = 0.0;
            float pk = 0.0f;
            for (int i = 0; i < n; ++i) {
                if (!std::isfinite(L[i]) || !std::isfinite(R[i])) return false;
                const float m = 0.5f * (L[i] + R[i]);
                sum += static_cast<double>(m) * m;
                pk = std::max(pk, std::max(std::abs(L[i]), std::abs(R[i])));
            }
            outRmsDb = 20.0f * std::log10(std::max(1.0e-7f, static_cast<float>(std::sqrt(sum / std::max(1, n)))));
            outPeak = pk;
            return true;
        };

        float lowPeak = 0.0f, highPeak = 0.0f;
        if (!measureRmsPeak(lowBuf, rep.lowRmsDb, lowPeak) || !measureRmsPeak(highBuf, rep.highRmsDb, highPeak)) {
            rep.passed = false;
            rep.rejectReason = RejectReason::NaNOrInf;
            return rep;
        }
        if (lowPeak > 1.005f || highPeak > 1.005f) {
            rep.passed = false;
            rep.rejectReason = RejectReason::Clipping;
            return rep;
        }
        if (rep.lowRmsDb < -46.0f || rep.highRmsDb < -46.0f) {
            rep.passed = false;
            rep.rejectReason = RejectReason::UnbalancedRange;
            return rep;
        }

        const float maxR = std::max({ rep.lowRmsDb, rep.midRmsDb, rep.highRmsDb });
        const float minR = std::min({ rep.lowRmsDb, rep.midRmsDb, rep.highRmsDb });
        rep.rangeSpreadDb = maxR - minR;

        const float maxSpread = (type == SoundType::FX) ? 24.0f : 18.0f;
        if (rep.rangeSpreadDb > maxSpread) {
            rep.passed = false;
            rep.rejectReason = RejectReason::UnbalancedRange;
            return rep;
        }

        // Playability bonus for even keyboard response
        rep.totalScore = std::clamp(rep.totalScore + std::max(-8.0f, 5.0f - rep.rangeSpreadDb * 0.55f), 0.0f, 100.0f);
        return rep;
    }

private:
    static float estimateTuningErrorCents(const float* L, const float* R, int n, double sr,
                                          double targetFreq, SoundType type) noexcept
    {
        if (type == SoundType::FX) return 0.0f;

        // Analyze steady body after attack & punch settle (e.g. 90ms..320ms)
        const int start = std::min(n - 512, static_cast<int>(sr * (type == SoundType::Pad ? 0.22 : 0.09)));
        const int win = std::min(2048, n - start);
        if (win < 512 || start < 0) return 0.0f;

        std::array<float, 2048> mono{};
        double mean = 0.0;
        for (int i = 0; i < win; ++i) {
            mono[static_cast<size_t>(i)] = 0.5f * (L[start + i] + R[start + i]);
            mean += mono[static_cast<size_t>(i)];
        }
        mean /= static_cast<double>(win);
        for (int i = 0; i < win; ++i)
            mono[static_cast<size_t>(i)] -= static_cast<float>(mean);

        // Search around target fundamental and sub-octave (0.5x, because sub oscillator is 1 octave below!)
        auto evalPeriodBestCents = [&](double expectedFreq) -> std::pair<double, float> {
            const double expectedLag = sr / expectedFreq;
            const int minLag = std::max(12, static_cast<int>(std::floor(expectedLag * 0.84)));
            const int maxLag = std::min(win / 2 - 2, static_cast<int>(std::ceil(expectedLag * 1.18)));
            if (maxLag <= minLag + 2) return { -1.0, 999.0f };

            double bestCorr = -1.0;
            int bestLag = minLag;
            std::vector<double> corr(static_cast<size_t>(maxLag - minLag + 1), 0.0);

            for (int lag = minLag; lag <= maxLag; ++lag) {
                double num = 0.0, d1 = 0.0, d2 = 0.0;
                const int len = win - lag;
                for (int i = 0; i < len; ++i) {
                    const double a = mono[static_cast<size_t>(i)];
                    const double b = mono[static_cast<size_t>(i + lag)];
                    num += a * b;
                    d1 += a * a;
                    d2 += b * b;
                }
                const double c = (d1 > 1.0e-12 && d2 > 1.0e-12) ? (num / std::sqrt(d1 * d2)) : 0.0;
                corr[static_cast<size_t>(lag - minLag)] = c;
                if (c > bestCorr) {
                    bestCorr = c;
                    bestLag = lag;
                }
            }

            // Parabolic interpolation around bestLag for sub-cent precision
            double refinedLag = static_cast<double>(bestLag);
            const int idx = bestLag - minLag;
            if (idx > 0 && idx + 1 < static_cast<int>(corr.size())) {
                const double y0 = corr[static_cast<size_t>(idx - 1)];
                const double y1 = corr[static_cast<size_t>(idx)];
                const double y2 = corr[static_cast<size_t>(idx + 1)];
                const double denom = (y0 - 2.0 * y1 + y2);
                if (std::abs(denom) > 1.0e-9)
                    refinedLag += 0.5 * (y0 - y2) / denom;
            }

            const double estFreq = sr / std::max(1.0, refinedLag);
            const float cents = static_cast<float>(std::abs(1200.0 * std::log2(estFreq / expectedFreq)));
            return { bestCorr, cents };
        };

        const auto rFund = evalPeriodBestCents(targetFreq);
        const auto rSub  = evalPeriodBestCents(targetFreq * 0.5);
        // Pick whichever harmonic/sub has the stronger autocorrelation lock (sub oscillator often dominates 808/bass)
        if (rSub.first > rFund.first + 0.05 && rSub.first > 0.35)
            return rSub.second;
        if (rFund.first > 0.25)
            return rFund.second;
        if (rSub.first > 0.25)
            return rSub.second;
        // If neither has a clear periodic lock (e.g., heavily detuned or noisy), penalize
        return 120.0f;
    }
};

} // namespace solen
