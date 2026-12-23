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

    // Stage 4
    pOsc1Mode_     = apvts_.getRawParameterValue(osc1Mode);
    pOsc1Semi_     = apvts_.getRawParameterValue(osc1Semi);
    pOsc2Mode_     = apvts_.getRawParameterValue(osc2Mode);
    pOsc2Table_    = apvts_.getRawParameterValue(osc2Table);
    pOsc2WtPos_    = apvts_.getRawParameterValue(osc2WtPos);
    pOsc2Semi_     = apvts_.getRawParameterValue(osc2Semi);
    pOsc2Detune_   = apvts_.getRawParameterValue(osc2Detune);
    pOsc2Unison_   = apvts_.getRawParameterValue(osc2Unison);
    pOsc2Width_    = apvts_.getRawParameterValue(osc2Width);
    pOsc2Level_    = apvts_.getRawParameterValue(osc2Level);
    pOsc3Mode_     = apvts_.getRawParameterValue(osc3Mode);
    pOsc3Table_    = apvts_.getRawParameterValue(osc3Table);
    pOsc3WtPos_    = apvts_.getRawParameterValue(osc3WtPos);
    pOsc3Semi_     = apvts_.getRawParameterValue(osc3Semi);
    pOsc3Detune_   = apvts_.getRawParameterValue(osc3Detune);
    pOsc3Unison_   = apvts_.getRawParameterValue(osc3Unison);
    pOsc3Width_    = apvts_.getRawParameterValue(osc3Width);
    pOsc3Level_    = apvts_.getRawParameterValue(osc3Level);
    pNoiseType_    = apvts_.getRawParameterValue(noiseType);
    pNoiseLevel_   = apvts_.getRawParameterValue(noiseLevel);
    pNoiseTone_    = apvts_.getRawParameterValue(noiseTone);
    pEnv3Attack_   = apvts_.getRawParameterValue(env3Attack);
    pEnv3Decay_    = apvts_.getRawParameterValue(env3Decay);
    pEnv3Sustain_  = apvts_.getRawParameterValue(env3Sustain);
    pEnv3Release_  = apvts_.getRawParameterValue(env3Release);
    pLfo1Sync_     = apvts_.getRawParameterValue(lfo1Sync);
    pLfo2Shape_    = apvts_.getRawParameterValue(lfo2Shape);
    pLfo2Rate_     = apvts_.getRawParameterValue(lfo2Rate);
    pLfo2Sync_     = apvts_.getRawParameterValue(lfo2Sync);
    pRandLock_     = apvts_.getRawParameterValue(randLock);

    pFxDistOn_     = apvts_.getRawParameterValue(fxDistOn);
    pFxDistType_   = apvts_.getRawParameterValue(fxDistType);
    pFxDistDrive_  = apvts_.getRawParameterValue(fxDistDrive);
    pFxDistTone_   = apvts_.getRawParameterValue(fxDistTone);
    pFxDistMix_    = apvts_.getRawParameterValue(fxDistMix);
    pFxChorusOn_   = apvts_.getRawParameterValue(fxChorusOn);
    pFxChorusRate_ = apvts_.getRawParameterValue(fxChorusRate);
    pFxChorusDepth_= apvts_.getRawParameterValue(fxChorusDepth);
    pFxChorusMix_  = apvts_.getRawParameterValue(fxChorusMix);
    pFxPhaserOn_   = apvts_.getRawParameterValue(fxPhaserOn);
    pFxPhaserRate_ = apvts_.getRawParameterValue(fxPhaserRate);
    pFxPhaserDepth_= apvts_.getRawParameterValue(fxPhaserDepth);
    pFxPhaserFb_   = apvts_.getRawParameterValue(fxPhaserFb);
    pFxPhaserMix_  = apvts_.getRawParameterValue(fxPhaserMix);
    pFxDelayOn_    = apvts_.getRawParameterValue(fxDelayOn);
    pFxDelaySync_  = apvts_.getRawParameterValue(fxDelaySync);
    pFxDelayTime_  = apvts_.getRawParameterValue(fxDelayTime);
    pFxDelayFb_    = apvts_.getRawParameterValue(fxDelayFb);
    pFxDelayTone_  = apvts_.getRawParameterValue(fxDelayTone);
    pFxDelayMix_   = apvts_.getRawParameterValue(fxDelayMix);
    pFxReverbOn_   = apvts_.getRawParameterValue(fxReverbOn);
    pFxReverbSize_ = apvts_.getRawParameterValue(fxReverbSize);
    pFxReverbDamp_ = apvts_.getRawParameterValue(fxReverbDamp);
    pFxReverbMix_  = apvts_.getRawParameterValue(fxReverbMix);
    pFxEqOn_       = apvts_.getRawParameterValue(fxEqOn);
    pFxEqLow_      = apvts_.getRawParameterValue(fxEqLow);
    pFxEqMid_      = apvts_.getRawParameterValue(fxEqMid);
    pFxEqHigh_     = apvts_.getRawParameterValue(fxEqHigh);
    pFxCompOn_     = apvts_.getRawParameterValue(fxCompOn);
    pFxCompThresh_ = apvts_.getRawParameterValue(fxCompThresh);
    pFxCompRatio_  = apvts_.getRawParameterValue(fxCompRatio);
    pFxCompMakeup_ = apvts_.getRawParameterValue(fxCompMakeup);
    pFxCompMix_    = apvts_.getRawParameterValue(fxCompMix);
    pTuningMode_   = apvts_.getRawParameterValue(tuningMode);

    // Seed counter varied cleanly per instance using clock + pointer address (never shared mutable global)
    const auto nowNs = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    seedCounter_.store(nowNs ^ reinterpret_cast<uintptr_t>(this) ^ 0x501E300012345678ULL, std::memory_order_relaxed);

    loadPersistentFavorites();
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

    // Stage 4
    p.osc1Mode        = static_cast<int>(pOsc1Mode_->load(std::memory_order_relaxed));
    p.osc1Semi        = static_cast<int>(pOsc1Semi_->load(std::memory_order_relaxed));
    p.osc2Mode        = static_cast<int>(pOsc2Mode_->load(std::memory_order_relaxed));
    p.osc2Table       = static_cast<int>(pOsc2Table_->load(std::memory_order_relaxed));
    p.osc2WtPos       = pOsc2WtPos_->load(std::memory_order_relaxed);
    p.osc2Semi        = static_cast<int>(pOsc2Semi_->load(std::memory_order_relaxed));
    p.osc2DetuneCents = pOsc2Detune_->load(std::memory_order_relaxed);
    p.osc2Unison      = static_cast<int>(pOsc2Unison_->load(std::memory_order_relaxed));
    p.osc2Width       = pOsc2Width_->load(std::memory_order_relaxed);
    p.osc2Level       = pOsc2Level_->load(std::memory_order_relaxed);

    p.osc3Mode        = static_cast<int>(pOsc3Mode_->load(std::memory_order_relaxed));
    p.osc3Table       = static_cast<int>(pOsc3Table_->load(std::memory_order_relaxed));
    p.osc3WtPos       = pOsc3WtPos_->load(std::memory_order_relaxed);
    p.osc3Semi        = static_cast<int>(pOsc3Semi_->load(std::memory_order_relaxed));
    p.osc3DetuneCents = pOsc3Detune_->load(std::memory_order_relaxed);
    p.osc3Unison      = static_cast<int>(pOsc3Unison_->load(std::memory_order_relaxed));
    p.osc3Width       = pOsc3Width_->load(std::memory_order_relaxed);
    p.osc3Level       = pOsc3Level_->load(std::memory_order_relaxed);

    p.noiseType       = static_cast<int>(pNoiseType_->load(std::memory_order_relaxed));
    p.noiseLevel      = pNoiseLevel_->load(std::memory_order_relaxed);
    p.noiseTone       = pNoiseTone_->load(std::memory_order_relaxed);

    p.env3AttackMs    = pEnv3Attack_->load(std::memory_order_relaxed);
    p.env3DecayMs     = pEnv3Decay_->load(std::memory_order_relaxed);
    p.env3Sustain     = pEnv3Sustain_->load(std::memory_order_relaxed);
    p.env3ReleaseMs   = pEnv3Release_->load(std::memory_order_relaxed);

    p.lfo1Sync        = static_cast<int>(pLfo1Sync_->load(std::memory_order_relaxed));
    p.lfo2Shape       = static_cast<int>(pLfo2Shape_->load(std::memory_order_relaxed));
    p.lfo2RateHz      = pLfo2Rate_->load(std::memory_order_relaxed);
    p.lfo2Sync        = static_cast<int>(pLfo2Sync_->load(std::memory_order_relaxed));
    p.randLock        = (pRandLock_->load(std::memory_order_relaxed) >= 0.5f);

    p.fx.distOn       = (pFxDistOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.distType     = static_cast<int>(pFxDistType_->load(std::memory_order_relaxed));
    p.fx.distDrive    = pFxDistDrive_->load(std::memory_order_relaxed);
    p.fx.distTone     = pFxDistTone_->load(std::memory_order_relaxed);
    p.fx.distMix      = pFxDistMix_->load(std::memory_order_relaxed);

    p.fx.chorusOn     = (pFxChorusOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.chorusRateHz = pFxChorusRate_->load(std::memory_order_relaxed);
    p.fx.chorusDepth  = pFxChorusDepth_->load(std::memory_order_relaxed);
    p.fx.chorusMix    = pFxChorusMix_->load(std::memory_order_relaxed);

    p.fx.phaserOn       = (pFxPhaserOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.phaserRateHz   = pFxPhaserRate_->load(std::memory_order_relaxed);
    p.fx.phaserDepth    = pFxPhaserDepth_->load(std::memory_order_relaxed);
    p.fx.phaserFeedback = pFxPhaserFb_->load(std::memory_order_relaxed);
    p.fx.phaserMix      = pFxPhaserMix_->load(std::memory_order_relaxed);

    p.fx.delayOn       = (pFxDelayOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.delaySync     = static_cast<int>(pFxDelaySync_->load(std::memory_order_relaxed));
    p.fx.delayTimeMs   = pFxDelayTime_->load(std::memory_order_relaxed);
    p.fx.delayFeedback = pFxDelayFb_->load(std::memory_order_relaxed);
    p.fx.delayTone     = pFxDelayTone_->load(std::memory_order_relaxed);
    p.fx.delayMix      = pFxDelayMix_->load(std::memory_order_relaxed);

    p.fx.reverbOn     = (pFxReverbOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.reverbSize   = pFxReverbSize_->load(std::memory_order_relaxed);
    p.fx.reverbDamp   = pFxReverbDamp_->load(std::memory_order_relaxed);
    p.fx.reverbMix    = pFxReverbMix_->load(std::memory_order_relaxed);

    p.fx.eqOn         = (pFxEqOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.eqLowDb      = pFxEqLow_->load(std::memory_order_relaxed);
    p.fx.eqMidDb      = pFxEqMid_->load(std::memory_order_relaxed);
    p.fx.eqHighDb     = pFxEqHigh_->load(std::memory_order_relaxed);

    p.fx.compOn       = (pFxCompOn_->load(std::memory_order_relaxed) >= 0.5f);
    p.fx.compThreshDb = pFxCompThresh_->load(std::memory_order_relaxed);
    p.fx.compRatio    = pFxCompRatio_->load(std::memory_order_relaxed);
    p.fx.compMakeupDb = pFxCompMakeup_->load(std::memory_order_relaxed);
    p.fx.compMix      = pFxCompMix_->load(std::memory_order_relaxed);

    p.tuningMode      = static_cast<int>(pTuningMode_->load(std::memory_order_relaxed));
    p.hostBpm         = lastHostBpm_.load(std::memory_order_relaxed);

    return p;
}

void XoxicoaSolenProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    audioInBlock_.fetch_add(1, std::memory_order_acquire);
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto bpmOpt = pos->getBpm()) {
                if (*bpmOpt >= 20.0 && *bpmOpt <= 300.0)
                    lastHostBpm_.store(*bpmOpt, std::memory_order_relaxed);
            }
        }
    }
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

    next->numModRoutes = std::min(static_cast<int>(extra.modRoutes.size()), solen::kMaxModRoutes);
    for (int i = 0; i < next->numModRoutes; ++i)
        next->modRoutes[static_cast<size_t>(i)] = extra.modRoutes[static_cast<size_t>(i)];

    next->fxOrder = extra.fxOrder;
    next->randomSeed = extra.randomSeed;

    if (extra.scalaText.isNotEmpty()) {
        juce::String desc;
        if (solen::MicrotuningTable::parseScalaText(extra.scalaText, next->customScala, desc))
            next->hasCustomScala = true;
    }

    if (!extra.customSample.mono.empty()) {
        next->customSample.mono = extra.customSample.mono;
        next->customSample.sampleRate = extra.customSample.sampleRate;
        next->customSample.rootFreqHz = extra.customSample.rootFreqHz;
        next->customSample.valid = true;
    }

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
    rec.modRoutes = extra.modRoutes;
    rec.fxOrder = extra.fxOrder;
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

    // Stage 4
    setPlain(osc1Mode,       static_cast<float>(p.osc1Mode));
    setPlain(osc1Semi,       static_cast<float>(p.osc1Semi));
    setPlain(osc2Mode,       static_cast<float>(p.osc2Mode));
    setPlain(osc2Table,      static_cast<float>(p.osc2Table));
    setPlain(osc2WtPos,      p.osc2WtPos);
    setPlain(osc2Semi,       static_cast<float>(p.osc2Semi));
    setPlain(osc2Detune,     p.osc2DetuneCents);
    setPlain(osc2Unison,     static_cast<float>(p.osc2Unison));
    setPlain(osc2Width,      p.osc2Width);
    setPlain(osc2Level,      p.osc2Level);
    setPlain(osc3Mode,       static_cast<float>(p.osc3Mode));
    setPlain(osc3Table,      static_cast<float>(p.osc3Table));
    setPlain(osc3WtPos,      p.osc3WtPos);
    setPlain(osc3Semi,       static_cast<float>(p.osc3Semi));
    setPlain(osc3Detune,     p.osc3DetuneCents);
    setPlain(osc3Unison,     static_cast<float>(p.osc3Unison));
    setPlain(osc3Width,      p.osc3Width);
    setPlain(osc3Level,      p.osc3Level);
    setPlain(noiseType,      static_cast<float>(p.noiseType));
    setPlain(noiseLevel,     p.noiseLevel);
    setPlain(noiseTone,      p.noiseTone);
    setPlain(env3Attack,     p.env3AttackMs);
    setPlain(env3Decay,      p.env3DecayMs);
    setPlain(env3Sustain,    p.env3Sustain);
    setPlain(env3Release,    p.env3ReleaseMs);
    setPlain(lfo1Sync,       static_cast<float>(p.lfo1Sync));
    setPlain(lfo2Shape,      static_cast<float>(p.lfo2Shape));
    setPlain(lfo2Rate,       p.lfo2RateHz);
    setPlain(lfo2Sync,       static_cast<float>(p.lfo2Sync));

    setPlain(fxDistOn,       p.fx.distOn ? 1.0f : 0.0f);
    setPlain(fxDistType,     static_cast<float>(p.fx.distType));
    setPlain(fxDistDrive,    p.fx.distDrive);
    setPlain(fxDistTone,     p.fx.distTone);
    setPlain(fxDistMix,      p.fx.distMix);
    setPlain(fxChorusOn,     p.fx.chorusOn ? 1.0f : 0.0f);
    setPlain(fxChorusRate,   p.fx.chorusRateHz);
    setPlain(fxChorusDepth,  p.fx.chorusDepth);
    setPlain(fxChorusMix,    p.fx.chorusMix);
    setPlain(fxPhaserOn,     p.fx.phaserOn ? 1.0f : 0.0f);
    setPlain(fxPhaserRate,   p.fx.phaserRateHz);
    setPlain(fxPhaserDepth,  p.fx.phaserDepth);
    setPlain(fxPhaserFb,     p.fx.phaserFeedback);
    setPlain(fxPhaserMix,    p.fx.phaserMix);
    setPlain(fxDelayOn,      p.fx.delayOn ? 1.0f : 0.0f);
    setPlain(fxDelaySync,    static_cast<float>(p.fx.delaySync));
    setPlain(fxDelayTime,    p.fx.delayTimeMs);
    setPlain(fxDelayFb,      p.fx.delayFeedback);
    setPlain(fxDelayTone,    p.fx.delayTone);
    setPlain(fxDelayMix,     p.fx.delayMix);
    setPlain(fxReverbOn,     p.fx.reverbOn ? 1.0f : 0.0f);
    setPlain(fxReverbSize,   p.fx.reverbSize);
    setPlain(fxReverbDamp,   p.fx.reverbDamp);
    setPlain(fxReverbMix,    p.fx.reverbMix);
    setPlain(fxEqOn,         p.fx.eqOn ? 1.0f : 0.0f);
    setPlain(fxEqLow,        p.fx.eqLowDb);
    setPlain(fxEqMid,        p.fx.eqMidDb);
    setPlain(fxEqHigh,       p.fx.eqHighDb);
    setPlain(fxCompOn,       p.fx.compOn ? 1.0f : 0.0f);
    setPlain(fxCompThresh,   p.fx.compThreshDb);
    setPlain(fxCompRatio,    p.fx.compRatio);
    setPlain(fxCompMakeup,   p.fx.compMakeupDb);
    setPlain(fxCompMix,      p.fx.compMix);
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
    if (rec.isGenerated) currentFactoryPresetIndex_.store(-1, std::memory_order_release);
    extra.isFavorite = false;
    extra.macros = rec.macros;
    extra.modRoutes = rec.modRoutes;
    extra.fxOrder = rec.fxOrder;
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

        // Compare against factory preset library of the same SoundType as well as recent session results
        {
            const auto targetType = (job.action == GenAction::Generate || job.action == GenAction::Breed)
                ? static_cast<solen::SoundType>(std::clamp(job.controls.type, 0, solen::kNumSoundTypes - 1))
                : job.currentBase.type;
            const auto& bankFps = solen::FactoryPresetBank::instance().getFingerprintsForType(targetType);
            job.recentFps.insert(job.recentFps.end(), bankFps.begin(), bankFps.end());
        }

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
                    statusText_ = "Score " + juce::String(static_cast<int>(std::round(winner.score.totalScore)))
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

    {
        const auto targetType = (action == GenAction::Generate || action == GenAction::Breed)
            ? static_cast<solen::SoundType>(std::clamp(controls.type, 0, solen::kNumSoundTypes - 1))
            : curBase.type;
        const auto& bankFps = solen::FactoryPresetBank::instance().getFingerprintsForType(targetType);
        recentFps.insert(recentFps.end(), bankFps.begin(), bankFps.end());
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
        statusText_ = "Score " + juce::String(static_cast<int>(std::round(winner.score.totalScore))) + "/100";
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
    const int curIdx = currentFactoryPresetIndex_.load(std::memory_order_acquire);
    if (curIdx >= 0 && curIdx < solen::FactoryPresetBank::kNumPresets) {
        {
            std::lock_guard<std::mutex> lk(libraryMutex_);
            factoryFavorites_[static_cast<size_t>(curIdx)] = extra.isFavorite;
        }
        savePersistentFavorites();
    }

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


// --- Stage 4 Implementations ---

std::vector<solen::ModRoute> XoxicoaSolenProcessor::getModRoutes() const
{
    return getExtraState().modRoutes;
}

void XoxicoaSolenProcessor::addOrUpdateModRoute(solen::ModSource src, solen::ModDest dst, float depth)
{
    if (dst == solen::ModDest::None) return;
    auto extra = getExtraState();
    for (auto& rt : extra.modRoutes) {
        if (rt.source == src && rt.dest == dst) {
            rt.depth = std::clamp(depth, -1.0f, 1.0f);
            rt.enabled = true;
            setExtraState(extra);
            return;
        }
    }
    if (static_cast<int>(extra.modRoutes.size()) < solen::kMaxModRoutes) {
        extra.modRoutes.push_back({ src, dst, std::clamp(depth, -1.0f, 1.0f), true });
        setExtraState(extra);
    }
}

void XoxicoaSolenProcessor::setModRouteDepth(int index, float depth)
{
    auto extra = getExtraState();
    if (index < 0 || index >= static_cast<int>(extra.modRoutes.size())) return;
    extra.modRoutes[static_cast<size_t>(index)].depth = std::clamp(depth, -1.0f, 1.0f);
    setExtraState(extra);
}

void XoxicoaSolenProcessor::setModRouteEnabled(int index, bool enabled)
{
    auto extra = getExtraState();
    if (index < 0 || index >= static_cast<int>(extra.modRoutes.size())) return;
    extra.modRoutes[static_cast<size_t>(index)].enabled = enabled;
    setExtraState(extra);
}

void XoxicoaSolenProcessor::removeModRoute(int index)
{
    auto extra = getExtraState();
    if (index < 0 || index >= static_cast<int>(extra.modRoutes.size())) return;
    extra.modRoutes.erase(extra.modRoutes.begin() + index);
    setExtraState(extra);
}

void XoxicoaSolenProcessor::clearModRoutes()
{
    auto extra = getExtraState();
    extra.modRoutes.clear();
    setExtraState(extra);
}

std::array<int, solen::kNumEffects> XoxicoaSolenProcessor::getFxOrder() const
{
    return getExtraState().fxOrder;
}

void XoxicoaSolenProcessor::setFxOrder(const std::array<int, solen::kNumEffects>& order)
{
    std::array<bool, solen::kNumEffects> seen{};
    for (int v : order) {
        if (v < 0 || v >= solen::kNumEffects || seen[static_cast<size_t>(v)]) return;
        seen[static_cast<size_t>(v)] = true;
    }
    auto extra = getExtraState();
    extra.fxOrder = order;
    setExtraState(extra);
}

void XoxicoaSolenProcessor::moveFxSlot(int fromIdx, int toIdx)
{
    if (fromIdx < 0 || fromIdx >= solen::kNumEffects || toIdx < 0 || toIdx >= solen::kNumEffects || fromIdx == toIdx)
        return;
    auto order = getFxOrder();
    const int item = order[static_cast<size_t>(fromIdx)];
    if (fromIdx < toIdx) {
        for (int i = fromIdx; i < toIdx; ++i)
            order[static_cast<size_t>(i)] = order[static_cast<size_t>(i + 1)];
    } else {
        for (int i = fromIdx; i > toIdx; --i)
            order[static_cast<size_t>(i)] = order[static_cast<size_t>(i - 1)];
    }
    order[static_cast<size_t>(toIdx)] = item;
    setFxOrder(order);
}

solen::EmbeddedWavetable XoxicoaSolenProcessor::getEditableWavetable()
{
    auto extra = getExtraState();
    if (!extra.wavetables.empty() && extra.wavetables[0].frameCount >= 1 && extra.wavetables[0].frameSize == solen::WavetableBank::kTableSize)
        return extra.wavetables[0];

    // Seed an 8-frame wavetable from the currently selected bank table so the user always has a live editable table
    const int bankIdx = static_cast<int>(pOsc1Table_->load(std::memory_order_relaxed));
    const int legacyWave = static_cast<int>(pOsc1Wave_->load(std::memory_order_relaxed));
    solen::EmbeddedWavetable wt;
    wt.slot = 0;
    wt.name = "Hand Edited";
    wt.frameCount = 8;
    wt.frameSize = solen::WavetableBank::kTableSize;
    wt.samples.resize(static_cast<size_t>(wt.frameCount * wt.frameSize), 0.0f);
    const auto& bank = solen::WavetableBank::instance();
    for (int f = 0; f < wt.frameCount; ++f) {
        const float pos = static_cast<float>(f) / static_cast<float>(wt.frameCount - 1);
        for (int i = 0; i < wt.frameSize; ++i) {
            const double ph = static_cast<double>(i) / static_cast<double>(wt.frameSize);
            wt.samples[static_cast<size_t>(f * wt.frameSize + i)] = bank.sample(bankIdx, legacyWave, pos, ph, 1.0 / 2048.0);
        }
    }
    return wt;
}

void XoxicoaSolenProcessor::setEditableWavetable(const solen::EmbeddedWavetable& wt, bool switchOsc1ToCustom)
{
    auto extra = getExtraState();
    if (extra.wavetables.empty())
        extra.wavetables.push_back(wt);
    else
        extra.wavetables[0] = wt;

    engine_.requestPatchSwapFade();
    setExtraState(extra);

    if (switchOsc1ToCustom) {
        if (auto* param = apvts_.getParameter(solen::ParamID::osc1WtSource))
            param->setValueNotifyingHost(param->convertTo0to1(1.0f));
    }
}

void XoxicoaSolenProcessor::seedEditableWavetableFromBank(int bankTableIdx)
{
    solen::EmbeddedWavetable wt;
    wt.slot = 0;
    wt.name = "Edited Bank " + juce::String(bankTableIdx + 1);
    wt.frameCount = 8;
    wt.frameSize = solen::WavetableBank::kTableSize;
    wt.samples.resize(static_cast<size_t>(wt.frameCount * wt.frameSize), 0.0f);
    const auto& bank = solen::WavetableBank::instance();
    for (int f = 0; f < wt.frameCount; ++f) {
        const float pos = static_cast<float>(f) / static_cast<float>(wt.frameCount - 1);
        for (int i = 0; i < wt.frameSize; ++i) {
            const double ph = static_cast<double>(i) / static_cast<double>(wt.frameSize);
            wt.samples[static_cast<size_t>(f * wt.frameSize + i)] = bank.sample(bankTableIdx, 2, pos, ph, 1.0 / 2048.0);
        }
    }
    setEditableWavetable(wt, true);
}

bool XoxicoaSolenProcessor::loadScalaText(const juce::String& sclText, const juce::String& name)
{
    solen::MicrotuningTable testTable;
    juce::String desc;
    if (!solen::MicrotuningTable::parseScalaText(sclText, testTable, desc))
        return false;

    auto extra = getExtraState();
    extra.scalaText = sclText;
    extra.scalaName = name.isNotEmpty() ? name : desc;
    setExtraState(extra);

    if (auto* param = apvts_.getParameter(solen::ParamID::tuningMode))
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(solen::TuningMode::CustomScala)));
    return true;
}

bool XoxicoaSolenProcessor::loadScalaFile(const juce::File& file)
{
    if (!file.existsAsFile()) return false;
    return loadScalaText(file.loadFileAsString(), file.getFileNameWithoutExtension());
}

juce::String XoxicoaSolenProcessor::getScalaName() const
{
    return getExtraState().scalaName;
}

bool XoxicoaSolenProcessor::loadCustomSampleFile(const juce::File& file)
{
    if (!file.existsAsFile()) return false;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0) return false;

    // Limit custom sample to 4 seconds max to keep DAW project state lean
    const int maxSamples = static_cast<int>(std::min<juce::int64>(reader->lengthInSamples, static_cast<juce::int64>(reader->sampleRate * 4.0)));
    juce::AudioBuffer<float> tmp(static_cast<int>(reader->numChannels), maxSamples);
    reader->read(&tmp, 0, maxSamples, 0, true, true);

    solen::EmbeddedSample smp;
    smp.name = file.getFileNameWithoutExtension();
    smp.sampleRate = reader->sampleRate;
    smp.rootFreqHz = 261.6255653;
    smp.mono.resize(static_cast<size_t>(maxSamples), 0.0f);

    float peak = 1.0e-5f;
    for (int i = 0; i < maxSamples; ++i) {
        float sum = 0.0f;
        for (int ch = 0; ch < tmp.getNumChannels(); ++ch)
            sum += tmp.getSample(ch, i);
        const float v = sum / static_cast<float>(std::max(1, tmp.getNumChannels()));
        smp.mono[static_cast<size_t>(i)] = v;
        peak = std::max(peak, std::abs(v));
    }
    const float norm = 0.92f / peak;
    for (float& x : smp.mono) x *= norm;

    auto extra = getExtraState();
    extra.customSample = std::move(smp);
    setExtraState(extra);
    return true;
}

