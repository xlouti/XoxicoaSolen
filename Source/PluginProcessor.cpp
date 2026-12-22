#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <chrono>

XoxicoaSolenProcessor::XoxicoaSolenProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "SolenState", solen::createParameterLayout())
{
    using namespace solen::ParamID;
    // Stage 1
    pOsc1Wave_    = apvts_.getRawParameterValue(osc1Wave);
    pOsc1Detune_  = apvts_.getRawParameterValue(osc1Detune);
    pOsc1Level_   = apvts_.getRawParameterValue(osc1Level);
    pSubLevel_    = apvts_.getRawParameterValue(subLevel);
    pFltCutoff_   = apvts_.getRawParameterValue(fltCutoff);
    pFltReso_     = apvts_.getRawParameterValue(fltReso);
    pFltEnvAmt_   = apvts_.getRawParameterValue(fltEnvAmt);
    pEnv1Attack_  = apvts_.getRawParameterValue(env1Attack);
    pEnv1Decay_   = apvts_.getRawParameterValue(env1Decay);
    pEnv1Sustain_ = apvts_.getRawParameterValue(env1Sustain);
    pEnv1Release_ = apvts_.getRawParameterValue(env1Release);
    pVoiceMode_   = apvts_.getRawParameterValue(voiceMode);
    pGlideMs_     = apvts_.getRawParameterValue(glideMs);
    pBendRange_   = apvts_.getRawParameterValue(pitchBendRange);
    pVelSens_     = apvts_.getRawParameterValue(velSens);
    pMasterGain_  = apvts_.getRawParameterValue(masterGain);

    // Stage 2
    pOsc1Table_    = apvts_.getRawParameterValue(osc1Table);
    pOsc1WtPos_    = apvts_.getRawParameterValue(osc1WtPos);
    pOsc1Unison_   = apvts_.getRawParameterValue(osc1Unison);
    pOsc1Width_    = apvts_.getRawParameterValue(osc1Width);
    pFltType_      = apvts_.getRawParameterValue(fltType);
    pFltSplitMode_ = apvts_.getRawParameterValue(fltSplitMode);
    pFltDrive_     = apvts_.getRawParameterValue(fltDrive);
    pEnv2Attack_   = apvts_.getRawParameterValue(env2Attack);
    pEnv2Decay_    = apvts_.getRawParameterValue(env2Decay);
    pEnv2Sustain_  = apvts_.getRawParameterValue(env2Sustain);
    pEnv2Release_  = apvts_.getRawParameterValue(env2Release);
    pPunchAmt_     = apvts_.getRawParameterValue(punchAmt);
    pPunchDecay_   = apvts_.getRawParameterValue(punchDecay);
    pQualityMode_  = apvts_.getRawParameterValue(qualityMode);

    // Stage 3
    pOsc1WtSource_ = apvts_.getRawParameterValue(osc1WtSource);
    pLfo1Shape_    = apvts_.getRawParameterValue(lfo1Shape);
    pLfo1Rate_     = apvts_.getRawParameterValue(lfo1Rate);
    pLfo1ToWt_     = apvts_.getRawParameterValue(lfo1ToWt);
    pLfo1ToCut_    = apvts_.getRawParameterValue(lfo1ToCut);
    pEnv2ToWt_     = apvts_.getRawParameterValue(env2ToWt);
    pMacros_[0]    = apvts_.getRawParameterValue(macro1);
    pMacros_[1]    = apvts_.getRawParameterValue(macro2);
    pMacros_[2]    = apvts_.getRawParameterValue(macro3);
    pMacros_[3]    = apvts_.getRawParameterValue(macro4);

    // Seed counter varied cleanly per instance using clock + pointer address (never shared mutable global)
    const auto nowNs = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    seedCounter_.store(nowNs ^ reinterpret_cast<uintptr_t>(this) ^ 0x501E300012345678ULL, std::memory_order_relaxed);

    publishRuntimePatchData(extraState_);
    workerThread_ = std::thread([this]() { workerLoop(); });
}

