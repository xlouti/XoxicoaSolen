#include "PluginProcessor.h"
#include "PluginEditor.h"

XoxicoaSolenProcessor::XoxicoaSolenProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "SolenState", solen::createParameterLayout())
{
    using namespace solen::ParamID;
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
}

void XoxicoaSolenProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    engine_.prepare(sampleRate);
}

void XoxicoaSolenProcessor::releaseResources()
{
    engine_.reset();
}

bool XoxicoaSolenProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

solen::EngineParams XoxicoaSolenProcessor::readParams() const noexcept
{
    solen::EngineParams p;
    p.osc1Wave        = static_cast<int>(std::round(pOsc1Wave_->load(std::memory_order_relaxed)));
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
    p.voiceMode       = static_cast<int>(std::round(pVoiceMode_->load(std::memory_order_relaxed)));
    p.glideMs         = pGlideMs_->load(std::memory_order_relaxed);
    p.pitchBendRange  = static_cast<int>(std::round(pBendRange_->load(std::memory_order_relaxed)));
    p.velSens         = pVelSens_->load(std::memory_order_relaxed);
    p.masterGainDb    = pMasterGain_->load(std::memory_order_relaxed);

    p.osc1Table       = static_cast<int>(std::round(pOsc1Table_->load(std::memory_order_relaxed)));
    p.osc1WtPos       = pOsc1WtPos_->load(std::memory_order_relaxed);
    p.osc1Unison      = static_cast<int>(std::round(pOsc1Unison_->load(std::memory_order_relaxed)));
    p.osc1Width       = pOsc1Width_->load(std::memory_order_relaxed);
    p.fltType         = static_cast<int>(std::round(pFltType_->load(std::memory_order_relaxed)));
    p.fltSplitMode    = static_cast<int>(std::round(pFltSplitMode_->load(std::memory_order_relaxed)));
    p.fltDrive        = pFltDrive_->load(std::memory_order_relaxed);
    p.env2AttackMs    = pEnv2Attack_->load(std::memory_order_relaxed);
    p.env2DecayMs     = pEnv2Decay_->load(std::memory_order_relaxed);
    p.env2Sustain     = pEnv2Sustain_->load(std::memory_order_relaxed);
    p.env2ReleaseMs   = pEnv2Release_->load(std::memory_order_relaxed);
    p.punchAmtSt      = pPunchAmt_->load(std::memory_order_relaxed);
    p.punchDecayMs    = pPunchDecay_->load(std::memory_order_relaxed);
    p.qualityMode     = static_cast<int>(std::round(pQualityMode_->load(std::memory_order_relaxed)));
    return p;
}

void XoxicoaSolenProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto params = readParams();
    engine_.processBlock(buffer, midiMessages, params);
}

juce::AudioProcessorEditor* XoxicoaSolenProcessor::createEditor()
{
    return new XoxicoaSolenEditor(*this);
}

void XoxicoaSolenProcessor::setExtraState(const solen::ExtraPluginState& s)
{
    juce::SpinLock::ScopedLockType sl(extraStateLock_);
    extraState_ = s;
    engine_.setRandomSeed(extraState_.randomSeed);
}

solen::ExtraPluginState XoxicoaSolenProcessor::getExtraState() const
{
    juce::SpinLock::ScopedLockType sl(extraStateLock_);
    return extraState_;
}

void XoxicoaSolenProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    auto oldMeta = state.getChildWithName("SolenMeta");
    if (oldMeta.isValid())
        state.removeChild(oldMeta, nullptr);

    {
        juce::SpinLock::ScopedLockType sl(extraStateLock_);
        state.addChild(solen::serializeExtraState(extraState_), -1, nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void XoxicoaSolenProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        if (xml->hasTagName(apvts_.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            const auto loadedExtra = solen::deserializeExtraState(tree);
            auto meta = tree.getChildWithName("SolenMeta");
            if (meta.isValid())
                tree.removeChild(meta, nullptr);

            apvts_.replaceState(tree);
            setExtraState(loadedExtra);

            // Backward compatibility migration for v0.1.0 (schemaVersion == 1) saved states:
            // Preserve exact Stage 1 oscillator, Ladder 24dB filter, and coupled filter envelope behavior.
            if (loadedExtra.loadedSchemaVersion < 2) {
                auto setPlain = [this](const char* id, float plain) {
                    if (auto* param = apvts_.getParameter(id))
                        param->setValueNotifyingHost(param->convertTo0to1(plain));
                };
                using namespace solen::ParamID;
                setPlain(osc1Table, 0.0f);    // Classic
                setPlain(osc1WtPos, 0.0f);    // Pure Stage 1 wave
                setPlain(osc1Unison, 2.0f);   // Stage 1 L/R pair (collapses to mono when detune == 0)
                setPlain(osc1Width, 1.0f);    // Full L/R stereo when detune > 0
                setPlain(fltType, 0.0f);      // Ladder 24dB
                setPlain(fltDrive, 0.0f);     // Clean Stage 1 drive
                setPlain(punchAmt, 0.0f);     // No pitch drop
                setPlain(qualityMode, 1.0f);  // 1x native rate matching Stage 1 filter phase
                // In Stage 1, Env 1 drove both amp and filter; copy Env 1 -> Env 2 for identical filter sweep.
                setPlain(env2Attack,  pEnv1Attack_->load(std::memory_order_relaxed));
                setPlain(env2Decay,   pEnv1Decay_->load(std::memory_order_relaxed));
                setPlain(env2Sustain, pEnv1Sustain_->load(std::memory_order_relaxed));
                setPlain(env2Release, pEnv1Release_->load(std::memory_order_relaxed));
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new XoxicoaSolenProcessor();
}
