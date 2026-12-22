#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "ui/SolenLookAndFeel.h"
#include <array>

class LiveScopeComponent : public juce::Component, private juce::Timer {
public:
    explicit LiveScopeComponent(const solen::ScopeBuffer& buf);
    void paint(juce::Graphics& g) override;
    void refreshFromScope();

private:
    void timerCallback() override;

    const solen::ScopeBuffer& scope_;
    std::array<float, 512> samples_{};
};

class WavetableDisplayComponent : public juce::Component, private juce::Timer {
public:
    explicit WavetableDisplayComponent(juce::AudioProcessorValueTreeState& apvts);
    void paint(juce::Graphics& g) override;
    void refreshNow();

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& apvts_;
    std::atomic<float>* pTable_ = nullptr;
    std::atomic<float>* pWave_  = nullptr;
    std::atomic<float>* pWtPos_ = nullptr;
    std::array<float, 256> wave_{};
    int lastTable_ = -1;
    int lastWave_ = -1;
    float lastPos_ = -1.0f;
};

class FilterDisplayComponent : public juce::Component, private juce::Timer {
public:
    explicit FilterDisplayComponent(juce::AudioProcessorValueTreeState& apvts);
    void paint(juce::Graphics& g) override;
    void refreshNow();

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& apvts_;
    std::atomic<float>* pType_  = nullptr;
    std::atomic<float>* pSplit_ = nullptr;
    std::atomic<float>* pCut_   = nullptr;
    std::atomic<float>* pReso_  = nullptr;
    std::atomic<float>* pDrive_ = nullptr;
    int type_ = 4;
    int split_ = 0;
    float cutoff_ = 4200.0f;
    float reso_ = 0.15f;
    float drive_ = 0.25f;
};

class KnobCell : public juce::Component {
public:
    KnobCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title);
    void resized() override;

private:
    juce::Label title_;
    juce::Slider slider_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment_;
};

class ChoiceCell : public juce::Component {
public:
    ChoiceCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title);
    void resized() override;

private:
    juce::Label title_;
    juce::ComboBox box_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment_;
};

class XoxicoaSolenEditor : public juce::AudioProcessorEditor {
public:
    explicit XoxicoaSolenEditor(XoxicoaSolenProcessor&);
    ~XoxicoaSolenEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void refreshDisplays();

private:
    void drawModuleCard(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& heading,
                        const juce::String& badge = {}) const;

    XoxicoaSolenProcessor& processor_;
    solen::SolenLookAndFeel lnf_;

    // Live displays
    LiveScopeComponent scope_;
    WavetableDisplayComponent wtDisplay_;
    FilterDisplayComponent fltDisplay_;

    // Header quality selector
    ChoiceCell qualityMode_;

    // OSC 1 + SUB
    ChoiceCell oscTable_;
    ChoiceCell oscWave_;
    KnobCell oscWtPos_;
    KnobCell oscUnison_;
    KnobCell oscDetune_;
    KnobCell oscWidth_;
    KnobCell oscLevel_;
    KnobCell subLevel_;

    // FILTER
    ChoiceCell fltType_;
    ChoiceCell fltSplitMode_;
    KnobCell fltCutoff_;
    KnobCell fltReso_;
    KnobCell fltDrive_;
    KnobCell fltEnvAmt_;

    // AMP ENV (Env 1)
    KnobCell env1Attack_;
    KnobCell env1Decay_;
    KnobCell env1Sustain_;
    KnobCell env1Release_;

    // FILTER ENV (Env 2)
    KnobCell env2Attack_;
    KnobCell env2Decay_;
    KnobCell env2Sustain_;
    KnobCell env2Release_;

    // 808 PUNCH
    KnobCell punchAmt_;
    KnobCell punchDecay_;

    // PLAY & OUTPUT
    ChoiceCell voiceMode_;
    KnobCell glideMs_;
    KnobCell bendRange_;
    KnobCell velSens_;
    KnobCell masterGain_;

    juce::Rectangle<int> oscCard_, fltCard_, env1Card_, env2Card_, punchCard_, playCard_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenEditor)
};