juce::String XoxicoaSolenProcessor::getCustomSampleName() const
{
    return getExtraState().customSample.name;
}

void XoxicoaSolenProcessor::rerollRandomSeed()
{
    auto extra = getExtraState();
    extra.randomSeed = nextSeed();
    setExtraState(extra);
}


void XoxicoaSolenProcessor::loadFactoryPreset(int index)
{
    const auto& bank = solen::FactoryPresetBank::instance();
    if (bank.size() <= 0) return;
    const int clamped = ((index % bank.size()) + bank.size()) % bank.size();
    auto rec = bank.buildRecipe(clamped);
    const auto& m = bank.meta(clamped);

    currentFactoryPresetIndex_.store(clamped, std::memory_order_release);
    applyRecipeOnMessageThread(rec, true, false);

    // Sync favorite state for this factory preset
    bool isFav = false;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        isFav = factoryFavorites_[static_cast<size_t>(clamped)];
        statusText_ = "Factory " + juce::String(clamped + 1) + "/" + juce::String(bank.size())
                    + "  |  " + juce::String(solen::soundTypeName(m.type))
                    + " · " + juce::String(solen::soundMoodName(m.mood))
                    + "  —  " + m.description;
    }
    auto extra = getExtraState();
    extra.isFavorite = isFav;
    setExtraState(extra);
    patchRevision_.fetch_add(1, std::memory_order_release);
}

