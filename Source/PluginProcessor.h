#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "State.h"
#include "dsp/SolenEngine.h"
#include "gen/PatchGenerator.h"
#include "presets/FactoryPresets.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class XoxicoaSolenProcessor : public juce::AudioProcessor {
public:
    enum class GenAction : int { Generate = 0, Mutate = 1, Breed = 2, MoreLikeThis = 3 };

    XoxicoaSolenProcessor();
    ~XoxicoaSolenProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init Solen"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }
    const solen::ScopeBuffer& getScopeBuffer() const noexcept { return engine_.getScopeBuffer(); }

    void setExtraState(const solen::ExtraPluginState& s);
    solen::ExtraPluginState getExtraState() const;

    // --- Stage 3 Generate Engine API ---
    void setGeneratorControls(const solen::GeneratorControls& c);
    solen::GeneratorControls getGeneratorControls() const;

    void setSectionLocks(const solen::SectionLocks& locks);
    solen::SectionLocks getSectionLocks() const;

    void requestAsyncAction(GenAction action);
    void cancelGeneration() noexcept;
    bool isGenerating() const noexcept { return isGenerating_.load(std::memory_order_acquire); }

    // Synchronous API for offline testing & deterministic batch evaluation
    solen::GenerateBatchStats runSyncAction(GenAction action, uint64_t seedOverride = 0);

    // Undo / Redo / History / Favorites / Breed B
    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();

    void toggleFavoriteCurrent();
    bool isCurrentFavorite() const;

    void setBreedSlotBFromCurrent();
    juce::String getBreedSlotBName() const;

    struct LibraryEntry {
        juce::String label;
        bool isFavorite = false;
        int index = 0;
    };
    std::vector<LibraryEntry> getHistoryAndFavorites() const;
    void recallHistoryIndex(int idx);
    void recallFavoriteIndex(int idx);

    // Export current sound to 48 kHz / 24-bit WAV (for drag-out & Save WAV fallback)
    juce::File exportCurrentSoundToTempWav();
    bool exportCurrentSoundToFile(const juce::File& destFile, double sampleRate = 48000.0);

    // UI helpers
    uint64_t getPatchRevision() const noexcept { return patchRevision_.load(std::memory_order_acquire); }
    juce::String getStatusText() const;
    void copyCurrentPreviewWave(float* dst, int numPoints) const;
    solen::PatchRecipe captureCurrentRecipe() const;
    void applyRecipeOnMessageThread(const solen::PatchRecipe& rec, bool pushUndo, bool addToHistory);

    solen::EngineParams readParams() const noexcept;

    // --- Stage 4 API: Modulation Matrix, Reorderable FX, Hand Wave Editor, Microtuning, Custom WAV ---
    std::vector<solen::ModRoute> getModRoutes() const;
    void addOrUpdateModRoute(solen::ModSource src, solen::ModDest dst, float depth);
    void setModRouteDepth(int index, float depth);
    void setModRouteEnabled(int index, bool enabled);
    void removeModRoute(int index);
    void clearModRoutes();

    std::array<int, solen::kNumEffects> getFxOrder() const;
    void setFxOrder(const std::array<int, solen::kNumEffects>& order);
    void moveFxSlot(int fromIdx, int toIdx);

    // Hand Wave Editor (builds mipmap off audio thread & swaps atomically with 6ms fade)
    solen::EmbeddedWavetable getEditableWavetable();
    void setEditableWavetable(const solen::EmbeddedWavetable& wt, bool switchOsc1ToCustom = true);
    void seedEditableWavetableFromBank(int bankTableIdx);

    // Microtuning (.scl) & Custom Sample (.wav)
    bool loadScalaText(const juce::String& sclText, const juce::String& name);
    bool loadScalaFile(const juce::File& file);
    juce::String getScalaName() const;

    bool loadCustomSampleFile(const juce::File& file);
    juce::String getCustomSampleName() const;

    void rerollRandomSeed();
    void resetEngineState() noexcept { engine_.reset(); }

    // --- Stage 5 API: 162 Original Factory Presets & User Preset (.solen) Save/Load ---
    int getNumFactoryPresets() const noexcept { return solen::FactoryPresetBank::instance().size(); }
    const solen::FactoryPresetMeta& getFactoryPresetMeta(int index) const noexcept { return solen::FactoryPresetBank::instance().meta(index); }
    int getCurrentFactoryPresetIndex() const noexcept { return currentFactoryPresetIndex_.load(std::memory_order_acquire); }
    void loadFactoryPreset(int index);
    void loadNextFactoryPreset();
    void loadPrevFactoryPreset();
    bool isFactoryPresetFavorite(int index) const;
    void toggleFactoryPresetFavorite(int index);

    // Stage 6: Persistent factory preset favorites (atomic JSON in userApplicationDataDirectory/Xoxicoa/Solen/favorites.json)
    static void setFavoritesFileOverride(const juce::File& file);
    static juce::File getFavoritesFile();
    void loadPersistentFavorites();
    bool savePersistentFavorites() const;
    bool saveUserPresetToFile(const juce::File& file);
    bool loadUserPresetFromFile(const juce::File& file);
    juce::String getActiveEngineSummary() const;
    int getActiveFxCount() const noexcept;


