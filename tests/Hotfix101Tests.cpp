#include "PluginProcessor.h"
#include <atomic>
#include <cmath>
#include <iostream>
#include <pthread.h>
#include <thread>
#include <vector>

namespace {

int gFailures = 0;

void check(bool cond, const char* name)
{
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
    } else {
        std::cerr << "[FAIL] " << name << "\n";
        ++gFailures;
    }
}

struct Thread512kResult {
    bool allTypesSucceeded = true;
    int totalPassed = 0;
    bool mutateOk = false;
    bool breedOk = false;
    bool moreLikeThisOk = false;
    bool previewExportOk = false;
};

static void* run512kStackSuite(void* arg)
{
    auto* res = static_cast<Thread512kResult*>(arg);

    // 1. Exercise FactoryPresetBank::getFingerprintsForType + PatchGenerator::generateBest
    //    for EVERY SoundType on a 512 KB pthread stack (exact macOS secondary thread stack limit).
    solen::PatchRecipe lastWinner;
    solen::PatchRecipe prevWinner;
    for (int t = 0; t < solen::kNumSoundTypes; ++t) {
        const auto sType = static_cast<solen::SoundType>(t);
        auto bankFps = solen::FactoryPresetBank::instance().getFingerprintsForType(sType);
        if (bankFps.empty()) {
            res->allTypesSucceeded = false;
            continue;
        }
        solen::GeneratorControls ctrl;
        ctrl.type = t;
        ctrl.mood = t % solen::kNumSoundMoods;
        ctrl.brightness = 0.55f;
        ctrl.movement = 0.45f;
        ctrl.complexity = 0.55f;
        ctrl.weirdness = 0.25f;

        solen::PatchRecipe base;
        solen::SectionLocks locks;
        solen::GenerateBatchStats stats;
        auto win = solen::PatchGenerator::generateBest(
            ctrl, base, locks, bankFps, 0x10100000ULL + static_cast<uint64_t>(t) * 7919ULL,
            stats, nullptr, 6);
        if (!stats.succeeded || !win.score.passed)
            res->allTypesSucceeded = false;
        else
            ++res->totalPassed;
        prevWinner = lastWinner;
        lastWinner = win;
    }

    // 2. Exercise Mutate, Breed, MoreLikeThis on the same 512 KB stack
    {
        solen::SectionLocks locks;
        std::vector<solen::AudioFingerprint> fps;
        solen::GenerateBatchStats stM, stB, stL;
        auto m = solen::PatchGenerator::mutateBest(lastWinner, locks, fps, 0x20200001ULL, stM, nullptr, 0.28f, 6);
        res->mutateOk = stM.succeeded && m.score.passed;
        auto b = solen::PatchGenerator::breedBest(lastWinner, prevWinner, locks, fps, 0x20200002ULL, stB, nullptr, 6);
        res->breedOk = stB.succeeded && b.score.passed;
        auto l = solen::PatchGenerator::moreLikeThisBest(lastWinner, locks, fps, 0x20200003ULL, stL, nullptr);
        res->moreLikeThisOk = stL.succeeded && l.score.passed;
    }

    // 3. Exercise exportPreviewWav on the 512 KB stack
    {
        juce::File tmpWav = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                .getChildFile("solen_v101_512k_preview.wav");
        solen::RuntimePatchData rpd;
        rpd.customWt = solen::CustomWavetable::buildFromEmbedded(lastWinner.customWt);
        rpd.macros = lastWinner.macros;
        rpd.hasMacroRoutes = true;
        res->previewExportOk = solen::WavExporter::exportPatchToWav(
            lastWinner.params, &rpd, lastWinner.type, tmpWav);
        tmpWav.deleteFile();
    }

    return nullptr;
}

