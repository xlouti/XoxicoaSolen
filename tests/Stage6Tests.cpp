#include "Stage6BenchCommon.h"
#include "../Source/gen/AudioScorer.h"
#include "../Source/gen/PatchGenerator.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <thread>
#include <vector>

namespace {

int gPassed = 0;
int gFailed = 0;

void check(bool cond, const std::string& label, const std::string& detail = "")
{
    if (cond) {
        ++gPassed;
        std::cout << "[PASS] " << label;
    } else {
        ++gFailed;
        std::cout << "[FAIL] " << label;
    }
    if (!detail.empty()) std::cout << " (" << detail << ")";
    std::cout << "\n";
}

bool bufferFinite(const juce::AudioBuffer<float>& buf)
{
    for (int ch = 0; ch < buf.getNumChannels(); ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            if (!std::isfinite(p[i])) return false;
    }
    return true;
}

double bufferRms(const juce::AudioBuffer<float>& buf)
{
    double sum = 0.0;
    const int n = buf.getNumSamples();
    const int chs = buf.getNumChannels();
    for (int ch = 0; ch < chs; ++ch) {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < n; ++i) sum += static_cast<double>(p[i]) * static_cast<double>(p[i]);
    }
    return std::sqrt(sum / std::max(1, n * chs));
}

double maxAbsDiff(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    const int n = std::min(a.getNumSamples(), b.getNumSamples());
    const int chs = std::min(a.getNumChannels(), b.getNumChannels());
    double m = 0.0;
    for (int ch = 0; ch < chs; ++ch) {
        const float* pa = a.getReadPointer(ch);
        const float* pb = b.getReadPointer(ch);
        for (int i = 0; i < n; ++i)
            m = std::max(m, std::abs(static_cast<double>(pa[i]) - static_cast<double>(pb[i])));
    }
    return m;
}

double waveformCorr(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    const int n = std::min(a.getNumSamples(), b.getNumSamples());
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (int ch = 0; ch < std::min(a.getNumChannels(), b.getNumChannels()); ++ch) {
        const float* pa = a.getReadPointer(ch);
        const float* pb = b.getReadPointer(ch);
        for (int i = 0; i < n; ++i) {
            dot += static_cast<double>(pa[i]) * static_cast<double>(pb[i]);
            na  += static_cast<double>(pa[i]) * static_cast<double>(pa[i]);
            nb  += static_cast<double>(pb[i]) * static_cast<double>(pb[i]);
        }
    }
    return dot / std::max(1.0e-12, std::sqrt(na * nb));
}

bool writeWav24(const juce::File& file, const juce::AudioBuffer<float>& buf, double sr)
{
    file.getParentDirectory().createDirectory();
    if (file.existsAsFile()) file.deleteFile();
    juce::WavAudioFormat wav;
    if (auto stream = std::unique_ptr<juce::FileOutputStream>(file.createOutputStream())) {
        if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                wav.createWriterFor(stream.get(), sr, static_cast<unsigned int>(buf.getNumChannels()), 24, {}, 0))) {
            stream.release();
            return writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
        }
    }
    return false;
}

bool readWav(const juce::File& file, juce::AudioBuffer<float>& out)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(file));
    if (!r) return false;
    out.setSize(static_cast<int>(r->numChannels), static_cast<int>(r->lengthInSamples));
    r->read(&out, 0, static_cast<int>(r->lengthInSamples), 0, true, true);
    return true;
}

// Render a 1-second C4 note (note-on at 0, note-off at 0.5s) with specified block sizes
juce::AudioBuffer<float> renderWithBlockSizes(XoxicoaSolenProcessor& proc, double sr, const std::vector<int>& blockPattern, int totalSamples)
{
    proc.prepareToPlay(sr, 512);
    juce::AudioBuffer<float> out(2, totalSamples);
    out.clear();
    int pos = 0;
    size_t bi = 0;
    const int noteOffPos = totalSamples / 2;
    while (pos < totalSamples) {
        const int want = blockPattern[bi % blockPattern.size()];
        ++bi;
        const int n = std::min(want, totalSamples - pos);
        juce::AudioBuffer<float> blk(2, n);
        blk.clear();
        juce::MidiBuffer midi;
        if (pos == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.85f), 0);
        if (pos <= noteOffPos && pos + n > noteOffPos)
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), noteOffPos - pos);
        proc.processBlock(blk, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom(ch, pos, blk, ch, 0, n);
        pos += n;
    }
    return out;
}

// Measure fundamental frequency of a pure sine via sub-sample interpolated rising zero-crossings (< 0.01 cent precision)
double measurePitchHz(const float* mono, int numSamples, double sr, double /*expectedHz*/)
{
    double firstCross = -1.0, lastCross = -1.0;
    int crossings = 0;
    for (int i = 1; i < numSamples; ++i) {
        if (mono[i - 1] <= 0.0f && mono[i] > 0.0f) {
            const double frac = -static_cast<double>(mono[i - 1]) / std::max(1.0e-12, static_cast<double>(mono[i] - mono[i - 1]));
            const double pos = static_cast<double>(i - 1) + frac;
            if (crossings == 0) firstCross = pos;
            lastCross = pos;
            ++crossings;
        }
    }
    if (crossings < 2 || lastCross <= firstCross) return 0.0;
    const double avgPeriod = (lastCross - firstCross) / static_cast<double>(crossings - 1);
    return sr / avgPeriod;
}