void XoxicoaSolenProcessor::loadNextFactoryPreset()
{
    const int cur = currentFactoryPresetIndex_.load(std::memory_order_acquire);
    loadFactoryPreset(cur < 0 ? 0 : cur + 1);
}

void XoxicoaSolenProcessor::loadPrevFactoryPreset()
{
    const int cur = currentFactoryPresetIndex_.load(std::memory_order_acquire);
    const int n = solen::FactoryPresetBank::instance().size();
    loadFactoryPreset(cur < 0 ? (n - 1) : (cur - 1 + n) % n);
}

bool XoxicoaSolenProcessor::isFactoryPresetFavorite(int index) const
{
    if (index < 0 || index >= solen::FactoryPresetBank::kNumPresets) return false;
    std::lock_guard<std::mutex> lk(libraryMutex_);
    return factoryFavorites_[static_cast<size_t>(index)];
}

namespace {
std::mutex& favoritesFileMutex()
{
    static std::mutex m;
    return m;
}
juce::File& favoritesFileOverrideRef()
{
    static juce::File f;
    return f;
}
} // namespace

void XoxicoaSolenProcessor::setFavoritesFileOverride(const juce::File& file)
{
    std::lock_guard<std::mutex> lk(favoritesFileMutex());
    favoritesFileOverrideRef() = file;
}