XoxicoaSolenProcessor::~XoxicoaSolenProcessor()
{
    alive_->store(false, std::memory_order_release);
    cancelRequested_.store(true, std::memory_order_release);
    shutdownRequested_.store(true, std::memory_order_release);
    workerCv_.notify_all();
    if (workerThread_.joinable())
        workerThread_.join();
}

void XoxicoaSolenProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    engine_.prepare(sampleRate);
    engine_.setRandomSeed(getExtraState().randomSeed);
}

void XoxicoaSolenProcessor::releaseResources()
{
    engine_.reset();
    pruneRetiredPatchData();
}

bool XoxicoaSolenProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

solen::EngineParams XoxicoaSolenProcessor::readParams() const noexcept
{
    solen::EngineParams p;
    // Stage 1
    p.osc1Wave        = static_cast<int>(pOsc1Wave_->load(std::memory_order_relaxed));
    p.osc1DetuneCents = pOsc1Detune_->load(std::memory_order_relaxed);
    p.osc1Level       = pOsc1Level_->load(std::memory_order_relaxed);
    p.subLevel        = pSubLevel_->load(std::memory_order_relaxed);
    p.fltCutoffHz     = pFltCutoff_->load(std::memory_order_relaxed);
    p.fltReso         = pFltReso_->load(std::memory_order_relaxed);
    p.fltEnvAmt       = pFltEnvAmt_->load(std::memory_order_relaxed);
    p.env1AttackMs    = pEnv1Attack_->load(std::memory_order_relaxed);
    p.env1DecayMs     = pEnv1Decay_->load(std::memory_order_relaxed);
    p.env1Sustain     = pEnv1Sustain_->load(std::memory_order_relaxed);
    p.env1ReleaseMs   = pEnv1Release_->load(std::memory_order_relaxed);
    p.voiceMode       = static_cast<int>(pVoiceMode_->load(std::memory_order_relaxed));
    p.glideMs         = pGlideMs_->load(std::memory_order_relaxed);
    p.pitchBendRange  = static_cast<int>(pBendRange_->load(std::memory_order_relaxed));
    p.velSens         = pVelSens_->load(std::memory_order_relaxed);
    p.masterGainDb    = pMasterGain_->load(std::memory_order_relaxed);

    // Stage 2
    p.osc1Table       = static_cast<int>(pOsc1Table_->load(std::memory_order_relaxed));
    p.osc1WtPos       = pOsc1WtPos_->load(std::memory_order_relaxed);
    p.osc1Unison      = static_cast<int>(pOsc1Unison_->load(std::memory_order_relaxed));
    p.osc1Width       = pOsc1Width_->load(std::memory_order_relaxed);
    p.fltType         = static_cast<int>(pFltType_->load(std::memory_order_relaxed));
    p.fltSplitMode    = static_cast<int>(pFltSplitMode_->load(std::memory_order_relaxed));
    p.fltDrive        = pFltDrive_->load(std::memory_order_relaxed);
    p.env2AttackMs    = pEnv2Attack_->load(std::memory_order_relaxed);
    p.env2DecayMs     = pEnv2Decay_->load(std::memory_order_relaxed);
    p.env2Sustain     = pEnv2Sustain_->load(std::memory_order_relaxed);
    p.env2ReleaseMs   = pEnv2Release_->load(std::memory_order_relaxed);
    p.punchAmtSt      = pPunchAmt_->load(std::memory_order_relaxed);
    p.punchDecayMs    = pPunchDecay_->load(std::memory_order_relaxed);
    p.qualityMode     = static_cast<int>(pQualityMode_->load(std::memory_order_relaxed));

    // Stage 3
    p.osc1WtSource    = static_cast<int>(pOsc1WtSource_->load(std::memory_order_relaxed));
    p.lfo1Shape       = static_cast<int>(pLfo1Shape_->load(std::memory_order_relaxed));
    p.lfo1RateHz      = pLfo1Rate_->load(std::memory_order_relaxed);
    p.lfo1ToWt        = pLfo1ToWt_->load(std::memory_order_relaxed);
    p.lfo1ToCut       = pLfo1ToCut_->load(std::memory_order_relaxed);
    p.env2ToWt        = pEnv2ToWt_->load(std::memory_order_relaxed);
    for (int i = 0; i < 4; ++i)
        p.macros[static_cast<size_t>(i)] = pMacros_[static_cast<size_t>(i)]->load(std::memory_order_relaxed);

    return p;
}

void XoxicoaSolenProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    audioInBlock_.fetch_add(1, std::memory_order_acquire);
    const auto* rpd = activePatchData_.load(std::memory_order_acquire);
    engine_.processBlock(buffer, midiMessages, readParams(), rpd);
    audioInBlock_.fetch_sub(1, std::memory_order_release);
}

juce::AudioProcessorEditor* XoxicoaSolenProcessor::createEditor()
{
    return new XoxicoaSolenEditor(*this);
}

void XoxicoaSolenProcessor::setExtraState(const solen::ExtraPluginState& s)
{
    {
        const juce::SpinLock::ScopedLockType sl(extraStateLock_);
        extraState_ = s;
    }
    engine_.setRandomSeed(s.randomSeed);
    publishRuntimePatchData(s);
    patchRevision_.fetch_add(1, std::memory_order_release);
}

solen::ExtraPluginState XoxicoaSolenProcessor::getExtraState() const
{
    const juce::SpinLock::ScopedLockType sl(extraStateLock_);
    return extraState_;
}

void XoxicoaSolenProcessor::publishRuntimePatchData(const solen::ExtraPluginState& extra)
{
    auto next = std::make_shared<solen::RuntimePatchData>();
    if (!extra.wavetables.empty() && extra.wavetables[0].frameCount > 0 && extra.wavetables[0].frameSize >= 32)
        next->customWt = solen::CustomWavetable::buildFromEmbedded(extra.wavetables[0]);

    next->macros = extra.macros;
    bool anyRoute = false;
    for (const auto& m : next->macros) {
        for (const auto& rt : m.routes) {
            if (rt.target != solen::MacroTarget::None && std::abs(rt.depth) > 1.0e-5f) {
                anyRoute = true;
                break;
            }
        }
    }
    next->hasMacroRoutes = anyRoute;

    std::lock_guard<std::mutex> lock(patchDataMutex_);
    auto prev = currentPatchData_;
    currentPatchData_ = next;
    activePatchData_.store(next.get(), std::memory_order_release);
    if (prev)
        retiredPatchData_.push_back(std::move(prev));
    if (audioInBlock_.load(std::memory_order_acquire) == 0 && retiredPatchData_.size() > 2)
        retiredPatchData_.clear();
    else if (retiredPatchData_.size() > 24)
        retiredPatchData_.pop_front();
}

void XoxicoaSolenProcessor::pruneRetiredPatchData()
{
    if (audioInBlock_.load(std::memory_order_acquire) == 0) {
        std::lock_guard<std::mutex> lock(patchDataMutex_);
        retiredPatchData_.clear();
    }
}

void XoxicoaSolenProcessor::setGeneratorControls(const solen::GeneratorControls& c)
{
    const juce::SpinLock::ScopedLockType sl(extraStateLock_);
    extraState_.genControls = c;
}

solen::GeneratorControls XoxicoaSolenProcessor::getGeneratorControls() const
{
    const juce::SpinLock::ScopedLockType sl(extraStateLock_);
    return extraState_.genControls;
}

void XoxicoaSolenProcessor::setSectionLocks(const solen::SectionLocks& locks)
{
    const juce::SpinLock::ScopedLockType sl(extraStateLock_);
    extraState_.locks = locks;
}

solen::SectionLocks XoxicoaSolenProcessor::getSectionLocks() const
{
    const juce::SpinLock::ScopedLockType sl(extraStateLock_);
    return extraState_.locks;
}

uint64_t XoxicoaSolenProcessor::nextSeed() noexcept
{
    return seedCounter_.fetch_add(0x9E3779B97F4A7C15ULL, std::memory_order_relaxed);
}