private:
    struct GenJob {
        GenAction action = GenAction::Generate;
        solen::GeneratorControls controls;
        solen::SectionLocks locks;
        solen::PatchRecipe currentBase;
        solen::PatchRecipe breedB;
        bool hasBreedB = false;
        std::vector<solen::AudioFingerprint> recentFps;
        uint64_t seed = 0;
    };

    void workerLoop();
    void publishRuntimePatchData(const solen::ExtraPluginState& extra);
    void pruneRetiredPatchData();
    void applyEngineParamsToAPVTS(const solen::EngineParams& p);
    uint64_t nextSeed() noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    solen::SolenEngine engine_;

    mutable juce::SpinLock extraStateLock_;
    solen::ExtraPluginState extraState_;

    // Lock-free audio-thread runtime patch data (custom wavetable + macro routes)
    std::atomic<const solen::RuntimePatchData*> activePatchData_{ nullptr };
    std::atomic<int> audioInBlock_{ 0 };
    mutable std::mutex patchDataMutex_;
    std::shared_ptr<const solen::RuntimePatchData> currentPatchData_;
    std::deque<std::shared_ptr<const solen::RuntimePatchData>> retiredPatchData_;

    // Background generation worker (100% off audio thread, instant cancel on close)
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    std::atomic<bool> cancelRequested_{ false };
    std::atomic<bool> shutdownRequested_{ false };
    std::atomic<bool> isGenerating_{ false };
    std::atomic<uint64_t> patchRevision_{ 1 };
    std::atomic<uint64_t> seedCounter_{ 0x501E300012345678ULL };

    class GenWorkerThread final : public juce::Thread {
    public:
        // macOS secondary pthreads default to 512 KB; give the generator worker a generous 4 MB stack.
        static constexpr size_t kStackSizeBytes = 4 * 1024 * 1024;
        explicit GenWorkerThread(XoxicoaSolenProcessor& owner)
            : juce::Thread("SolenGenWorker", kStackSizeBytes), owner_(owner) {}
        void run() override { owner_.workerLoop(); }
    private:
        XoxicoaSolenProcessor& owner_;
    };

    std::mutex workerMutex_;
    std::condition_variable workerCv_;
    bool hasPendingJob_ = false;
    GenJob pendingJob_;
    GenWorkerThread workerThread_{ *this };

    // Undo / Redo / History / Favorites / Breed B (message-thread / mutex-guarded)
    mutable std::mutex libraryMutex_;
    std::vector<solen::PatchRecipe> undoStack_;
    std::vector<solen::PatchRecipe> redoStack_;
    std::vector<solen::PatchRecipe> history_;
    std::vector<solen::PatchRecipe> favorites_;
    solen::PatchRecipe breedSlotB_;
    bool hasBreedSlotB_ = false;
    juce::String statusText_ = "Ready — press GENERATE or browse 162 presets";
    std::atomic<int> currentFactoryPresetIndex_{ -1 };
    std::array<bool, solen::FactoryPresetBank::kNumPresets> factoryFavorites_{};

    // Stage 1
    std::atomic<float>* pOsc1Wave_ = nullptr;
    std::atomic<float>* pOsc1Detune_ = nullptr;
    std::atomic<float>* pOsc1Level_ = nullptr;
    std::atomic<float>* pSubLevel_ = nullptr;
    std::atomic<float>* pFltCutoff_ = nullptr;
    std::atomic<float>* pFltReso_ = nullptr;
    std::atomic<float>* pFltEnvAmt_ = nullptr;
    std::atomic<float>* pEnv1Attack_ = nullptr;
    std::atomic<float>* pEnv1Decay_ = nullptr;
    std::atomic<float>* pEnv1Sustain_ = nullptr;
    std::atomic<float>* pEnv1Release_ = nullptr;
    std::atomic<float>* pVoiceMode_ = nullptr;
    std::atomic<float>* pGlideMs_ = nullptr;
    std::atomic<float>* pBendRange_ = nullptr;
    std::atomic<float>* pVelSens_ = nullptr;
    std::atomic<float>* pMasterGain_ = nullptr;

    // Stage 2
    std::atomic<float>* pOsc1Table_ = nullptr;
    std::atomic<float>* pOsc1WtPos_ = nullptr;
    std::atomic<float>* pOsc1Unison_ = nullptr;
    std::atomic<float>* pOsc1Width_ = nullptr;
    std::atomic<float>* pFltType_ = nullptr;
    std::atomic<float>* pFltSplitMode_ = nullptr;
    std::atomic<float>* pFltDrive_ = nullptr;
    std::atomic<float>* pEnv2Attack_ = nullptr;
    std::atomic<float>* pEnv2Decay_ = nullptr;
    std::atomic<float>* pEnv2Sustain_ = nullptr;
    std::atomic<float>* pEnv2Release_ = nullptr;
    std::atomic<float>* pPunchAmt_ = nullptr;
    std::atomic<float>* pPunchDecay_ = nullptr;
    std::atomic<float>* pQualityMode_ = nullptr;

    // Stage 3
    std::atomic<float>* pOsc1WtSource_ = nullptr;
    std::atomic<float>* pLfo1Shape_ = nullptr;
    std::atomic<float>* pLfo1Rate_ = nullptr;
    std::atomic<float>* pLfo1ToWt_ = nullptr;
    std::atomic<float>* pLfo1ToCut_ = nullptr;
    std::atomic<float>* pEnv2ToWt_ = nullptr;
    std::array<std::atomic<float>*, 4> pMacros_{};

    // Stage 4 parameter pointers
    std::atomic<float>* pOsc1Mode_ = nullptr;
    std::atomic<float>* pOsc1Semi_ = nullptr;

    std::atomic<float>* pOsc2Mode_ = nullptr;
    std::atomic<float>* pOsc2Table_ = nullptr;
    std::atomic<float>* pOsc2WtPos_ = nullptr;
    std::atomic<float>* pOsc2Semi_ = nullptr;
    std::atomic<float>* pOsc2Detune_ = nullptr;
    std::atomic<float>* pOsc2Unison_ = nullptr;
    std::atomic<float>* pOsc2Width_ = nullptr;
    std::atomic<float>* pOsc2Level_ = nullptr;

    std::atomic<float>* pOsc3Mode_ = nullptr;
    std::atomic<float>* pOsc3Table_ = nullptr;
    std::atomic<float>* pOsc3WtPos_ = nullptr;
    std::atomic<float>* pOsc3Semi_ = nullptr;
    std::atomic<float>* pOsc3Detune_ = nullptr;
    std::atomic<float>* pOsc3Unison_ = nullptr;
    std::atomic<float>* pOsc3Width_ = nullptr;
    std::atomic<float>* pOsc3Level_ = nullptr;

    std::atomic<float>* pNoiseType_ = nullptr;
    std::atomic<float>* pNoiseLevel_ = nullptr;
    std::atomic<float>* pNoiseTone_ = nullptr;

    std::atomic<float>* pEnv3Attack_ = nullptr;
    std::atomic<float>* pEnv3Decay_ = nullptr;
    std::atomic<float>* pEnv3Sustain_ = nullptr;
    std::atomic<float>* pEnv3Release_ = nullptr;

    std::atomic<float>* pLfo1Sync_ = nullptr;
    std::atomic<float>* pLfo2Shape_ = nullptr;
    std::atomic<float>* pLfo2Rate_ = nullptr;
    std::atomic<float>* pLfo2Sync_ = nullptr;
    std::atomic<float>* pRandLock_ = nullptr;

    std::atomic<float>* pFxDistOn_ = nullptr;
    std::atomic<float>* pFxDistType_ = nullptr;
    std::atomic<float>* pFxDistDrive_ = nullptr;
    std::atomic<float>* pFxDistTone_ = nullptr;
    std::atomic<float>* pFxDistMix_ = nullptr;

    std::atomic<float>* pFxChorusOn_ = nullptr;
    std::atomic<float>* pFxChorusRate_ = nullptr;
    std::atomic<float>* pFxChorusDepth_ = nullptr;
    std::atomic<float>* pFxChorusMix_ = nullptr;

    std::atomic<float>* pFxPhaserOn_ = nullptr;
    std::atomic<float>* pFxPhaserRate_ = nullptr;
    std::atomic<float>* pFxPhaserDepth_ = nullptr;
    std::atomic<float>* pFxPhaserFb_ = nullptr;
    std::atomic<float>* pFxPhaserMix_ = nullptr;

    std::atomic<float>* pFxDelayOn_ = nullptr;
    std::atomic<float>* pFxDelaySync_ = nullptr;
    std::atomic<float>* pFxDelayTime_ = nullptr;
    std::atomic<float>* pFxDelayFb_ = nullptr;
    std::atomic<float>* pFxDelayTone_ = nullptr;
    std::atomic<float>* pFxDelayMix_ = nullptr;

    std::atomic<float>* pFxReverbOn_ = nullptr;
    std::atomic<float>* pFxReverbSize_ = nullptr;
    std::atomic<float>* pFxReverbDamp_ = nullptr;
    std::atomic<float>* pFxReverbMix_ = nullptr;

    std::atomic<float>* pFxEqOn_ = nullptr;
    std::atomic<float>* pFxEqLow_ = nullptr;
    std::atomic<float>* pFxEqMid_ = nullptr;
    std::atomic<float>* pFxEqHigh_ = nullptr;

    std::atomic<float>* pFxCompOn_ = nullptr;
    std::atomic<float>* pFxCompThresh_ = nullptr;
    std::atomic<float>* pFxCompRatio_ = nullptr;
    std::atomic<float>* pFxCompMakeup_ = nullptr;
    std::atomic<float>* pFxCompMix_ = nullptr;

    std::atomic<float>* pTuningMode_ = nullptr;
    std::atomic<double> lastHostBpm_{ 140.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenProcessor)
};