juce::File XoxicoaSolenProcessor::getFavoritesFile()
{
    std::lock_guard<std::mutex> lk(favoritesFileMutex());
    if (favoritesFileOverrideRef() != juce::File())
        return favoritesFileOverrideRef();
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Xoxicoa")
        .getChildFile("Solen")
        .getChildFile("favorites.json");
}

void XoxicoaSolenProcessor::loadPersistentFavorites()
{
    const juce::File file = getFavoritesFile();
    if (!file.existsAsFile()) return;

    const juce::String jsonText = file.loadFileAsString();
    if (jsonText.isEmpty()) return;

    const juce::var parsed = juce::JSON::parse(jsonText);
    if (!parsed.isObject()) return;

    const auto* arr = parsed.getProperty("factoryFavorites", juce::var()).getArray();
    if (arr == nullptr) return;

    const auto& bank = solen::FactoryPresetBank::instance();
    std::array<bool, solen::FactoryPresetBank::kNumPresets> loaded{};
    for (const auto& item : *arr) {
        int idx = -1;
        juce::String name;
        if (item.isInt() || item.isInt64()) {
            idx = static_cast<int>(item);
        } else if (item.isObject()) {
            if (item.hasProperty("index"))
                idx = static_cast<int>(item.getProperty("index", -1));
            name = item.getProperty("name", "").toString();
        }
        if (idx >= 0 && idx < bank.size()) {
            if (name.isEmpty() || bank.meta(idx).name == name) {
                loaded[static_cast<size_t>(idx)] = true;
                continue;
            }
        }
        if (name.isNotEmpty()) {
            for (int i = 0; i < bank.size(); ++i) {
                if (bank.meta(i).name == name) {
                    loaded[static_cast<size_t>(i)] = true;
                    break;
                }
            }
        }
    }

    std::lock_guard<std::mutex> lk(libraryMutex_);
    factoryFavorites_ = loaded;
}

