#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace solen {

enum class TuningMode : int {
    Equal12 = 0,
    JustIntonation = 1,
    WerckmeisterIII = 2,
    QuarterTone24 = 3,
    CustomScala = 4
};
inline constexpr int kNumTuningModes = 5;

inline const char* tuningModeName(TuningMode m) noexcept
{
    static constexpr const char* kNames[kNumTuningModes] = {
        "12-TET", "Just Intonation", "Werckmeister III", "24-TET (Quarter)", "Custom .scl"
    };
    const int idx = std::clamp(static_cast<int>(m), 0, kNumTuningModes - 1);
    return kNames[idx];
}

// Immutable audio-thread-safe microtuning table mapping fractional MIDI note -> Hz.
struct MicrotuningTable {
    static constexpr int kMaxScaleDegrees = 64;

    TuningMode mode = TuningMode::Equal12;
    int periodDegrees = 12;
    double periodCents = 1200.0;
    double rootFreqHz = 261.6255653005986; // C4 (MIDI 60) anchored to A4 = 440 Hz
    int rootMidiNote = 60;
    std::array<double, kMaxScaleDegrees> degreeCents{}; // [0] = 0.0, [periodDegrees] = periodCents

    static MicrotuningTable makePreset(TuningMode m) noexcept
    {
        MicrotuningTable t;
        t.mode = m;
        t.rootMidiNote = 60;
        t.rootFreqHz = 440.0 * std::pow(2.0, (60.0 - 69.0) / 12.0);
        t.degreeCents.fill(0.0);

        switch (m) {
            case TuningMode::Equal12:
            case TuningMode::CustomScala:
            default: {
                t.periodDegrees = 12;
                t.periodCents = 1200.0;
                for (int i = 0; i <= 12; ++i)
                    t.degreeCents[static_cast<size_t>(i)] = static_cast<double>(i) * 100.0;
                break;
            }
            case TuningMode::JustIntonation: {
                // 5-limit Just Intonation ratios from C
                static constexpr double kRatios[13] = {
                    1.0, 16.0/15.0, 9.0/8.0, 6.0/5.0, 5.0/4.0, 4.0/3.0,
                    45.0/32.0, 3.0/2.0, 8.0/5.0, 5.0/3.0, 9.0/5.0, 15.0/8.0, 2.0
                };
                t.periodDegrees = 12;
                t.periodCents = 1200.0;
                for (int i = 0; i <= 12; ++i)
                    t.degreeCents[static_cast<size_t>(i)] = 1200.0 * std::log2(kRatios[i]);
                break;
            }
            case TuningMode::WerckmeisterIII: {
                // Werckmeister III (1691) well-temperament in cents from C
                static constexpr double kCents[13] = {
                    0.0, 90.225, 192.18, 294.135, 390.225, 498.045,
                    588.27, 696.09, 792.18, 888.27, 996.09, 1092.18, 1200.0
                };
                t.periodDegrees = 12;
                t.periodCents = 1200.0;
                for (int i = 0; i <= 12; ++i)
                    t.degreeCents[static_cast<size_t>(i)] = kCents[i];
                break;
            }
            case TuningMode::QuarterTone24: {
                // 24-EDO: each MIDI step is 50 cents (24 keys per octave)
                t.periodDegrees = 24;
                t.periodCents = 1200.0;
                for (int i = 0; i <= 24; ++i)
                    t.degreeCents[static_cast<size_t>(i)] = static_cast<double>(i) * 50.0;
                break;
            }
        }
        return t;
    }

    // Parse standard Scala (.scl) text into a MicrotuningTable.
    static bool parseScalaText(const juce::String& sclText, MicrotuningTable& outTable, juce::String& outDesc)
    {
        juce::StringArray rawLines;
        rawLines.addLines(sclText);

        std::vector<juce::String> lines;
        for (int i = 0; i < rawLines.size(); ++i) {
            auto line = rawLines[i].trim();
            if (line.startsWithChar('!'))
                continue;
            lines.push_back(line);
        }

        if (lines.size() < 2)
            return false;

        outDesc = lines[0].isNotEmpty() ? lines[0] : "Custom Scala";
        const int declaredCount = lines[1].getIntValue();
        if (declaredCount <= 0 || declaredCount >= kMaxScaleDegrees)
            return false;

        std::vector<double> cents;
        cents.reserve(static_cast<size_t>(declaredCount + 1));
        cents.push_back(0.0);

        for (size_t i = 2; i < lines.size() && static_cast<int>(cents.size()) <= declaredCount; ++i) {
            auto token = lines[i].upToFirstOccurrenceOf(" ", false, false)
                                 .upToFirstOccurrenceOf("\t", false, false).trim();
            if (token.isEmpty())
                continue;

            double c = 0.0;
            if (token.containsChar('.')) {
                c = token.getDoubleValue();
            } else if (token.containsChar('/')) {
                const double num = token.upToFirstOccurrenceOf("/", false, false).getDoubleValue();
                const double den = token.fromFirstOccurrenceOf("/", false, false).getDoubleValue();
                if (num <= 0.0 || den <= 0.0)
                    return false;
                c = 1200.0 * std::log2(num / den);
            } else {
                const double ratio = token.getDoubleValue();
                if (ratio <= 0.0)
                    return false;
                c = 1200.0 * std::log2(ratio);
            }
            if (!std::isfinite(c))
                return false;
            cents.push_back(c);
        }

        if (static_cast<int>(cents.size()) != declaredCount + 1)
            return false;

        MicrotuningTable t = makePreset(TuningMode::Equal12);
        t.mode = TuningMode::CustomScala;
        t.periodDegrees = declaredCount;
        t.periodCents = std::max(1.0, cents.back());
        for (int i = 0; i <= declaredCount; ++i)
            t.degreeCents[static_cast<size_t>(i)] = cents[static_cast<size_t>(i)];

        outTable = t;
        return true;
    }

    // Evaluate frequency in Hz for a fractional MIDI note number (supports glide + pitch bend).
    double noteToHz(double midiNote) const noexcept
    {
        if (mode == TuningMode::Equal12)
            return 440.0 * std::pow(2.0, (midiNote - 69.0) / 12.0);

        const double rel = midiNote - static_cast<double>(rootMidiNote);
        const double stepFloor = std::floor(rel);
        const double frac = rel - stepFloor;
        const int idx0 = static_cast<int>(stepFloor);
        const int idx1 = idx0 + 1;

        const double c0 = stepToCents(idx0);
        const double c1 = stepToCents(idx1);
        const double totalCents = c0 + (c1 - c0) * frac;
        const double hz = rootFreqHz * std::pow(2.0, totalCents / 1200.0);
        return std::clamp(hz, 5.0, 22000.0);
    }

private:
    double stepToCents(int relStep) const noexcept
    {
        const int n = std::max(1, periodDegrees);
        int oct = relStep / n;
        int deg = relStep % n;
        if (deg < 0) {
            deg += n;
            oct -= 1;
        }
        return static_cast<double>(oct) * periodCents + degreeCents[static_cast<size_t>(deg)];
    }
};

} // namespace solen
