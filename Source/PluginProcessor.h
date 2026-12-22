#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "State.h"
#include "dsp/SolenEngine.h"

class XoxicoaSolenProcessor : public juce::AudioProcessor {
public:
    XoxicoaSolenProcessor();
    ~XoxicoaSolenProcessor() override = default;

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

private:
    solen::EngineParams readParams() const noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    solen::SolenEngine engine_;

    mutable juce::SpinLock extraStateLock_;
    solen::ExtraPluginState extraState_;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenProcessor)
};