solen::PatchRecipe XoxicoaSolenProcessor::captureCurrentRecipe() const
{
    solen::PatchRecipe rec;
    rec.params = readParams();
    const auto extra = getExtraState();
    if (!extra.wavetables.empty())
        rec.customWt = extra.wavetables[0];
    rec.macros = extra.macros;
    rec.name = extra.patchName;
    rec.type = static_cast<solen::SoundType>(std::clamp(extra.patchType, 0, solen::kNumSoundTypes - 1));
    rec.mood = static_cast<solen::SoundMood>(std::clamp(extra.patchMood, 0, solen::kNumSoundMoods - 1));
    rec.seed = extra.randomSeed;
    rec.score.totalScore = extra.patchScore;
    rec.isGenerated = extra.isGenerated;
    return rec;
}

void XoxicoaSolenProcessor::applyEngineParamsToAPVTS(const solen::EngineParams& p)
{
    auto setPlain = [this](const char* id, float plain) {
        if (auto* param = apvts_.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(plain));
    };
    using namespace solen::ParamID;

    setPlain(osc1Wave,       static_cast<float>(p.osc1Wave));
    setPlain(osc1Detune,     p.osc1DetuneCents);
    setPlain(osc1Level,      p.osc1Level);
    setPlain(subLevel,       p.subLevel);
    setPlain(fltCutoff,      p.fltCutoffHz);
    setPlain(fltReso,        p.fltReso);
    setPlain(fltEnvAmt,      p.fltEnvAmt);
    setPlain(env1Attack,     p.env1AttackMs);
    setPlain(env1Decay,      p.env1DecayMs);
    setPlain(env1Sustain,    p.env1Sustain);
    setPlain(env1Release,    p.env1ReleaseMs);
    setPlain(voiceMode,      static_cast<float>(p.voiceMode));
    setPlain(glideMs,        p.glideMs);
    setPlain(pitchBendRange, static_cast<float>(p.pitchBendRange));
    setPlain(velSens,        p.velSens);
    setPlain(masterGain,     p.masterGainDb);

    setPlain(osc1Table,      static_cast<float>(p.osc1Table));
    setPlain(osc1WtPos,      p.osc1WtPos);
    setPlain(osc1Unison,     static_cast<float>(p.osc1Unison));
    setPlain(osc1Width,      p.osc1Width);
    setPlain(fltType,        static_cast<float>(p.fltType));
    setPlain(fltSplitMode,   static_cast<float>(p.fltSplitMode));
    setPlain(fltDrive,       p.fltDrive);
    setPlain(env2Attack,     p.env2AttackMs);
    setPlain(env2Decay,      p.env2DecayMs);
    setPlain(env2Sustain,    p.env2Sustain);
    setPlain(env2Release,    p.env2ReleaseMs);
    setPlain(punchAmt,       p.punchAmtSt);
    setPlain(punchDecay,     p.punchDecayMs);
    setPlain(qualityMode,    static_cast<float>(p.qualityMode));

    setPlain(osc1WtSource,   static_cast<float>(p.osc1WtSource));
    setPlain(lfo1Shape,      static_cast<float>(p.lfo1Shape));
    setPlain(lfo1Rate,       p.lfo1RateHz);
    setPlain(lfo1ToWt,       p.lfo1ToWt);
    setPlain(lfo1ToCut,      p.lfo1ToCut);
    setPlain(env2ToWt,       p.env2ToWt);
    setPlain(macro1,         p.macros[0]);
    setPlain(macro2,         p.macros[1]);
    setPlain(macro3,         p.macros[2]);
    setPlain(macro4,         p.macros[3]);
}