bool XoxicoaSolenProcessor::savePersistentFavorites() const
{
    std::array<bool, solen::FactoryPresetBank::kNumPresets> snapshot{};
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        snapshot = factoryFavorites_;
    }

    const juce::File file = getFavoritesFile();
    if (file == juce::File()) return false;
    const juce::File parent = file.getParentDirectory();
    if (!parent.exists()) {
        if (!parent.createDirectory().wasOk())
            return false;
    }

    const auto& bank = solen::FactoryPresetBank::instance();
    juce::Array<juce::var> favArr;
    for (int i = 0; i < bank.size(); ++i) {
        if (snapshot[static_cast<size_t>(i)]) {
            auto* obj = new juce::DynamicObject();
            obj->setProperty("index", i);
            obj->setProperty("name", bank.meta(i).name);
            favArr.add(juce::var(obj));
        }
    }

    auto* root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("factoryFavorites", favArr);
    const juce::String text = juce::JSON::toString(juce::var(root), false);

    // Atomic write via sibling temp file + moveFileTo (safe across concurrent instances)
    std::lock_guard<std::mutex> lk(favoritesFileMutex());
    const juce::File tmp = parent.getChildFile(
        file.getFileName() + ".tmp." + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64()));
    if (!tmp.replaceWithText(text))
        return false;
    if (!tmp.moveFileTo(file)) {
        tmp.deleteFile();
        return file.replaceWithText(text);
    }
    return true;
}

