#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "State.h"
#include "dsp/SolenEngine.h"
#include "gen/PatchGenerator.h"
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

    std::mutex workerMutex_;
    std::condition_variable workerCv_;
    bool hasPendingJob_ = false;
    GenJob pendingJob_;
    std::thread workerThread_;

    // Undo / Redo / History / Favorites / Breed B (message-thread / mutex-guarded)
    mutable std::mutex libraryMutex_;
    std::vector<solen::PatchRecipe> undoStack_;
    std::vector<solen::PatchRecipe> redoStack_;
    std::vector<solen::PatchRecipe> history_;
    std::vector<solen::PatchRecipe> favorites_;
    solen::PatchRecipe breedSlotB_;
    bool hasBreedSlotB_ = false;
    juce::String statusText_ = "Ready — press GENERATE for a fresh sound";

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenProcessor)
};