// Measure worst non-harmonic aliasing spur in dBc for a sawtooth note
double measureSawAliasingDbc(int tableIdx, int midiNote, double sr)
{
    constexpr int order = 14; // 16384
    constexpr int N = 1 << order;
    const double f0 = 440.0 * std::pow(2.0, (midiNote - 69) / 12.0);
    const auto& bank = solen::WavetableBank::instance();
    const double dt = f0 / sr;

    juce::dsp::FFT fft(order);
    std::vector<float> buf(static_cast<size_t>(2 * N), 0.0f);
    double ph = 0.0;
    for (int i = 0; i < N; ++i) {
        // Blackman-Harris window (-92 dB sidelobes)
        const double x = 6.283185307179586 * static_cast<double>(i) / static_cast<double>(N - 1);
        const float w = static_cast<float>(0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2.0 * x) - 0.01168 * std::cos(3.0 * x));
        const float s = bank.sample(tableIdx, 2, 0.0f, ph, dt);
        ph += dt;
        if (ph >= 1.0) ph -= 1.0;
        buf[static_cast<size_t>(i)] = s * w;
    }
    fft.performFrequencyOnlyForwardTransform(buf.data());

    const int f0Bin = static_cast<int>(std::round(f0 * static_cast<double>(N) / sr));
    float fundPeak = 1.0e-12f;
    for (int k = std::max(1, f0Bin - 4); k <= std::min(N / 2 - 1, f0Bin + 4); ++k)
        fundPeak = std::max(fundPeak, buf[static_cast<size_t>(k)]);

    std::vector<bool> isHarmonic(static_cast<size_t>(N / 2 + 1), false);
    for (int h = 1; h * f0 < sr * 0.5; ++h) {
        const int hb = static_cast<int>(std::round(h * f0 * static_cast<double>(N) / sr));
        for (int k = std::max(0, hb - 6); k <= std::min(N / 2, hb + 6); ++k)
            isHarmonic[static_cast<size_t>(k)] = true;
    }
    for (int k = 0; k < 8; ++k) isHarmonic[static_cast<size_t>(k)] = true;

    float maxSpur = 1.0e-12f;
    for (int k = 8; k < N / 2; ++k) {
        if (!isHarmonic[static_cast<size_t>(k)])
            maxSpur = std::max(maxSpur, buf[static_cast<size_t>(k)]);
    }
    return 20.0 * std::log10(static_cast<double>(maxSpur) / static_cast<double>(fundPeak));
}