void XoxicoaSolenProcessor::applyRecipeOnMessageThread(const solen::PatchRecipe& rec, bool pushUndo, bool addToHistory)
{
    if (pushUndo) {
        const auto prev = captureCurrentRecipe();
        std::lock_guard<std::mutex> lk(libraryMutex_);
        undoStack_.push_back(prev);
        if (undoStack_.size() > 50)
            undoStack_.erase(undoStack_.begin());
        redoStack_.clear();
    }

    auto extra = getExtraState();
    extra.randomSeed = rec.seed;
    extra.patchName = rec.name;
    extra.patchType = static_cast<int>(rec.type);
    extra.patchMood = static_cast<int>(rec.mood);
    extra.patchScore = rec.score.totalScore;
    extra.isGenerated = rec.isGenerated;
    extra.isFavorite = false;
    extra.macros = rec.macros;
    extra.wavetables.clear();
    if (rec.customWt.frameCount > 0 && !rec.customWt.samples.empty())
        extra.wavetables.push_back(rec.customWt);

    engine_.requestPatchSwapFade();
    setExtraState(extra);
    applyEngineParamsToAPVTS(rec.params);

    if (addToHistory) {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        history_.push_back(rec);
        if (history_.size() > 32)
            history_.erase(history_.begin());
    }
    patchRevision_.fetch_add(1, std::memory_order_release);
}

void XoxicoaSolenProcessor::requestAsyncAction(GenAction action)
{
    // Cancel any in-flight job and submit the newest request cleanly
    cancelRequested_.store(true, std::memory_order_release);

    GenJob job;
    job.action = action;
    job.controls = getGeneratorControls();
    job.locks = getSectionLocks();
    job.currentBase = captureCurrentRecipe();
    job.seed = nextSeed();
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        job.hasBreedB = hasBreedSlotB_;
        if (hasBreedSlotB_)
            job.breedB = breedSlotB_;
        else if (history_.size() >= 2) {
            job.breedB = history_[history_.size() - 2];
            job.hasBreedB = true;
        }
        for (const auto& h : history_) {
            if (h.score.fingerprint.valid)
                job.recentFps.push_back(h.score.fingerprint);
        }
        statusText_ = "Generating & scoring...";
    }

    {
        std::lock_guard<std::mutex> lk(workerMutex_);
        pendingJob_ = std::move(job);
        hasPendingJob_ = true;
    }
    isGenerating_.store(true, std::memory_order_release);
    workerCv_.notify_one();
}

void XoxicoaSolenProcessor::cancelGeneration() noexcept
{
    cancelRequested_.store(true, std::memory_order_release);
}

void XoxicoaSolenProcessor::workerLoop()
{
    while (true) {
        GenJob job;
        {
            std::unique_lock<std::mutex> lk(workerMutex_);
            workerCv_.wait(lk, [this]() {
                return shutdownRequested_.load(std::memory_order_acquire) || hasPendingJob_;
            });
            if (shutdownRequested_.load(std::memory_order_acquire))
                return;
            job = std::move(pendingJob_);
            hasPendingJob_ = false;
            cancelRequested_.store(false, std::memory_order_release);
        }

        solen::GenerateBatchStats stats;
        solen::PatchRecipe winner;

        switch (job.action) {
            case GenAction::Generate:
                winner = solen::PatchGenerator::generateBest(
                    job.controls, job.currentBase, job.locks, job.recentFps,
                    job.seed, stats, &cancelRequested_, 12);
                break;
            case GenAction::Mutate:
                winner = solen::PatchGenerator::mutateBest(
                    job.currentBase, job.locks, job.recentFps,
                    job.seed, stats, &cancelRequested_, 0.28f, 10);
                break;
            case GenAction::Breed: {
                solen::PatchRecipe parentB = job.hasBreedB
                    ? job.breedB
                    : solen::PatchGenerator::synthesizeCandidate(job.controls, job.seed ^ 0xB2EED001ULL);
                winner = solen::PatchGenerator::breedBest(
                    job.currentBase, parentB, job.locks, job.recentFps,
                    job.seed, stats, &cancelRequested_, 10);
                break;
            }
            case GenAction::MoreLikeThis:
                winner = solen::PatchGenerator::moreLikeThisBest(
                    job.currentBase, job.locks, job.recentFps,
                    job.seed, stats, &cancelRequested_);
                break;
        }

        if (shutdownRequested_.load(std::memory_order_acquire))
            return;

        if (!stats.cancelled && stats.succeeded) {
            auto aliveToken = alive_;
            juce::MessageManager::callAsync([this, aliveToken, winner, stats]() {
                if (!aliveToken->load(std::memory_order_acquire))
                    return;
                applyRecipeOnMessageThread(winner, true, true);
                {
                    std::lock_guard<std::mutex> lk(libraryMutex_);
                    statusText_ = winner.name + "  |  Score " + juce::String(static_cast<int>(std::round(winner.score.totalScore)))
                                + "/100  (" + juce::String(stats.candidatesPassed) + "/" + juce::String(stats.candidatesTried)
                                + " passed, " + juce::String(static_cast<int>(std::round(stats.elapsedMs))) + " ms)";
                }
                isGenerating_.store(false, std::memory_order_release);
                patchRevision_.fetch_add(1, std::memory_order_release);
            });
        } else {
            isGenerating_.store(false, std::memory_order_release);
        }
    }
}