void XoxicoaSolenProcessor::toggleFactoryPresetFavorite(int index)
{
    if (index < 0 || index >= solen::FactoryPresetBank::kNumPresets) return;
    bool nowFav = false;
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        factoryFavorites_[static_cast<size_t>(index)] = !factoryFavorites_[static_cast<size_t>(index)];
        nowFav = factoryFavorites_[static_cast<size_t>(index)];
    }
    savePersistentFavorites();
    if (currentFactoryPresetIndex_.load(std::memory_order_acquire) == index) {
        auto extra = getExtraState();
        extra.isFavorite = nowFav;
        setExtraState(extra);
    }
    patchRevision_.fetch_add(1, std::memory_order_release);
}

bool XoxicoaSolenProcessor::saveUserPresetToFile(const juce::File& file)
{
    juce::MemoryBlock mb;
    getStateInformation(mb);
    if (mb.getSize() == 0) return false;
    return file.replaceWithData(mb.getData(), mb.getSize());
}

bool XoxicoaSolenProcessor::loadUserPresetFromFile(const juce::File& file)
{
    if (!file.existsAsFile()) return false;
    juce::MemoryBlock mb;
    if (!file.loadFileAsData(mb) || mb.getSize() == 0) return false;
    currentFactoryPresetIndex_.store(-1, std::memory_order_release);
    setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
    {
        std::lock_guard<std::mutex> lk(libraryMutex_);
        statusText_ = "Loaded user preset: " + file.getFileNameWithoutExtension();
    }
    patchRevision_.fetch_add(1, std::memory_order_release);
    return true;
}