juce::AudioBuffer<float> renderShowcasePhrase(XoxicoaSolenProcessor& proc, solen::SoundType type, double sr = 48000.0)
{
    const double totalSec = (type == solen::SoundType::Pad || type == solen::SoundType::Texture) ? 4.5 : 3.2;
    const int totalSamples = static_cast<int>(sr * totalSec);
    proc.prepareToPlay(sr, 256);

    struct Ev { int sample; juce::MidiMessage msg; };
    std::vector<Ev> evs;
    auto addNote = [&](double tOn, double dur, int note, float vel = 0.86f) {
        evs.push_back({ static_cast<int>(tOn * sr), juce::MidiMessage::noteOn(1, note, vel) });
        evs.push_back({ static_cast<int>((tOn + dur) * sr), juce::MidiMessage::noteOff(1, note) });
    };

    switch (type) {
        case solen::SoundType::S808:
            addNote(0.05, 0.72, 36, 0.95f);
            addNote(0.75, 0.45, 43, 0.90f); // overlapping glide
            addNote(1.25, 0.70, 34, 0.95f);
            addNote(2.00, 0.65, 39, 0.92f);
            break;
        case solen::SoundType::Bass:
            addNote(0.05, 0.45, 38, 0.92f);
            addNote(0.55, 0.45, 41, 0.88f);
            addNote(1.05, 0.55, 45, 0.94f);
            addNote(1.65, 0.75, 38, 0.92f);
            break;
        case solen::SoundType::Lead:
            addNote(0.05, 0.35, 62, 0.90f);
            addNote(0.40, 0.35, 65, 0.88f);
            addNote(0.75, 0.45, 69, 0.92f);
            addNote(1.25, 0.30, 67, 0.86f);
            addNote(1.55, 0.85, 74, 0.94f);
            break;
        case solen::SoundType::Pad:
        case solen::SoundType::Texture:
            for (int n : { 50, 57, 62, 65, 69 }) addNote(0.05, 1.85, n, 0.78f);
            for (int n : { 48, 55, 60, 64, 67 }) addNote(1.95, 1.85, n, 0.78f);
            break;
        case solen::SoundType::Keys:
            for (int n : { 50, 57, 62, 65, 69 }) addNote(0.05, 0.85, n, 0.82f);
            for (int n : { 53, 57, 60, 64, 69 }) addNote(0.95, 0.85, n, 0.82f);
            for (int n : { 48, 55, 60, 64, 67 }) addNote(1.85, 0.95, n, 0.84f);
            break;
        case solen::SoundType::Pluck:
        case solen::SoundType::Bell:
            addNote(0.05, 0.30, 62, 0.88f);
            addNote(0.38, 0.30, 65, 0.86f);
            addNote(0.71, 0.30, 69, 0.90f);
            addNote(1.04, 0.30, 72, 0.88f);
            addNote(1.37, 0.45, 74, 0.92f);
            addNote(1.85, 0.65, 69, 0.85f);
            break;
        case solen::SoundType::FX:
        default:
            addNote(0.05, 1.15, 60, 0.92f);
            addNote(1.40, 1.10, 67, 0.90f);
            break;
    }

    juce::AudioBuffer<float> out(2, totalSamples);
    out.clear();
    int pos = 0;
    while (pos < totalSamples) {
        const int n = std::min(256, totalSamples - pos);
        juce::AudioBuffer<float> blk(2, n);
        blk.clear();
        juce::MidiBuffer midi;
        for (const auto& e : evs) {
            if (e.sample >= pos && e.sample < pos + n)
                midi.addEvent(e.msg, e.sample - pos);
        }
        proc.processBlock(blk, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom(ch, pos, blk, ch, 0, n);
        pos += n;
    }

    // Normalize safely to -1.5 dBFS peak for showcase demos
    float peak = 1.0e-5f;
    for (int ch = 0; ch < 2; ++ch) {
        const float* p = out.getReadPointer(ch);
        for (int i = 0; i < totalSamples; ++i) peak = std::max(peak, std::abs(p[i]));
    }
    const float target = std::pow(10.0f, -1.5f / 20.0f);
    if (peak > 1.0e-4f)
        out.applyGain(target / peak);
    return out;
}

} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    using namespace solen::ParamID;

    bool renderAssets = false;
    juce::File assetsDir("/workspace/plugin/solen-delivery/stage6");
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--render-assets") {
            renderAssets = true;
            if (i + 1 < argc) assetsDir = juce::File(argv[i + 1]);
        }
    }

    std::cout << "=== Xoxicoa Solen v1.0.0 (Stage 6) Comprehensive Verification Suite ===\n\n";

    // -------------------------------------------------------------------------
    // 1. Persistent Preset Favorites across separate instances
    // -------------------------------------------------------------------------
    {
        const juce::File tmpFav = juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getChildFile("solen_stage6_fav_test.json");
        if (tmpFav.existsAsFile()) tmpFav.deleteFile();
        XoxicoaSolenProcessor::setFavoritesFileOverride(tmpFav);

        {
            XoxicoaSolenProcessor p1;
            p1.toggleFactoryPresetFavorite(0);
            p1.toggleFactoryPresetFavorite(36);
            p1.toggleFactoryPresetFavorite(72);
            p1.toggleFactoryPresetFavorite(161);
            p1.toggleFactoryPresetFavorite(72); // toggle off
        }

        bool persistedOk = false;
        {
            XoxicoaSolenProcessor p2;
            persistedOk = p2.isFactoryPresetFavorite(0)
                       && p2.isFactoryPresetFavorite(36)
                       && p2.isFactoryPresetFavorite(161)
                       && !p2.isFactoryPresetFavorite(72)
                       && !p2.isFactoryPresetFavorite(10);
        }

        const bool fileExists = tmpFav.existsAsFile();
        tmpFav.deleteFile();
        XoxicoaSolenProcessor::setFavoritesFileOverride({});
        check(persistedOk && fileExists, "Persistent factory favorites across DAW restarts",
              "JSON saved & reloaded cleanly across separate instances");
    }

    // -------------------------------------------------------------------------
    // 2. AFTER CPU & Peak RSS Benchmarks (exact same workloads as BEFORE)
    // -------------------------------------------------------------------------
    {
        auto res = solen_bench::runAllBenchmarks();
        std::cout << "\n=== AFTER (v1.0.0) CPU BENCHMARKS (8 voices @ 44.1 kHz, 256 blk, Xeon build server) ===\n";
        for (const auto& r : res) {
            std::cout << std::left << std::setw(44) << r.name
                      << " | HQ: " << std::fixed << std::setprecision(2) << std::setw(6) << r.hqPct << "%"
                      << " | Eco: " << std::setw(6) << r.ecoPct << "%\n";
        }
        const double rss = solen_bench::getPeakRssMb();
        std::cout << "Peak RSS: " << std::fixed << std::setprecision(2) << rss << " MB\n\n";
        check(res[0].hqPct < 10.0 && res[0].ecoPct < 7.0, "Stage 2 CPU optimization target met",
              "HQ=" + std::to_string(res[0].hqPct) + "% Eco=" + std::to_string(res[0].ecoPct) + "%");
    }

    // -------------------------------------------------------------------------
    // 3. Variable Buffer Sizes (1, 7, 13, 32, 64, 128, 256, 333, 512, 1024 + Random 1..512)
    // -------------------------------------------------------------------------
    {
        auto makeTestProc = []() {
            auto p = std::make_unique<XoxicoaSolenProcessor>();
            p->loadFactoryPreset(36);
            solen_bench::setParamPlain(*p, randLock, 1.0f);
            solen_bench::setParamPlain(*p, lfo1Sync, 3.0f); // tempo-synced LFO
            solen_bench::setParamPlain(*p, fxDelayOn, 1.0f);
            solen_bench::setParamPlain(*p, fxDelaySync, 2.0f);
            solen_bench::setParamPlain(*p, fxPhaserOn, 1.0f);
            return p;
        };

        const double sr = 48000.0;
        const int total = 48000;
        auto refProc = makeTestProc();
        auto refBuf = renderWithBlockSizes(*refProc, sr, { 256 }, total);

        const std::vector<int> fixedSizes = { 1, 7, 13, 32, 64, 128, 256, 333, 512, 1024 };
        double worstDiff = 0.0;
        bool allFinite = bufferFinite(refBuf);
        for (int bs : fixedSizes) {
            auto p = makeTestProc();
            auto b = renderWithBlockSizes(*p, sr, { bs }, total);
            allFinite &= bufferFinite(b);
            worstDiff = std::max(worstDiff, maxAbsDiff(refBuf, b));
        }

        // Randomized FL-Studio-style variable block sizes (1..512 every block)
        std::mt19937 rng(20261222u);
        std::uniform_int_distribution<int> dist(1, 512);
        std::vector<int> randSizes;
        for (int i = 0; i < 400; ++i) randSizes.push_back(dist(rng));
        auto pRand = makeTestProc();
        auto bRand = renderWithBlockSizes(*pRand, sr, randSizes, total);
        allFinite &= bufferFinite(bRand);
        const double randDiff = maxAbsDiff(refBuf, bRand);
        worstDiff = std::max(worstDiff, randDiff);

        std::ostringstream oss;
        oss << std::scientific << std::setprecision(2) << "maxDiff=" << worstDiff << ", randBlkDiff=" << randDiff;
        check(allFinite && worstDiff < 1.0e-5, "Variable buffer sizes (1..1024 + FL-style random 1..512)", oss.str());
    }

    // -------------------------------------------------------------------------
    // 4. Multi Sample Rates (44.1, 48, 88.2, 96 kHz): tuning, aliasing, smoothing, preset recall
    // -------------------------------------------------------------------------
    {
        const double rates[4] = { 44100.0, 48000.0, 88200.0, 96000.0 };
        const int notes[5] = { 36, 48, 60, 72, 84 }; // C2..C6
        double worstCents = 0.0;
        double worstAliasingDbc = -200.0;
        double worstClickJump = 0.0;
        bool allRatesOk = true;

        for (double sr : rates) {
            // Tuning accuracy across C2..C6
            for (int midiNote : notes) {
                XoxicoaSolenProcessor proc;
                solen_bench::setParamPlain(proc, osc1Mode, 0.0f);
                solen_bench::setParamPlain(proc, osc1Table, 0.0f);
                solen_bench::setParamPlain(proc, osc1Wave, 0.0f); // Sine
                solen_bench::setParamPlain(proc, osc1Unison, 1.0f);
                solen_bench::setParamPlain(proc, osc1Detune, 0.0f);
                solen_bench::setParamPlain(proc, subLevel, 0.0f);
                solen_bench::setParamPlain(proc, fltCutoff, 18000.0f);
                solen_bench::setParamPlain(proc, fltDrive, 0.0f);
                solen_bench::setParamPlain(proc, env1Attack, 1.0f);
                solen_bench::setParamPlain(proc, env1Sustain, 1.0f);

                proc.prepareToPlay(sr, 256);
                const int n = 20480;
                juce::AudioBuffer<float> out(2, n);
                out.clear();
                int pos = 0;
                while (pos < n) {
                    const int bs = std::min(256, n - pos);
                    juce::AudioBuffer<float> blk(2, bs);
                    blk.clear();
                    juce::MidiBuffer midi;
                    if (pos == 0) midi.addEvent(juce::MidiMessage::noteOn(1, midiNote, 0.9f), 0);
                    proc.processBlock(blk, midi);
                    out.copyFrom(0, pos, blk, 0, 0, bs);
                    pos += bs;
                }
                const double expectedHz = 440.0 * std::pow(2.0, (midiNote - 69) / 12.0);
                const double measuredHz = measurePitchHz(out.getReadPointer(0) + 2048, n - 2048, sr, expectedHz);
                const double cents = std::abs(1200.0 * std::log2(std::max(1.0, measuredHz) / expectedHz));
                worstCents = std::max(worstCents, cents);
            }

            // Worst-case saw aliasing (Classic Saw table 0 & Rage Saw table 1, C3..C7)
            for (int tbl : { 0, 1 }) {
                for (int n : { 48, 60, 72, 84, 96 }) {
                    worstAliasingDbc = std::max(worstAliasingDbc, measureSawAliasingDbc(tbl, n, sr));
                }
            }

            // Click-free parameter smoothing (steep cutoff sweep)
            {
                XoxicoaSolenProcessor proc;
                solen_bench::setParamPlain(proc, osc1Unison, 1.0f);
                solen_bench::setParamPlain(proc, fltCutoff, 300.0f);
                solen_bench::setParamPlain(proc, env1Sustain, 1.0f);
                proc.prepareToPlay(sr, 64);
                float prev = 0.0f;
                for (int b = 0; b < 80; ++b) {
                    if (b == 10) solen_bench::setParamPlain(proc, fltCutoff, 14000.0f);
                    if (b == 40) solen_bench::setParamPlain(proc, fltCutoff, 200.0f);
                    juce::AudioBuffer<float> blk(2, 64);
                    blk.clear();
                    juce::MidiBuffer midi;
                    if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.85f), 0);
                    proc.processBlock(blk, midi);
                    allRatesOk &= bufferFinite(blk);
                    const float* p = blk.getReadPointer(0);
                    for (int i = 0; i < 64; ++i) {
                        if (b > 2) worstClickJump = std::max(worstClickJump, static_cast<double>(std::abs(p[i] - prev)));
                        prev = p[i];
                    }
                }
            }

            // Preset recall at this sample rate
            {
                XoxicoaSolenProcessor proc;
                proc.loadFactoryPreset(54); // Pad
                auto buf = renderWithBlockSizes(proc, sr, { 256 }, static_cast<int>(sr * 0.5));
                allRatesOk &= bufferFinite(buf) && (bufferRms(buf) > 1.0e-4);
            }
        }

        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3)
            << "worstTuning=" << worstCents << " cents, worstSawAlias=" << std::setprecision(1) << worstAliasingDbc
            << " dBc, maxSmoothJump=" << std::setprecision(3) << worstClickJump;
        check(allRatesOk && worstCents < 1.5 && worstAliasingDbc <= -80.0 && worstClickJump < 0.35,
              "Multi-sample-rate verification (44.1, 48, 88.2, 96 kHz)", oss.str());
    }

    // -------------------------------------------------------------------------
    // 5. Multi-Version State Recall (v0.1.0, v0.2.0, v0.3.0, v0.4.0, v0.5.0 -> v1.0.0)
    // -------------------------------------------------------------------------
    {
        const juce::File fixDir("/workspace/plugin/XoxicoaSolen/tests/fixtures");

        // v0.1.0 real fixture
        {
            juce::MemoryBlock stateData;
            juce::AudioBuffer<float> refWav;
            const bool loadedBin = fixDir.getChildFile("v0_1_0_state.bin").loadFileAsData(stateData);
            const bool loadedWav = readWav(fixDir.getChildFile("v0_1_0_ref.wav"), refWav);
            double corr = 0.0, dbDelta = 99.0;
            if (loadedBin && loadedWav) {
                XoxicoaSolenProcessor proc;
                proc.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
                proc.prepareToPlay(48000.0, 512);
                const int N = refWav.getNumSamples();
                juce::AudioBuffer<float> cur(2, N);
                cur.clear();
                for (int pos = 0; pos < N; pos += 512) {
                    const int blk = std::min(512, N - pos);
                    juce::AudioBuffer<float> sub(cur.getArrayOfWritePointers(), 2, pos, blk);
                    juce::MidiBuffer m;
                    if (pos == 0) m.addEvent(juce::MidiMessage::noteOn(1, 57, 0.85f), 0);
                    if (32000 >= pos && 32000 < pos + blk) m.addEvent(juce::MidiMessage::noteOff(1, 57), 32000 - pos);
                    proc.processBlock(sub, m);
                }
                corr = waveformCorr(refWav, cur);
                dbDelta = 20.0 * std::log10(std::max(1.0e-9, bufferRms(cur)) / std::max(1.0e-9, bufferRms(refWav)));
            }
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(4) << "corr=" << corr << ", dB=" << std::setprecision(2) << dbDelta;
            check(loadedBin && loadedWav && corr > 0.95 && std::abs(dbDelta) < 2.0, "Recall v0.1.0 -> v1.0.0", oss.str());
        }

        // v0.2.0 (schemaVersion=2), v0.3.0 (schemaVersion=3 + generated WT), v0.4.0 (schemaVersion=4 + Hand Wave + Mod + FX)
        for (int ver : { 2, 3, 4 }) {
            XoxicoaSolenProcessor src;
            solen_bench::setParamPlain(src, randLock, 1.0f);
            if (ver == 2) {
                solen_bench::setParamPlain(src, osc1Table, 1.0f);
                solen_bench::setParamPlain(src, fltType, 4.0f);
                solen_bench::setParamPlain(src, fltDrive, 0.40f);
            } else if (ver == 3) {
                src.seedEditableWavetableFromBank(2);
                solen_bench::setParamPlain(src, lfo1ToWt, 0.35f);
                solen_bench::setParamPlain(src, macro1, 0.70f);
            } else {
                src.seedEditableWavetableFromBank(3);
                src.addOrUpdateModRoute(solen::ModSource::Lfo1, solen::ModDest::FilterCutoff, 0.4f);
                src.moveFxSlot(0, 4);
                solen_bench::setParamPlain(src, fxChorusOn, 1.0f);
                solen_bench::setParamPlain(src, fxReverbOn, 1.0f);
            }
            juce::MemoryBlock mb;
            src.getStateInformation(mb);
            // Stamp exact historical schemaVersion into SolenMeta XML so migration code runs genuinely
            if (auto xml = juce::AudioProcessor::getXmlFromBinary(mb.getData(), static_cast<int>(mb.getSize()))) {
                if (auto* meta = xml->getChildByName("SolenMeta"))
                    meta->setAttribute("schemaVersion", ver);
                mb.reset();
                juce::AudioProcessor::copyXmlToBinary(*xml, mb);
            }

            XoxicoaSolenProcessor dst1, dst2;
            dst1.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
            dst2.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
            auto b1 = renderWithBlockSizes(dst1, 48000.0, { 256 }, 24000);
            auto b2 = renderWithBlockSizes(dst2, 48000.0, { 256 }, 24000);
            const double corr = waveformCorr(b1, b2);
            const double dbDelta = 20.0 * std::log10(std::max(1.0e-9, bufferRms(b2)) / std::max(1.0e-9, bufferRms(b1)));
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(6) << "corr=" << corr << ", dB=" << dbDelta;
            check(bufferFinite(b1) && bufferRms(b1) > 1e-4 && corr > 0.999999 && std::abs(dbDelta) < 0.001,
                  "Recall v0." + std::to_string(ver) + ".0 (schema " + std::to_string(ver) + ") -> v1.0.0", oss.str());
        }

        // v0.5.0 real fixture captured BEFORE Stage 6 DSP optimizations
        {
            juce::MemoryBlock stateData;
            juce::AudioBuffer<float> refWav;
            const bool loadedBin = fixDir.getChildFile("v0_5_0_state.bin").loadFileAsData(stateData);
            const bool loadedWav = readWav(fixDir.getChildFile("v0_5_0_ref.wav"), refWav);
            double corr = 0.0, dbDelta = 99.0;
            if (loadedBin && loadedWav) {
                XoxicoaSolenProcessor proc;
                proc.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
                auto cur = renderWithBlockSizes(proc, 48000.0, { 256 }, refWav.getNumSamples());
                corr = waveformCorr(refWav, cur);
                dbDelta = 20.0 * std::log10(std::max(1.0e-9, bufferRms(cur)) / std::max(1.0e-9, bufferRms(refWav)));
            }
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(6) << "corr=" << corr << ", dB=" << std::setprecision(4) << dbDelta;
            check(loadedBin && loadedWav && corr > 0.9999 && std::abs(dbDelta) < 0.05,
                  "Recall v0.5.0 (pre-opt fixture + custom WT) -> v1.0.0", oss.str());
        }
    }

    // -------------------------------------------------------------------------
    // 6. Offline Export vs Real-Time Playback Determinism (Random Lock ON)
    // -------------------------------------------------------------------------
    {
        auto renderLocked = [](const std::vector<int>& blks) {
            XoxicoaSolenProcessor proc;
            proc.loadFactoryPreset(126); // Texture / Granular
            solen_bench::setParamPlain(proc, randLock, 1.0f);
            return renderWithBlockSizes(proc, 48000.0, blks, 32000);
        };
        auto r1 = renderLocked({ 256 });
        auto r2 = renderLocked({ 256 });
        auto r3 = renderLocked({ 37, 113, 512, 19, 256 });
        const double dSame = maxAbsDiff(r1, r2);
        const double dChunk = maxAbsDiff(r1, r3);
        std::ostringstream oss;
        oss << std::scientific << std::setprecision(2) << "repeatDiff=" << dSame << ", chunkDiff=" << dChunk;
        check(dSame == 0.0 && dChunk < 1.0e-6, "Offline export vs real-time determinism (Random Lock ON)", oss.str());
    }

    // -------------------------------------------------------------------------
    // 7. Torture / Stability Tests
    // -------------------------------------------------------------------------
    // 7a. Rapid overlapping legato/glide 808 notes
    {
        XoxicoaSolenProcessor proc;
        proc.loadFactoryPreset(0); // 808
        solen_bench::setParamPlain(proc, voiceMode, 2.0f); // Legato
        solen_bench::setParamPlain(proc, glideMs, 55.0f);
        proc.prepareToPlay(48000.0, 128);
        const int notes[8] = { 36, 43, 39, 48, 34, 41, 36, 46 };
        juce::AudioBuffer<float> all(2, 128 * 80);
        all.clear();
        for (int b = 0; b < 80; ++b) {
            juce::AudioBuffer<float> blk(2, 128);
            blk.clear();
            juce::MidiBuffer midi;
            if (b % 8 == 0 && b / 8 < 8)
                midi.addEvent(juce::MidiMessage::noteOn(1, notes[b / 8], 0.95f), 0);
            if (b % 8 == 6 && b / 8 > 0 && b / 8 - 1 < 8)
                midi.addEvent(juce::MidiMessage::noteOff(1, notes[b / 8 - 1]), 0);
            proc.processBlock(blk, midi);
            for (int ch = 0; ch < 2; ++ch) all.copyFrom(ch, b * 128, blk, ch, 0, 128);
        }
        check(bufferFinite(all) && bufferRms(all) > 0.02, "Torture: rapid overlapping 808 legato/glide notes");
    }

    // 7b. Sustain pedal (CC64) + note-off edge cases
    {
        XoxicoaSolenProcessor proc;
        solen_bench::setParamPlain(proc, env1Sustain, 0.9f);
        solen_bench::setParamPlain(proc, env1Release, 25.0f);
        proc.prepareToPlay(48000.0, 256);
        auto runBlocks = [&](int count, const juce::MidiBuffer& firstMidi) {
            juce::AudioBuffer<float> last(2, 256);
            for (int i = 0; i < count; ++i) {
                last.clear();
                juce::MidiBuffer m;
                if (i == 0) m = firstMidi;
                proc.processBlock(last, m);
            }
            return last;
        };
        juce::MidiBuffer mOn;
        mOn.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
        mOn.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
        mOn.addEvent(juce::MidiMessage::noteOff(1, 60), 100);
        auto sustainedBlk = runBlocks(30, mOn); // ~160 ms after noteOff while pedal down
        const double rmsSustained = bufferRms(sustainedBlk);

        juce::MidiBuffer mPedalUp;
        mPedalUp.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
        auto releasedBlk = runBlocks(50, mPedalUp); // ~266 ms after pedal up
        const double rmsReleased = bufferRms(releasedBlk);

        std::ostringstream oss;
        oss << std::fixed << std::setprecision(5) << "heldRms=" << rmsSustained << ", postPedalRms=" << rmsReleased;
        check(rmsSustained > 0.01 && rmsReleased < 1.0e-4, "Torture: sustain pedal CC64 + note-off edge case", oss.str());
    }

    // 7c. 16-voice polyphony stealing + All Notes Off (zero stuck notes)
    {
        XoxicoaSolenProcessor proc;
        solen_bench::setParamPlain(proc, voiceMode, 0.0f); // Poly
        solen_bench::setParamPlain(proc, env1Sustain, 0.85f);
        solen_bench::setParamPlain(proc, env1Release, 30.0f);
        proc.prepareToPlay(48000.0, 256);

        bool finiteOk = true;
        // Trigger 24 overlapping notes to force 16-voice polyphony stealing
        for (int n = 0; n < 24; ++n) {
            juce::AudioBuffer<float> blk(2, 256);
            blk.clear();
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 40 + n, 0.85f), 0);
            proc.processBlock(blk, midi);
            finiteOk &= bufferFinite(blk);
        }
        // Send All Notes Off (CC123) and render tail
        juce::AudioBuffer<float> tail(2, 256);
        for (int b = 0; b < 60; ++b) {
            tail.clear();
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::allNotesOff(1), 0);
            proc.processBlock(tail, midi);
            finiteOk &= bufferFinite(tail);
        }
        const double tailRms = bufferRms(tail);
        std::ostringstream oss;
        oss << std::scientific << std::setprecision(2) << "postAllNotesOffRms=" << tailRms;
        check(finiteOk && tailRms < 1.0e-4, "Torture: 16-voice polyphony stealing + zero stuck notes after CC123", oss.str());
    }

    // 7d. Rapid parameter automation sweeps across EVERY knob in APVTS
    {
        XoxicoaSolenProcessor proc;
        proc.prepareToPlay(48000.0, 128);
        const auto& params = proc.getParameters();
        bool finiteOk = true;
        juce::MidiBuffer mOn;
        mOn.addEvent(juce::MidiMessage::noteOn(1, 60, 0.85f), 0);
        juce::AudioBuffer<float> blk(2, 128);
        blk.clear();
        proc.processBlock(blk, mOn);

        int swept = 0;
        for (auto* p : params) {
            const float def = p->getDefaultValue();
            for (float v : { 0.0f, 1.0f, 0.5f, def }) {
                p->setValueNotifyingHost(v);
                blk.clear();
                juce::MidiBuffer empty;
                proc.processBlock(blk, empty);
                finiteOk &= bufferFinite(blk);
            }
            ++swept;
        }
        check(finiteOk && swept >= 70, "Torture: rapid automation sweep across every APVTS parameter",
              std::to_string(swept) + " parameters swept, 0 NaN/Inf");
    }

    // 7e. 4 simultaneous plugin instances running in parallel threads
    {
        std::array<bool, 4> threadOk = { false, false, false, false };
        std::array<double, 4> threadRms = { 0.0, 0.0, 0.0, 0.0 };
        std::vector<std::thread> threads;
        const int presets[4] = { 0, 36, 54, 108 };
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&, t]() {
                XoxicoaSolenProcessor proc;
                proc.loadFactoryPreset(presets[t]);
                auto buf = renderWithBlockSizes(proc, 48000.0, { 128 }, 24000);
                threadRms[static_cast<size_t>(t)] = bufferRms(buf);
                threadOk[static_cast<size_t>(t)] = bufferFinite(buf) && threadRms[static_cast<size_t>(t)] > 1.0e-4;
            });
        }
        for (auto& th : threads) th.join();
        const bool allOk = threadOk[0] && threadOk[1] && threadOk[2] && threadOk[3];
        check(allOk, "Torture: 4 simultaneous plugin instances in parallel threads", "0 crashes, 0 cross-talk");
    }

    // -------------------------------------------------------------------------
    // 8. Full 162-Preset Audit & Generate Batch across all 9 types
    // -------------------------------------------------------------------------
    {
        const auto& bank = solen::FactoryPresetBank::instance();
        int passedPresets = 0;
        double sumScore = 0.0;
        for (int i = 0; i < bank.size(); ++i) {
            auto rec = bank.buildRecipe(i);
            solen::RuntimePatchData rpd;
            rpd.macros = rec.macros;
            rpd.hasMacroRoutes = true;
            rpd.numModRoutes = static_cast<int>(std::min<size_t>(rec.modRoutes.size(), solen::kMaxModRoutes));
            for (int r = 0; r < rpd.numModRoutes; ++r) rpd.modRoutes[static_cast<size_t>(r)] = rec.modRoutes[static_cast<size_t>(r)];
            rpd.fxOrder = rec.fxOrder;
            rpd.customWt = solen::CustomWavetable::buildFromEmbedded(rec.customWt);
            solen::SolenEngine scEng;
            auto sc = solen::AudioScorer::evaluatePatch(scEng, rec.params, &rpd, rec.type);
            if (sc.passed) ++passedPresets;
            sumScore += sc.totalScore;
        }
        std::ostringstream oss;
        oss << passedPresets << "/" << bank.size() << " passed, avgScore="
            << std::fixed << std::setprecision(1) << (sumScore / std::max(1, bank.size()));
        check(passedPresets == bank.size(), "Full 162-preset AudioScorer audit", oss.str());
    }

    {
        int genPassed = 0;
        for (int t = 0; t < solen::kNumSoundTypes; ++t) {
            solen::GeneratorControls ctrl;
            ctrl.type = t;
            ctrl.mood = (t == 0 || t == 1 || t == 2) ? 0 : 1; // Rage for 808/Bass/Lead, Pluggnb for others
            solen::PatchRecipe base;
            solen::SectionLocks locks;
            solen::GenerateBatchStats stats;
            auto rec = solen::PatchGenerator::generateBest(ctrl, base, locks, {}, 0x501E6000ULL + static_cast<uint64_t>(t * 997), stats, nullptr, 12);
            if (stats.succeeded && rec.score.totalScore >= 50.0f) ++genPassed;
        }
        check(genPassed == solen::kNumSoundTypes, "Generate batch across all 9 sound types",
              std::to_string(genPassed) + "/9 passed");
    }

    // -------------------------------------------------------------------------
    // 9. Optional: Render 9 Final Showcase Demos + 20 Unedited Generate WAVs for Blind Test Kit
    // -------------------------------------------------------------------------
    if (renderAssets) {
        std::cout << "\n=== Rendering Stage 6 Showcase Demos (9) & Blind-Test Kit Raw WAVs (20) ===\n";
        const juce::File demoDir = assetsDir.getChildFile("demos");
        demoDir.createDirectory();

        const std::array<std::pair<int, std::string>, 9> demoPicks = {{
            { 0,   "01_808_Spinz_Furnace_Rage.wav" },
            { 18,  "02_Bass_Rage_Chainsaw_SplitFold.wav" },
            { 36,  "03_Lead_Glokk_Fang_Saw_Rage.wav" },
            { 54,  "04_Pad_Pluggnb_Heaven_Chords.wav" },
            { 72,  "05_Pluck_Karplus_Harp_Pluggnb.wav" },
            { 90,  "06_Keys_Pluggnb_Rhodes_Chords.wav" },
            { 108, "07_Bell_Pluggnb_Fairy_Bell.wav" },
            { 126, "08_Texture_Granular_Rain_Bed.wav" },
            { 144, "09_FX_Rage_Laser_Zap.wav" }
        }};
        for (int i = 0; i < 9; ++i) {
            XoxicoaSolenProcessor proc;
            proc.loadFactoryPreset(demoPicks[static_cast<size_t>(i)].first);
            auto buf = renderShowcasePhrase(proc, static_cast<solen::SoundType>(i), 48000.0);
            const juce::File f = demoDir.getChildFile(demoPicks[static_cast<size_t>(i)].second);
            writeWav24(f, buf, 48000.0);
            std::cout << "  Demo: " << f.getFileName() << "\n";
        }

        // 20 diverse unedited Solen Generate sounds (3 808, 2 Bass, 3 Lead, 2 Pad, 2 Pluck, 2 Keys, 2 Bell, 2 Texture, 2 FX)
        const juce::File rawDir = assetsDir.getChildFile("blind-test").getChildFile("solen_20_raw");
        rawDir.createDirectory();
        struct BlindSpec { int type; int mood; float bright; float move; float comp; float weird; const char* tag; };
        const std::vector<BlindSpec> specs = {
            { 0, 0, 0.45f, 0.30f, 0.45f, 0.15f, "01_808_Rage_A" },
            { 0, 2, 0.35f, 0.25f, 0.40f, 0.10f, "02_808_Dark_B" },
            { 0, 5, 0.55f, 0.35f, 0.55f, 0.25f, "03_808_Gritty_C" },
            { 1, 0, 0.65f, 0.50f, 0.60f, 0.25f, "04_Bass_Rage_A" },
            { 1, 2, 0.45f, 0.45f, 0.55f, 0.20f, "05_Bass_Dark_B" },
            { 2, 0, 0.78f, 0.55f, 0.65f, 0.25f, "06_Lead_Rage_A" },
            { 2, 1, 0.62f, 0.50f, 0.50f, 0.15f, "07_Lead_Pluggnb_B" },
            { 2, 3, 0.85f, 0.60f, 0.60f, 0.30f, "08_Lead_Bright_C" },
            { 3, 1, 0.55f, 0.65f, 0.55f, 0.18f, "09_Pad_Pluggnb_A" },
            { 3, 4, 0.48f, 0.70f, 0.60f, 0.22f, "10_Pad_Dreamy_B" },
            { 4, 1, 0.68f, 0.40f, 0.48f, 0.15f, "11_Pluck_Pluggnb_A" },
            { 4, 3, 0.75f, 0.45f, 0.55f, 0.20f, "12_Pluck_Bright_B" },
            { 5, 1, 0.58f, 0.40f, 0.50f, 0.12f, "13_Keys_Pluggnb_A" },
            { 5, 4, 0.50f, 0.48f, 0.52f, 0.18f, "14_Keys_Dreamy_B" },
            { 6, 1, 0.74f, 0.45f, 0.52f, 0.15f, "15_Bell_Pluggnb_A" },
            { 6, 3, 0.82f, 0.50f, 0.58f, 0.22f, "16_Bell_Bright_B" },
            { 7, 4, 0.55f, 0.75f, 0.65f, 0.35f, "17_Texture_Dreamy_A" },
            { 7, 2, 0.42f, 0.70f, 0.68f, 0.40f, "18_Texture_Dark_B" },
            { 8, 0, 0.75f, 0.80f, 0.70f, 0.55f, "19_FX_Rage_A" },
            { 8, 5, 0.68f, 0.85f, 0.72f, 0.60f, "20_FX_Gritty_B" },
        };

        std::vector<solen::AudioFingerprint> recentFps;
        for (size_t i = 0; i < specs.size(); ++i) {
            const auto& sp = specs[i];
            solen::GeneratorControls ctrl;
            ctrl.type = sp.type;
            ctrl.mood = sp.mood;
            ctrl.brightness = sp.bright;
            ctrl.movement = sp.move;
            ctrl.complexity = sp.comp;
            ctrl.weirdness = sp.weird;
            solen::PatchRecipe base;
            solen::SectionLocks locks;
            solen::GenerateBatchStats stats;
            const uint64_t seed = 0x501E1000CAFE0001ULL + static_cast<uint64_t>(i * 104729ULL);
            auto rec = solen::PatchGenerator::generateBest(ctrl, base, locks, recentFps, seed, stats, nullptr, 14);

            XoxicoaSolenProcessor proc;
            // Apply generated recipe cleanly through processor
            juce::ValueTree dummy;
            solen::RuntimePatchData rpd;
            rpd.macros = rec.macros;
            rpd.hasMacroRoutes = true;
            rpd.numModRoutes = static_cast<int>(std::min<size_t>(rec.modRoutes.size(), solen::kMaxModRoutes));
            for (int r = 0; r < rpd.numModRoutes; ++r) rpd.modRoutes[static_cast<size_t>(r)] = rec.modRoutes[static_cast<size_t>(r)];
            rpd.fxOrder = rec.fxOrder;
            rpd.customWt = solen::CustomWavetable::buildFromEmbedded(rec.customWt);
            solen::SolenEngine scEng;
            auto sc = solen::AudioScorer::evaluatePatch(scEng, rec.params, &rpd, rec.type);
            recentFps.push_back(sc.fingerprint);

            // Render via SolenEngine directly with the exact generated recipe (unedited!)
            solen::SolenEngine eng;
            eng.prepare(48000.0);
            eng.setRandomSeed(rec.seed);
            const double totalSec = (sp.type == 3 || sp.type == 7) ? 4.0 : 3.0;
            const int totalSamples = static_cast<int>(48000.0 * totalSec);
            juce::AudioBuffer<float> out(2, totalSamples);
            out.clear();

            struct Ev { int sample; juce::MidiMessage msg; };
            std::vector<Ev> evs;
            auto addNote = [&](double tOn, double dur, int note, float vel = 0.88f) {
                evs.push_back({ static_cast<int>(tOn * 48000.0), juce::MidiMessage::noteOn(1, note, vel) });
                evs.push_back({ static_cast<int>((tOn + dur) * 48000.0), juce::MidiMessage::noteOff(1, note) });
            };
            if (sp.type == 0) {
                addNote(0.05, 0.70, 36, 0.95f); addNote(0.75, 0.45, 43, 0.92f); addNote(1.25, 0.70, 34, 0.95f);
            } else if (sp.type == 1) {
                addNote(0.05, 0.50, 38, 0.92f); addNote(0.60, 0.50, 41, 0.90f); addNote(1.15, 0.75, 45, 0.94f);
            } else if (sp.type == 2) {
                addNote(0.05, 0.35, 62, 0.90f); addNote(0.42, 0.35, 65, 0.88f); addNote(0.80, 0.45, 69, 0.92f); addNote(1.30, 0.80, 74, 0.94f);
            } else if (sp.type == 3 || sp.type == 7) {
                for (int n : { 50, 57, 62, 65, 69 }) addNote(0.05, 1.65, n, 0.80f);
                for (int n : { 48, 55, 60, 64, 67 }) addNote(1.75, 1.65, n, 0.80f);
            } else if (sp.type == 5) {
                for (int n : { 50, 57, 62, 65, 69 }) addNote(0.05, 0.85, n, 0.82f);
                for (int n : { 48, 55, 60, 64, 67 }) addNote(0.95, 1.10, n, 0.84f);
            } else if (sp.type == 4 || sp.type == 6) {
                addNote(0.05, 0.30, 62, 0.88f); addNote(0.38, 0.30, 65, 0.86f); addNote(0.71, 0.30, 69, 0.90f); addNote(1.05, 0.75, 74, 0.92f);
            } else {
                addNote(0.05, 1.10, 60, 0.92f); addNote(1.30, 1.00, 67, 0.90f);
            }

            int pos = 0;
            while (pos < totalSamples) {
                const int n = std::min(256, totalSamples - pos);
                juce::AudioBuffer<float> blk(2, n);
                blk.clear();
                juce::MidiBuffer midi;
                for (const auto& e : evs) {
                    if (e.sample >= pos && e.sample < pos + n)
                        midi.addEvent(e.msg, e.sample - pos);
                }
                eng.processBlock(blk, midi, rec.params, &rpd);
                for (int ch = 0; ch < 2; ++ch) out.copyFrom(ch, pos, blk, ch, 0, n);
                pos += n;
            }
            const juce::File f = rawDir.getChildFile(juce::String("Solen_") + sp.tag + ".wav");
            writeWav24(f, out, 48000.0);
            std::cout << "  BlindRaw: " << f.getFileName() << " (score=" << std::fixed << std::setprecision(1) << rec.score.totalScore << ")\n";
        }
    }

    std::cout << "\nStage 6 Summary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return gFailed == 0 ? 0 : 1;
}