solen::GenerateBatchStats XoxicoaSolenProcessor::runSyncAction(GenAction action, uint64_t seedOverride)
{
    const uint64_t seed = (seedOverride != 0) ? seedOverride : nextSeed();
    const auto controls = getGeneratorControls();
    const auto locks = getSectionLocks();
    const auto curBase = captureCurrentRecipe();

    std::vector<solen::AudioFingerprint> recentFps;
    solen::PatchRecipe breedB;
    bool hasB = false;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        hasB = hasBreedSlotB_;
        if (hasB) breedB = breedSlotB_;
        else if (history_.size() >= 2) { breedB = history_[history_.size() - 2]; hasB = true; }
        for (const auto& h : history_)
            if (h.score.fingerprint.valid) recentFps.push_back(h.score.fingerprint);
    }

    solen::GenerateBatchStats stats;
    solen::PatchRecipe winner;
    switch (action) {
        case GenAction::Generate:
            winner = solen::PatchGenerator::generateBest(controls, curBase, locks, recentFps, seed, stats, nullptr, 12);
            break;
        case GenAction::Mutate:
            winner = solen::PatchGenerator::mutateBest(curBase, locks, recentFps, seed, stats, nullptr, 0.28f, 10);
            break;
        case GenAction::Breed: {
            solen::PatchRecipe pB = hasB ? breedB : solen::PatchGenerator::synthesizeCandidate(controls, seed ^ 0xB2EED001ULL);
            winner = solen::PatchGenerator::breedBest(curBase, pB, locks, recentFps, seed, stats, nullptr, 10);
            break;
        }
        case GenAction::MoreLikeThis:
            winner = solen::PatchGenerator::moreLikeThisBest(curBase, locks, recentFps, seed, stats, nullptr);
            break;
    }

    if (stats.succeeded) {
        applyRecipeOnMessageThread(winner, true, true);
        std::lock_guard<std::mutex> lk(libraryMutex_);
        statusText_ = winner.name + "  |  Score " + juce::String(static_cast<int>(std::round(winner.score.totalScore))) + "/100";
    }
    return stats;
}

bool XoxicoaSolenProcessor::canUndo() const
{
    std::lock_guard<std::mutex> lk(libraryMutex_);
    return !undoStack_.empty();
}

bool XoxicoaSolenProcessor::canRedo() const
{
    std::lock_guard<std::mutex> lk(libraryMutex_);
    return !redoStack_.empty();
}

void XoxicoaSolenProcessor::undo()
{
    solen::PatchRecipe prev;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        if (undoStack_.empty()) return;
        redoStack_.push_back(captureCurrentRecipe());
        prev = std::move(undoStack_.back());
        undoStack_.pop_back();
    }
    applyRecipeOnMessageThread(prev, false, false);
}

void XoxicoaSolenProcessor::redo()
{
    solen::PatchRecipe next;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        if (redoStack_.empty()) return;
        undoStack_.push_back(captureCurrentRecipe());
        next = std::move(redoStack_.back());
        redoStack_.pop_back();
    }
    applyRecipeOnMessageThread(next, false, false);
}