int XoxicoaSolenProcessor::getActiveFxCount() const noexcept
{
    const auto p = readParams();
    int c = 0;
    if (p.fx.distOn)   ++c;
    if (p.fx.chorusOn) ++c;
    if (p.fx.phaserOn) ++c;
    if (p.fx.delayOn)  ++c;
    if (p.fx.reverbOn) ++c;
    if (p.fx.eqOn)     ++c;
    if (p.fx.compOn)   ++c;
    return c;
}

juce::String XoxicoaSolenProcessor::getActiveEngineSummary() const
{
    const auto p = readParams();
    const auto extra = getExtraState();
    juce::String s;
    s << "OSC1: " << solen::oscModeName(static_cast<solen::OscMode>(p.osc1Mode));
    if (p.osc2Level > 0.01f)
        s << "  ·  OSC2: " << solen::oscModeName(static_cast<solen::OscMode>(p.osc2Mode));
    if (p.osc3Level > 0.01f)
        s << "  ·  OSC3: " << solen::oscModeName(static_cast<solen::OscMode>(p.osc3Mode));
    static constexpr const char* kFlt[5] = { "Ladder 24dB", "SVF LP", "SVF BP", "SVF HP", "Split-Fold" };
    s << "  ·  " << kFlt[std::clamp(p.fltType, 0, 4)];
    const int fxC = getActiveFxCount();
    s << "  ·  " << fxC << " FX";
    if (!extra.modRoutes.empty())
        s << "  ·  " << static_cast<int>(extra.modRoutes.size()) << " Mod";
    return s;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new XoxicoaSolenProcessor();
}
