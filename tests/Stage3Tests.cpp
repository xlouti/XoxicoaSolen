#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

using namespace solen;

namespace {

int gFailures = 0;

void check(bool cond, const std::string& msg)
{
    if (!cond) {
        std::cerr << "[FAIL] " << msg << std::endl;
        ++gFailures;
    } else {
        std::cout << "[PASS] " << msg << std::endl;
    }
}

double computeCorrelation(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    const int n = std::min(a.getNumSamples(), b.getNumSamples());
    double dot = 0.0, ea = 0.0, eb = 0.0;
    const float* pa = a.getReadPointer(0);
    const float* pb = b.getReadPointer(0);
    for (int i = 0; i < n; ++i) {
        dot += static_cast<double>(pa[i]) * pb[i];
        ea  += static_cast<double>(pa[i]) * pa[i];
        eb  += static_cast<double>(pb[i]) * pb[i];
    }
    if (ea < 1.0e-12 || eb < 1.0e-12) return 0.0;
    return dot / std::sqrt(ea * eb);
}

double computeRmsDb(const juce::AudioBuffer<float>& b)
{
    const int n = b.getNumSamples();
    double sum = 0.0;
    const float* p = b.getReadPointer(0);
    for (int i = 0; i < n; ++i) sum += static_cast<double>(p[i]) * p[i];
    return 20.0 * std::log10(std::max(1.0e-9, std::sqrt(sum / std::max(1, n))));
}

juce::AudioBuffer<float> renderProcessorNote(XoxicoaSolenProcessor& proc, int midiNote, double sr, int holdSamples, int totalSamples)
{
    proc.prepareToPlay(sr, 256);
    juce::AudioBuffer<float> buf(2, totalSamples);
    buf.clear();
    const int block = 256;
    for (int pos = 0; pos < totalSamples; pos += block) {
        const int n = std::min(block, totalSamples - pos);
        juce::AudioBuffer<float> sub(buf.getArrayOfWritePointers(), 2, pos, n);
        juce::MidiBuffer midi;
        if (pos == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, midiNote, 0.90f), 0);
        if (holdSamples >= pos && holdSamples < pos + n)
            midi.addEvent(juce::MidiMessage::noteOff(1, midiNote), holdSamples - pos);
        proc.processBlock(sub, midi);
    }
    return buf;
}

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::cout << "=== Xoxicoa Solen v0.3.0 (Stage 3) Real Test Suite ===" << std::endl;

    // -------------------------------------------------------------------------
    // 1. Deliberately Bad Sound Scorer Rejection Tests (must catch every class)
    // -------------------------------------------------------------------------
    {
        const double sr = AudioScorer::kScoreSampleRate;
        const int n = static_cast<int>(sr * 0.5);
        constexpr double kTwoPi = 6.28318530717958647692;

        // 1a. Silent
        juce::AudioBuffer<float> silent(2, n);
        silent.clear();
        auto rSilent = AudioScorer::scoreSingleBuffer(silent, SoundType::Lead, 60, sr);
        check(!rSilent.passed && rSilent.rejectReason == RejectReason::Silent, "Scorer catches Silent buffer");

        // 1b. Clipping
        juce::AudioBuffer<float> clip(2, n);
        for (int i = 0; i < n; ++i) {
            const float s = (std::sin(kTwoPi * 261.63 * i / sr) >= 0.0) ? 1.0f : -1.0f;
            clip.setSample(0, i, s);
            clip.setSample(1, i, s);
        }
        auto rClip = AudioScorer::scoreSingleBuffer(clip, SoundType::Lead, 60, sr);
        check(!rClip.passed && rClip.rejectReason == RejectReason::Clipping, "Scorer catches Clipping buffer");

        // 1c. Detuned (+160 cents sharp from A4 = 440.0 Hz -> ~482.7 Hz)
        juce::AudioBuffer<float> detuned(2, n);
        const double badFreq = 440.0 * std::pow(2.0, 160.0 / 1200.0);
        for (int i = 0; i < n; ++i) {
            const float env = std::min(1.0f, static_cast<float>(i) / 400.0f);
            const float s = 0.4f * env * static_cast<float>(std::sin(kTwoPi * badFreq * i / sr));
            detuned.setSample(0, i, s);
            detuned.setSample(1, i, s);
        }
        auto rDet = AudioScorer::scoreSingleBuffer(detuned, SoundType::Lead, 69, sr);
        check(!rDet.passed && rDet.rejectReason == RejectReason::Detuned,
              "Scorer catches Detuned buffer (+160 ct, measured err=" + std::to_string(rDet.tuningCentsError) + " ct)");

        // 1d. Harsh (ear-piercing 7.5 kHz screech)
        juce::AudioBuffer<float> harsh(2, n);
        for (int i = 0; i < n; ++i) {
            const float env = std::min(1.0f, static_cast<float>(i) / 400.0f);
            const float s = 0.35f * env * static_cast<float>(std::sin(kTwoPi * 7500.0 * i / sr) * 0.9 + 0.1 * std::sin(kTwoPi * 261.63 * i / sr));
            harsh.setSample(0, i, s);
            harsh.setSample(1, i, s);
        }
        auto rHarsh = AudioScorer::scoreSingleBuffer(harsh, SoundType::Lead, 60, sr);
        check(!rHarsh.passed && rHarsh.rejectReason == RejectReason::Harsh,
              "Scorer catches Harsh buffer (harshRatio=" + std::to_string(rHarsh.harshnessRatio) + ")");

        // 1e. Muddy (in-tune F1=43.65 Hz 808 bloated with heavy 218.27 Hz + 261.92 Hz box mud)
        juce::AudioBuffer<float> muddy(2, n);
        const double f1 = 440.0 * std::pow(2.0, (41.0 - 69.0) / 12.0); // F1 = 43.6535 Hz
        for (int i = 0; i < n; ++i) {
            const float env = std::min(1.0f, static_cast<float>(i) / 400.0f);
            const float s = 0.35f * env * static_cast<float>(
                0.35 * std::sin(kTwoPi * f1 * i / sr) +
                0.65 * std::sin(kTwoPi * (3.0 * f1) * i / sr) +
                0.55 * std::sin(kTwoPi * (4.0 * f1) * i / sr));
            muddy.setSample(0, i, s);
            muddy.setSample(1, i, s);
        }
        auto rMud = AudioScorer::scoreSingleBuffer(muddy, SoundType::S808, 41, sr);
        check(!rMud.passed && rMud.rejectReason == RejectReason::Muddy,
              "Scorer catches Muddy 808 buffer (mudRatio=" + std::to_string(rMud.mudRatio) + ")");

        // 1f. Clicks (sudden polarity pop mid-note)
        juce::AudioBuffer<float> clickBuf(2, n);
        for (int i = 0; i < n; ++i) {
            const float env = std::min(1.0f, static_cast<float>(i) / 400.0f);
            float s = 0.35f * env * static_cast<float>(std::sin(kTwoPi * 261.63 * i / sr));
            if (i == n / 2) s = 0.85f;
            if (i == n / 2 + 1) s = -0.85f;
            clickBuf.setSample(0, i, s);
            clickBuf.setSample(1, i, s);
        }
        auto rClick = AudioScorer::scoreSingleBuffer(clickBuf, SoundType::Lead, 60, sr);
        check(!rClick.passed && rClick.rejectReason == RejectReason::Clicks,
              "Scorer catches Clicking buffer (clickMetric=" + std::to_string(rClick.clickMetric) + ")");

        // 1g. NaN
        juce::AudioBuffer<float> nanBuf(2, n);
        nanBuf.clear();
        nanBuf.setSample(0, 100, std::numeric_limits<float>::quiet_NaN());
        auto rNan = AudioScorer::scoreSingleBuffer(nanBuf, SoundType::Lead, 60, sr);
        check(!rNan.passed && rNan.rejectReason == RejectReason::NaNOrInf, "Scorer catches NaN buffer");
    }

    // -------------------------------------------------------------------------
    // 2. Batch Generation: 50 sounds per type (450 sounds total across 9 types)
    // -------------------------------------------------------------------------
    std::cout << "\n--- Batch Generation (50 sounds x 9 types = 450 sounds) ---" << std::endl;
    struct TypeSummary {
        int soundsSucceeded = 0;
        int candTried = 0;
        int candPassed = 0;
        int candRejected = 0;
        int nearDups = 0;
        double sumTuning = 0.0;
        double maxTuning = 0.0;
        double sumRms = 0.0;
        double sumPeak = 0.0;
        double sumScore = 0.0;
        double sumMs = 0.0;
        double maxMs = 0.0;
    };
    std::array<TypeSummary, kNumSoundTypes> summaries{};

    // Also keep 1 unedited demo sound per type to render into stage3/demos/
    std::array<PatchRecipe, kNumSoundTypes> demoPatches{};

    for (int t = 0; t < kNumSoundTypes; ++t) {
        std::vector<AudioFingerprint> recentFps;
        PatchRecipe dummyLocked;
        SectionLocks noLocks;

        for (int k = 0; k < 50; ++k) {
            GeneratorControls c;
            c.type = t;
            c.mood = k % kNumSoundMoods;
            c.brightness = 0.25f + 0.60f * (static_cast<float>((k * 7) % 10) / 9.0f);
            c.movement   = 0.20f + 0.65f * (static_cast<float>((k * 5) % 10) / 9.0f);
            c.complexity = 0.25f + 0.65f * (static_cast<float>((k * 3) % 10) / 9.0f);
            c.weirdness  = 0.10f + 0.50f * (static_cast<float>((k * 11) % 10) / 9.0f);

            const uint64_t seed = 0x300000000ULL + static_cast<uint64_t>(t) * 100000ULL + static_cast<uint64_t>(k) * 9973ULL;
            GenerateBatchStats st;
            auto winner = PatchGenerator::generateBest(c, dummyLocked, noLocks, recentFps, seed, st, nullptr, 10);

            auto& S = summaries[static_cast<size_t>(t)];
            S.candTried += st.candidatesTried;
            S.candPassed += st.candidatesPassed;
            S.candRejected += st.candidatesRejected;
            S.nearDups += st.nearDupRejected;
            S.sumMs += st.elapsedMs;
            S.maxMs = std::max(S.maxMs, st.elapsedMs);

            if (st.succeeded) {
                ++S.soundsSucceeded;
                S.sumTuning += winner.score.tuningCentsError;
                S.maxTuning = std::max(S.maxTuning, static_cast<double>(winner.score.tuningCentsError));
                S.sumRms += winner.score.rmsDb;
                S.sumPeak += winner.score.peakDb;
                S.sumScore += winner.score.totalScore;
                if (winner.score.fingerprint.valid) {
                    recentFps.push_back(winner.score.fingerprint);
                    if (recentFps.size() > 32) recentFps.erase(recentFps.begin());
                }
                // Save sound #0 (Rage) for 808/Bass/Lead/FX and sound #1 (Pluggnb) for Pad/Pluck/Keys/Bell/Texture as unedited demo
                const int pickIdx = (t == 0 || t == 1 || t == 2 || t == 8) ? 0 : 1;
                if (k == pickIdx)
                    demoPatches[static_cast<size_t>(t)] = winner;
            }
        }

        const auto& S = summaries[static_cast<size_t>(t)];
        const double passRate = 100.0 * S.candPassed / std::max(1, S.candTried);
        const double dupRate  = 100.0 * S.nearDups / std::max(1, S.candTried);
        std::cout << std::fixed << std::setprecision(1)
                  << "Type " << std::setw(7) << soundTypeName(static_cast<SoundType>(t))
                  << " | ok=" << S.soundsSucceeded << "/50"
                  << " | candPass=" << passRate << "% (" << S.candPassed << "/" << S.candTried << ")"
                  << " | nearDup=" << dupRate << "%"
                  << " | meanTune=" << (S.sumTuning / std::max(1, S.soundsSucceeded)) << "ct"
                  << " | meanRMS=" << (S.sumRms / std::max(1, S.soundsSucceeded)) << "dB"
                  << " | meanPeak=" << (S.sumPeak / std::max(1, S.soundsSucceeded)) << "dB"
                  << " | meanScore=" << (S.sumScore / std::max(1, S.soundsSucceeded))
                  << " | meanMs=" << (S.sumMs / 50.0) << "ms (max " << S.maxMs << "ms)"
                  << std::endl;

        check(S.soundsSucceeded >= 48, std::string("Batch success >= 48/50 for ") + soundTypeName(static_cast<SoundType>(t)));
    }

    // -------------------------------------------------------------------------
    // 3. Exact State Recall Including Generated Custom Wavetable
    // -------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor p1;
        GeneratorControls c;
        c.type = static_cast<int>(SoundType::Lead);
        c.mood = static_cast<int>(SoundMood::Rage);
        p1.setGeneratorControls(c);
        auto st = p1.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0xABCD1234ULL);
        check(st.succeeded, "Sync Generate succeeded for state recall test");

        auto refBuf = renderProcessorNote(p1, 60, 48000.0, 24000, 36000);
        juce::MemoryBlock stateBin;
        p1.getStateInformation(stateBin);

        XoxicoaSolenProcessor p2;
        p2.setStateInformation(stateBin.getData(), static_cast<int>(stateBin.getSize()));
        auto recBuf = renderProcessorNote(p2, 60, 48000.0, 24000, 36000);

        const double corr = computeCorrelation(refBuf, recBuf);
        const double dbDiff = std::abs(computeRmsDb(refBuf) - computeRmsDb(recBuf));
        check(corr > 0.99999 && dbDiff < 0.01,
              "Exact state recall with embedded custom wavetable (corr=" + std::to_string(corr) + ", diff=" + std::to_string(dbDiff) + " dB)");
    }

    // -------------------------------------------------------------------------
    // 4. WAV Export Matches Live Playback
    // -------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor proc;
        GeneratorControls c;
        c.type = static_cast<int>(SoundType::S808);
        c.mood = static_cast<int>(SoundMood::Rage);
        proc.setGeneratorControls(c);
        proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x80808080ULL);

        const juce::File tmpWav = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("solen_export_verify.wav");
        const bool exported = proc.exportCurrentSoundToFile(tmpWav, 48000.0);
        check(exported && tmpWav.existsAsFile(), "WAV export succeeded (48kHz/24-bit)");

        // Read back WAV and compare against live processBlock render of exact same 808 note (F1=41, hold 1.8s, tail 1.0s)
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(tmpWav));
        check(reader != nullptr && reader->sampleRate == 48000.0 && reader->bitsPerSample == 24, "Exported WAV is 48kHz / 24-bit");
        if (reader) {
            juce::AudioBuffer<float> wavBuf(2, static_cast<int>(reader->lengthInSamples));
            reader->read(&wavBuf, 0, static_cast<int>(reader->lengthInSamples), 0, true, true);
            auto liveBuf = renderProcessorNote(proc, 41, 48000.0, static_cast<int>(1.8 * 48000.0), static_cast<int>(2.8 * 48000.0));
            const double corr = computeCorrelation(wavBuf, liveBuf);
            const double dbDiff = std::abs(computeRmsDb(wavBuf) - computeRmsDb(liveBuf));
            check(corr > 0.9999 && dbDiff < 0.05,
                  "Exported WAV matches live playback (corr=" + std::to_string(corr) + ", diff=" + std::to_string(dbDiff) + " dB)");
        }
        tmpWav.deleteFile();
    }

    // -------------------------------------------------------------------------
    // 5. Undo / Redo, Section Locks, Mutate, Breed, More Like This, Favorites
    // -------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor proc;
        GeneratorControls c;
        c.type = static_cast<int>(SoundType::Pluck);
        c.mood = static_cast<int>(SoundMood::Pluggnb);
        proc.setGeneratorControls(c);

        proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x11110001ULL);
        const auto snapA = proc.captureCurrentRecipe();
        proc.setBreedSlotBFromCurrent();

        proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x22220002ULL);
        const auto snapB = proc.captureCurrentRecipe();
        check(snapA.seed != snapB.seed && proc.canUndo(), "Generate A -> B updates state and enables Undo");

        proc.undo();
        const auto afterUndo = proc.captureCurrentRecipe();
        check(afterUndo.seed == snapA.seed && std::abs(afterUndo.params.fltCutoffHz - snapA.params.fltCutoffHz) < 0.1f,
              "Undo restores exact patch A");

        proc.redo();
        const auto afterRedo = proc.captureCurrentRecipe();
        check(afterRedo.seed == snapB.seed && std::abs(afterRedo.params.fltCutoffHz - snapB.params.fltCutoffHz) < 0.1f,
              "Redo restores exact patch B");

        // Section Locks test: lock OSC & FILTER, run Generate, confirm OSC & FILTER unchanged
        SectionLocks locks;
        locks.osc = true;
        locks.filter = true;
        proc.setSectionLocks(locks);
        const auto beforeLockGen = proc.captureCurrentRecipe();
        proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x33330003ULL);
        const auto afterLockGen = proc.captureCurrentRecipe();
        check(std::abs(afterLockGen.params.fltCutoffHz - beforeLockGen.params.fltCutoffHz) < 0.1f &&
              afterLockGen.params.osc1Unison == beforeLockGen.params.osc1Unison &&
              afterLockGen.customWt.samples == beforeLockGen.customWt.samples,
              "Section Locks preserve locked OSC (including custom WT) and FILTER across Generate");

        // Unlock and verify Mutate, Breed, More Like This, Favorites
        proc.setSectionLocks({});
        auto stMut = proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Mutate, 0x44440004ULL);
        auto stBrd = proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Breed, 0x55550005ULL);
        auto stMlt = proc.runSyncAction(XoxicoaSolenProcessor::GenAction::MoreLikeThis, 0x66660006ULL);
        check(stMut.succeeded && stBrd.succeeded && stMlt.succeeded, "Mutate, Breed, and More Like This all succeed");

        proc.toggleFavoriteCurrent();
        check(proc.isCurrentFavorite() && !proc.getHistoryAndFavorites().empty(), "Favorites & History populated cleanly");
    }

    // -------------------------------------------------------------------------
    // 6. All 4 Named Macros Are Audible
    // -------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor proc;
        GeneratorControls c;
        c.type = static_cast<int>(SoundType::Lead);
        c.mood = static_cast<int>(SoundMood::Rage);
        proc.setGeneratorControls(c);
        proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x77770007ULL);

        const char* macroIds[4] = { ParamID::macro1, ParamID::macro2, ParamID::macro3, ParamID::macro4 };
        const auto extra = proc.getExtraState();
        int audibleCount = 0;
        for (int m = 0; m < 4; ++m) {
            auto* p = proc.getAPVTS().getParameter(macroIds[m]);
            p->setValueNotifyingHost(0.0f);
            auto bLo = renderProcessorNote(proc, 60, 48000.0, 12000, 18000);
            p->setValueNotifyingHost(1.0f);
            auto bHi = renderProcessorNote(proc, 60, 48000.0, 12000, 18000);
            p->setValueNotifyingHost(0.5f);

            double diffSq = 0.0;
            for (int i = 0; i < bLo.getNumSamples(); ++i) {
                const double d = static_cast<double>(bLo.getSample(0, i)) - bHi.getSample(0, i);
                diffSq += d * d;
            }
            const double diffRms = std::sqrt(diffSq / bLo.getNumSamples());
            if (diffRms > 0.005) ++audibleCount;
            std::cout << "  Macro " << (m + 1) << " (" << extra.macros[static_cast<size_t>(m)].name << "): diffRMS=" << diffRms << std::endl;
        }
        check(audibleCount == 4, "All 4 named macros are clearly audible (" + std::to_string(audibleCount) + "/4)");
    }

    // -------------------------------------------------------------------------
    // 7. Buffer Sizes (1..1024), Sample Rates (44.1..192 kHz), Stuck Notes, NaN
    // -------------------------------------------------------------------------
    {
        XoxicoaSolenProcessor proc;
        proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x99990009ULL);

        bool allClean = true;
        for (int bs : { 1, 7, 16, 64, 128, 256, 512, 1024 }) {
            proc.prepareToPlay(48000.0, bs);
            juce::AudioBuffer<float> b(2, bs);
            for (int blk = 0; blk < 40; ++blk) {
                b.clear();
                juce::MidiBuffer midi;
                if (blk == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.85f), 0);
                if (blk == 10) midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                proc.processBlock(b, midi);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < bs; ++i)
                        if (!std::isfinite(b.getSample(ch, i))) allClean = false;
            }
        }
        check(allClean, "Buffer sizes 1..1024 produce zero NaN/Inf");

        bool srClean = true;
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) {
            auto b = renderProcessorNote(proc, 60, sr, static_cast<int>(sr * 0.1), static_cast<int>(sr * 0.15));
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < b.getNumSamples(); ++i)
                    if (!std::isfinite(b.getSample(ch, i))) srClean = false;
        }
        check(srClean, "Sample rates 44.1..192 kHz produce zero NaN/Inf");

        // Mid-generation close safety & multi-instance safety
        const auto tClose0 = std::chrono::steady_clock::now();
        {
            XoxicoaSolenProcessor pA, pB, pC;
            pA.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Generate);
            pB.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Generate);
            pC.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Generate);
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            // Destructors run immediately mid-generation — must cancel cleanly and not hang!
        }
        const double closeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tClose0).count();
        check(closeMs < 500.0, "3 instances closed mid-generation without hang/crash (" + std::to_string(closeMs) + " ms)");
    }

    // -------------------------------------------------------------------------
    // 8. Prior-Version Recall (v0.1.0 fixture + v0.2.0 schema state)
    // -------------------------------------------------------------------------
    {
        const juce::File v1StateFile("/workspace/plugin/XoxicoaSolen/tests/fixtures/v0_1_0_state.bin");
        const juce::File v1RefWav("/workspace/plugin/XoxicoaSolen/tests/fixtures/v0_1_0_ref.wav");
        if (v1StateFile.existsAsFile() && v1RefWav.existsAsFile()) {
            juce::MemoryBlock mb;
            v1StateFile.loadFileAsData(mb);
            XoxicoaSolenProcessor proc;
            proc.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
            proc.prepareToPlay(48000.0, 512);
            juce::AudioBuffer<float> out(2, 48000);
            out.clear();
            for (int pos = 0; pos < 48000; pos += 512) {
                const int blk = std::min(512, 48000 - pos);
                juce::AudioBuffer<float> sub(out.getArrayOfWritePointers(), 2, pos, blk);
                juce::MidiBuffer m;
                if (pos == 0) m.addEvent(juce::MidiMessage::noteOn(1, 57, 0.85f), 0);
                if (32000 >= pos && 32000 < pos + blk) m.addEvent(juce::MidiMessage::noteOff(1, 57), 32000 - pos);
                proc.processBlock(sub, m);
            }

            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(v1RefWav));
            if (r) {
                juce::AudioBuffer<float> ref(2, static_cast<int>(r->lengthInSamples));
                r->read(&ref, 0, static_cast<int>(r->lengthInSamples), 0, true, true);
                const double corr = computeCorrelation(out, ref);
                check(corr > 0.95, "v0.1.0 saved state recalls cleanly (corr=" + std::to_string(corr) + ")");
            }
        }

        // v0.2.0 state check: create a state with schemaVersion=2, ensure Stage 3 mod/macros stay neutral
        XoxicoaSolenProcessor p2;
        if (auto* p = p2.getAPVTS().getParameter(ParamID::osc1Table)) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = p2.getAPVTS().getParameter(ParamID::osc1WtPos)) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
        auto stXml = p2.getAPVTS().copyState();
        juce::ValueTree meta("SolenMeta");
        meta.setProperty("schemaVersion", 2, nullptr);
        stXml.addChild(meta, -1, nullptr);
        juce::MemoryBlock v2Bin;
        if (auto xml = stXml.createXml())
            juce::AudioProcessor::copyXmlToBinary(*xml, v2Bin);

        XoxicoaSolenProcessor p3;
        p3.setStateInformation(v2Bin.getData(), static_cast<int>(v2Bin.getSize()));
        const auto ep = p3.readParams();
        check(ep.osc1WtSource == 0 && ep.lfo1ToWt == 0.0f && ep.lfo1ToCut == 0.0f && ep.env2ToWt == 0.0f,
              "v0.2.0 saved state recalls with Stage 3 mod neutral & Bank WT active");
    }

    // -------------------------------------------------------------------------
    // 9. CPU Benchmark (8 voices, HQ vs Eco, on this Linux server)
    // -------------------------------------------------------------------------
    {
        auto benchCpu = [](int qMode) -> double {
            XoxicoaSolenProcessor proc;
            proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0xC001C001ULL);
            if (auto* p = proc.getAPVTS().getParameter(ParamID::qualityMode))
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(qMode)));
            if (auto* p = proc.getAPVTS().getParameter(ParamID::voiceMode))
                p->setValueNotifyingHost(p->convertTo0to1(0.0f)); // Poly
            proc.prepareToPlay(48000.0, 512);

            juce::AudioBuffer<float> buf(2, 512);
            const int blocks = 200; // ~2.13 seconds of audio
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b) {
                buf.clear();
                juce::MidiBuffer midi;
                if (b == 0) {
                    for (int n = 0; n < 8; ++n)
                        midi.addEvent(juce::MidiMessage::noteOn(1, 48 + n * 3, 0.8f), 0);
                }
                proc.processBlock(buf, midi);
            }
            const double wallSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const double audioSec = static_cast<double>(blocks * 512) / 48000.0;
            return 100.0 * (wallSec / audioSec);
        };
        const double cpuHQ  = benchCpu(0);
        const double cpuEco = benchCpu(1);
        std::cout << std::fixed << std::setprecision(2)
                  << "8-voice CPU (Linux build server, NOT MacBook Air): HQ=" << cpuHQ << "%  Eco=" << cpuEco << "%" << std::endl;
        check(cpuHQ < 50.0 && cpuEco < 35.0, "8-voice CPU within real-time budget");
    }

    // -------------------------------------------------------------------------
    // 10. Render 9 UNEDITED Generate WAV Demos (48 kHz / 24-bit, matched loudness)
    // -------------------------------------------------------------------------
    {
        const juce::File demoDir("/workspace/plugin/solen-delivery/stage3/demos");
        demoDir.createDirectory();
        int demosOk = 0;
        for (int t = 0; t < kNumSoundTypes; ++t) {
            const auto& rec = demoPatches[static_cast<size_t>(t)];
            RuntimePatchData rpd;
            rpd.customWt = CustomWavetable::buildFromEmbedded(rec.customWt);
            rpd.macros = rec.macros;
            rpd.hasMacroRoutes = true;

            const juce::String seedHex = juce::String::toHexString(static_cast<juce::int64>(rec.seed & 0xFFFFFFFFULL)).toUpperCase();
            const juce::String fname = "Solen_v030_" + WavExporter::sanitizeFilename(soundTypeName(rec.type))
                                     + "_" + WavExporter::sanitizeFilename(soundMoodName(rec.mood))
                                     + "_seed_" + seedHex + ".wav";
            const juce::File outFile = demoDir.getChildFile(fname);
            const bool ok = WavExporter::exportPatchToWav(rec.params, &rpd, rec.type, outFile, 48000.0, true, -14.0f);
            if (ok && outFile.existsAsFile() && outFile.getSize() < 25 * 1024 * 1024) {
                ++demosOk;
                std::cout << "  Demo WAV: " << outFile.getFileName()
                          << " (" << (outFile.getSize() / 1024) << " KB, score=" << static_cast<int>(std::round(rec.score.totalScore)) << ")" << std::endl;
            }
        }
        check(demosOk == kNumSoundTypes, "Rendered all 9 unedited Generate WAV demos (48kHz/24-bit, matched loudness)");
    }

    std::cout << "\n=== Stage 3 Tests Finished: " << (gFailures == 0 ? "ALL PASSED" : (std::to_string(gFailures) + " FAILURES")) << " ===" << std::endl;
    return gFailures == 0 ? 0 : 1;
}