void XoxicoaSolenProcessor::toggleFavoriteCurrent()
{
    auto extra = getExtraState();
    extra.isFavorite = !extra.isFavorite;
    setExtraState(extra);

    if (extra.isFavorite) {
        auto rec = captureCurrentRecipe();
        std::lock_guard<std::mutex> lk(libraryMutex_);
        bool exists = false;
        for (const auto& f : favorites_)
            if (f.seed == rec.seed && f.name == rec.name) { exists = true; break; }
        if (!exists) {
            favorites_.push_back(std::move(rec));
            if (favorites_.size() > 64) favorites_.erase(favorites_.begin());
        }
    }
}

bool XoxicoaSolenProcessor::isCurrentFavorite() const
{
    return getExtraState().isFavorite;
}

void XoxicoaSolenProcessor::setBreedSlotBFromCurrent()
{
    auto rec = captureCurrentRecipe();
    std::lock_guard<std::mutex> lk(libraryMutex_);
    breedSlotB_ = std::move(rec);
    hasBreedSlotB_ = true;
    statusText_ = "Breed Parent B set: " + breedSlotB_.name;
    patchRevision_.fetch_add(1, std::memory_order_release);
}

juce::String XoxicoaSolenProcessor::getBreedSlotBName() const
{
    std::lock_guard<std::mutex> lk(libraryMutex_);
    return hasBreedSlotB_ ? breedSlotB_.name : juce::String{};
}

std::vector<XoxicoaSolenProcessor::LibraryEntry> XoxicoaSolenProcessor::getHistoryAndFavorites() const
{
    std::lock_guard<std::mutex> lk(libraryMutex_);
    std::vector<LibraryEntry> out;
    for (int i = static_cast<int>(favorites_.size()) - 1; i >= 0; --i) {
        const auto& f = favorites_[static_cast<size_t>(i)];
        out.push_back({ "[FAV] " + f.name + " (" + solen::soundTypeName(f.type) + ")", true, i });
    }
    for (int i = static_cast<int>(history_.size()) - 1; i >= 0; --i) {
        const auto& h = history_[static_cast<size_t>(i)];
        out.push_back({ h.name + " (" + solen::soundTypeName(h.type) + ")", false, i });
    }
    return out;
}

void XoxicoaSolenProcessor::recallHistoryIndex(int idx)
{
    solen::PatchRecipe rec;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        if (idx < 0 || idx >= static_cast<int>(history_.size())) return;
        rec = history_[static_cast<size_t>(idx)];
    }
    applyRecipeOnMessageThread(rec, true, false);
}

void XoxicoaSolenProcessor::recallFavoriteIndex(int idx)
{
    solen::PatchRecipe rec;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        if (idx < 0 || idx >= static_cast<int>(favorites_.size())) return;
        rec = favorites_[static_cast<size_t>(idx)];
    }
    applyRecipeOnMessageThread(rec, true, false);
}

juce::File XoxicoaSolenProcessor::exportCurrentSoundToTempWav()
{
    const auto extra = getExtraState();
    const auto type = static_cast<solen::SoundType>(std::clamp(extra.patchType, 0, solen::kNumSoundTypes - 1));
    const juce::String baseName = "Solen_" + solen::WavExporter::sanitizeFilename(solen::soundTypeName(type))
                                + "_" + solen::WavExporter::sanitizeFilename(extra.patchName)
                                + "_" + juce::String::toHexString(static_cast<int>(extra.randomSeed & 0xFFFF)).toUpperCase();
    const juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("XoxicoaSolen_Exports");
    dir.createDirectory();
    const juce::File outFile = dir.getChildFile(baseName + ".wav");
    if (exportCurrentSoundToFile(outFile, 48000.0))
        return outFile;
    return {};
}

bool XoxicoaSolenProcessor::exportCurrentSoundToFile(const juce::File& destFile, double sampleRate)
{
    const auto params = readParams();
    const auto extra = getExtraState();
    const auto type = static_cast<solen::SoundType>(std::clamp(extra.patchType, 0, solen::kNumSoundTypes - 1));
    std::shared_ptr<const solen::RuntimePatchData> rpd;
    {
        std::lock_guard<std::mutex> lk(patchDataMutex_);
        rpd = currentPatchData_;
    }
    return solen::WavExporter::exportPatchToWav(params, rpd.get(), type, destFile, sampleRate, false);
}

