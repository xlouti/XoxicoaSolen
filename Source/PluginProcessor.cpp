#include "PluginProcessor.h"
#include "PluginEditor.h"

XoxicoaSolenProcessor::XoxicoaSolenProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "SolenState", solen::createParameterLayout())
{
    pOsc1Wave_    = apvts_.getRawParameterValue(solen::ParamID::osc1Wave);
    pOsc1Detune_  = apvts_.getRawParameterValue(solen::ParamID::osc1Detune);
    pOsc1Level_   = apvts_.getRawParameterValue(solen::ParamID::osc1Level);
    pSubLevel_    = apvts_.getRawParameterValue(solen::ParamID::subLevel);
    pFltCutoff_   = apvts_.getRawParameterValue(solen::ParamID::fltCutoff);
    pFltReso_     = apvts_.getRawParameterValue(solen::ParamID::fltReso);
    pFltEnvAmt_   = apvts_.getRawParameterValue(solen::ParamID::fltEnvAmt);
    pEnv1Attack_  = apvts_.getRawParameterValue(solen::ParamID::env1Attack);
    pEnv1Decay_   = apvts_.getRawParameterValue(solen::ParamID::env1Decay);
    pEnv1Sustain_ = apvts_.getRawParameterValue(solen::ParamID::env1Sustain);
    pEnv1Release_ = apvts_.getRawParameterValue(solen::ParamID::env1Release);
    pVoiceMode_   = apvts_.getRawParameterValue(solen::ParamID::voiceMode);
    pGlideMs_     = apvts_.getRawParameterValue(solen::ParamID::glideMs);
    pBendRange_   = apvts_.getRawParameterValue(solen::ParamID::pitchBendRange);
    pVelSens_     = apvts_.getRawParameterValue(solen::ParamID::velSens);
    pMasterGain_  = apvts_.getRawParameterValue(solen::ParamID::masterGain);
}

void XoxicoaSolenProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    engine_.prepare(sampleRate);
    juce::SpinLock::ScopedLockType sl(extraStateLock_);
    engine_.setRandomSeed(extraState_.randomSeed);
}

void XoxicoaSolenProcessor::releaseResources()
{
    engine_.reset();
}

bool XoxicoaSolenProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

solen::EngineParams XoxicoaSolenProcessor::readParams() const noexcept
{
    solen::EngineParams p;
    p.osc1Wave       = static_cast<solen::WaveShape>(juce::jlimit(0, 3, static_cast<int>(std::lround(pOsc1Wave_->load(std::memory_order_relaxed)))));
    p.osc1DetuneCents= pOsc1Detune_->load(std::memory_order_relaxed);
    p.osc1Level      = pOsc1Level_->load(std::memory_order_relaxed);
    p.subLevel       = pSubLevel_->load(std::memory_order_relaxed);
    p.fltCutoffHz    = pFltCutoff_->load(std::memory_order_relaxed);
    p.fltReso        = pFltReso_->load(std::memory_order_relaxed);
    p.fltEnvAmt      = pFltEnvAmt_->load(std::memory_order_relaxed);
    p.env1AttackMs   = pEnv1Attack_->load(std::memory_order_relaxed);
    p.env1DecayMs    = pEnv1Decay_->load(std::memory_order_relaxed);
    p.env1Sustain    = pEnv1Sustain_->load(std::memory_order_relaxed);
    p.env1ReleaseMs  = pEnv1Release_->load(std::memory_order_relaxed);
    p.voiceMode      = static_cast<solen::VoiceMode>(juce::jlimit(0, 2, static_cast<int>(std::lround(pVoiceMode_->load(std::memory_order_relaxed)))));
    p.glideMs        = pGlideMs_->load(std::memory_order_relaxed);
    p.pitchBendRange = juce::jlimit(1, 24, static_cast<int>(std::lround(pBendRange_->load(std::memory_order_relaxed))));
    p.velSens        = pVelSens_->load(std::memory_order_relaxed);
    p.masterGainDb   = pMasterGain_->load(std::memory_order_relaxed);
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
    // Remove any stale meta node before adding fresh one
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
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new XoxicoaSolenProcessor();
}