static solen::EmbeddedWavetable makeHandEditedWave(float phaseOffset)
{
    solen::EmbeddedWavetable wt;
    wt.slot = 0;
    wt.name = "Hand Edited";
    wt.frameCount = 8;
    wt.frameSize = solen::WavetableBank::kTableSize;
    wt.samples.resize(static_cast<size_t>(wt.frameCount * wt.frameSize), 0.0f);
    for (int f = 0; f < wt.frameCount; ++f) {
        for (int i = 0; i < wt.frameSize; ++i) {
            const float ph = static_cast<float>(i) / static_cast<float>(wt.frameSize);
            const float h = 1.0f + static_cast<float>(f) * 0.5f;
            wt.samples[static_cast<size_t>(f * wt.frameSize + i)] =
                0.7f * std::sin(6.2831853f * (ph + phaseOffset))
              + 0.25f * std::sin(6.2831853f * ph * h);
        }
    }
    return wt;
}

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::cout << "=== Xoxicoa Solen v1.0.1 Hotfix Crash Regression Suite ===\n";
    std::cout << "sizeof(SolenEngine) = " << sizeof(solen::SolenEngine) << " bytes\n";

    // Test 1: 512 KB pthread stack test (exact macOS Catalina secondary thread stack limit)
    {
        Thread512kResult res;
        pthread_t th;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 512 * 1024);
        const int rc = pthread_create(&th, &attr, run512kStackSuite, &res);
        pthread_attr_destroy(&attr);
        check(rc == 0, "pthread_create with 512 KB stack succeeded");
        if (rc == 0)
            pthread_join(th, nullptr);

        check(res.allTypesSucceeded && res.totalPassed == solen::kNumSoundTypes,
              "512 KB stack: FactoryPresetBank + PatchGenerator::generateBest passed all 9 SoundTypes without overflow");
        check(res.mutateOk, "512 KB stack: PatchGenerator::mutateBest passed without overflow");
        check(res.breedOk, "512 KB stack: PatchGenerator::breedBest passed without overflow");
        check(res.moreLikeThisOk, "512 KB stack: PatchGenerator::moreLikeThisBest passed without overflow");
        check(res.previewExportOk, "512 KB stack: PatchGenerator::exportPreviewWav passed without overflow");
    }

    // Test 2: Exact user workflow — Hand Wave Editor edits + repeated Generate/Mutate/Breed
    //         with Osc lock ON/OFF + concurrent real-time audio rendering + 2 parallel plugin instances!
    {
        auto proc1 = std::make_unique<XoxicoaSolenProcessor>();
        auto proc2 = std::make_unique<XoxicoaSolenProcessor>();
        proc1->prepareToPlay(44100.0, 256);
        proc2->prepareToPlay(48000.0, 128);

        std::atomic<bool> stopAudio{ false };
        std::atomic<bool> audioClean{ true };
        std::atomic<int> blocksRendered{ 0 };

        auto audioLoop = [&](XoxicoaSolenProcessor* proc, int blockSize, int midiNote) {
            juce::AudioBuffer<float> buf(2, blockSize);
            int iter = 0;
            while (!stopAudio.load(std::memory_order_relaxed)) {
                buf.clear();
                juce::MidiBuffer midi;
                if (iter % 40 == 0)
                    midi.addEvent(juce::MidiMessage::noteOn(1, midiNote, 0.85f), 0);
                if (iter % 40 == 30)
                    midi.addEvent(juce::MidiMessage::noteOff(1, midiNote), 0);
                proc->processBlock(buf, midi);
                for (int ch = 0; ch < 2; ++ch) {
                    const float* d = buf.getReadPointer(ch);
                    for (int i = 0; i < blockSize; ++i) {
                        if (!std::isfinite(d[i]))
                            audioClean.store(false, std::memory_order_relaxed);
                    }
                }
                ++iter;
                blocksRendered.fetch_add(1, std::memory_order_relaxed);
            }
        };

        std::thread audio1(audioLoop, proc1.get(), 256, 60);
        std::thread audio2(audioLoop, proc2.get(), 128, 48);

        bool waveGenOk = true;
        for (int round = 0; round < 4; ++round) {
            // Simulate Hand Wave Editor draw/commit on both instances
            proc1->seedEditableWavetableFromBank(round % 8);
            auto wt1 = proc1->getEditableWavetable();
            wt1 = makeHandEditedWave(0.1f * static_cast<float>(round));
            proc1->setEditableWavetable(wt1, true);

            proc2->setEditableWavetable(makeHandEditedWave(0.25f * static_cast<float>(round)), true);

            // Toggle Osc lock on alternating rounds (keep edited waveform vs replace)
            solen::SectionLocks locks;
            locks.osc = (round % 2 == 1);
            proc1->setSectionLocks(locks);

            solen::GeneratorControls c1;
            c1.type = round % solen::kNumSoundTypes;
            c1.mood = round % solen::kNumSoundMoods;
            proc1->setGeneratorControls(c1);

            auto st1 = proc1->runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x30300000ULL + round);
            auto st2 = proc2->runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x40400000ULL + round);
            if (!st1.succeeded || !st2.succeeded)
                waveGenOk = false;

            if (locks.osc) {
                auto afterWt = proc1->getEditableWavetable();
                if (afterWt.frameCount != wt1.frameCount || afterWt.samples.size() != wt1.samples.size())
                    waveGenOk = false;
            }
        }

        // Also trigger real async worker thread (GenWorkerThread with 4 MB stack) on both instances simultaneously
        proc1->requestAsyncAction(XoxicoaSolenProcessor::GenAction::Generate);
        proc2->requestAsyncAction(XoxicoaSolenProcessor::GenAction::Mutate);
        // Let worker threads run and complete (or cancel cleanly on shutdown)
        std::this_thread::sleep_for(std::chrono::milliseconds(400));

        stopAudio.store(true, std::memory_order_relaxed);
        audio1.join();
        audio2.join();

        proc1->releaseResources();
        proc2->releaseResources();

        check(waveGenOk, "Dual-instance Hand Wave Editor -> Generate (Osc lock ON & OFF) succeeded cleanly");
        check(audioClean.load(), "Concurrent real-time processBlock on 2 instances remained 100% finite (no NaN/Inf)");
        check(blocksRendered.load() > 100, "Concurrent audio threads rendered >100 blocks during wave edit + Generate");
    }

    std::cout << "\nHotfix v1.0.1 regression suite finished with " << gFailures << " failure(s).\n";
    return (gFailures == 0) ? 0 : 1;
}