juce::String XoxicoaSolenProcessor::getStatusText() const
{
    std::lock_guard<std::mutex> lk(libraryMutex_);
    return statusText_;
}

void XoxicoaSolenProcessor::copyCurrentPreviewWave(float* dst, int numPoints) const
{
    if (numPoints <= 0) return;
    const int srcMode = static_cast<int>(pOsc1WtSource_->load(std::memory_order_relaxed));
    const float wtPos = pOsc1WtPos_->load(std::memory_order_relaxed);
    if (srcMode == 1) {
        std::shared_ptr<const solen::RuntimePatchData> rpd;
        {
            std::lock_guard<std::mutex> lk(patchDataMutex_);
            rpd = currentPatchData_;
        }
        if (rpd && rpd->customWt.valid) {
            rpd->customWt.fillPreviewWave(wtPos, dst, numPoints);
            return;
        }
    }
    const int table = static_cast<int>(pOsc1Table_->load(std::memory_order_relaxed));
    const int wave  = static_cast<int>(pOsc1Wave_->load(std::memory_order_relaxed));
    const auto& bank = solen::WavetableBank::instance();
    const double dt = 1.0 / 256.0;
    for (int i = 0; i < numPoints; ++i)
        dst[i] = bank.sample(table, wave, wtPos, static_cast<double>(i) / static_cast<double>(numPoints), dt);
}

void XoxicoaSolenProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    auto existingMeta = state.getChildWithName("SolenMeta");
    if (existingMeta.isValid())
        state.removeChild(existingMeta, nullptr);

    state.addChild(solen::serializeExtraState(getExtraState()), -1, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void XoxicoaSolenProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        if (xml->hasTagName(apvts_.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            const auto loadedExtra = solen::deserializeExtraState(tree);

            auto meta = tree.getChildWithName("SolenMeta");
            if (meta.isValid())
                tree.removeChild(meta, nullptr);

            apvts_.replaceState(tree);
            setExtraState(loadedExtra);

            auto setPlain = [this](const char* id, float plain) {
                if (auto* param = apvts_.getParameter(id))
                    param->setValueNotifyingHost(param->convertTo0to1(plain));
            };
            using namespace solen::ParamID;

            // Backward compatibility migration for v0.1.0 (schemaVersion == 1) saved states:
            if (loadedExtra.loadedSchemaVersion < 2) {
                setPlain(osc1Table, 0.0f);
                setPlain(osc1WtPos, 0.0f);
                setPlain(osc1Unison, 2.0f);
                setPlain(osc1Width, 1.0f);
                setPlain(fltType, 0.0f);
                setPlain(fltDrive, 0.0f);
                setPlain(punchAmt, 0.0f);
                setPlain(qualityMode, 1.0f);
                setPlain(env2Attack,  pEnv1Attack_->load(std::memory_order_relaxed));
                setPlain(env2Decay,   pEnv1Decay_->load(std::memory_order_relaxed));
                setPlain(env2Sustain, pEnv1Sustain_->load(std::memory_order_relaxed));
                setPlain(env2Release, pEnv1Release_->load(std::memory_order_relaxed));
            }

            // Backward compatibility migration for v0.1.0 & v0.2.0 (schemaVersion < 3) saved states:
            if (loadedExtra.loadedSchemaVersion < 3) {
                setPlain(osc1WtSource, 0.0f); // Built-in Bank
                setPlain(lfo1Shape, 0.0f);
                setPlain(lfo1Rate, 1.5f);
                setPlain(lfo1ToWt, 0.0f);
                setPlain(lfo1ToCut, 0.0f);
                setPlain(env2ToWt, 0.0f);
                setPlain(macro1, 0.5f);
                setPlain(macro2, 0.5f);
                setPlain(macro3, 0.5f);
                setPlain(macro4, 0.5f);
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new XoxicoaSolenProcessor();
}
