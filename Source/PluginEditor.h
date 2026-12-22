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

private:
    void drawModuleCard(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& heading) const;

    XoxicoaSolenProcessor& processor_;
    solen::SolenLookAndFeel lnf_;
    LiveScopeComponent scope_;

    // OSC 1
    ChoiceCell oscWave_;
    KnobCell oscDetune_;
    KnobCell oscLevel_;
    KnobCell subLevel_;

    // FILTER
    KnobCell fltCutoff_;
    KnobCell fltReso_;
    KnobCell fltEnvAmt_;

    // AMP ENV
    KnobCell envAttack_;
    KnobCell envDecay_;
    KnobCell envSustain_;
    KnobCell envRelease_;

    // PLAY & OUT
    ChoiceCell voiceMode_;
    KnobCell glideMs_;
    KnobCell bendRange_;
    KnobCell velSens_;
    KnobCell masterGain_;

    juce::Rectangle<int> oscCard_, fltCard_, envCard_, playCard_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenEditor)
};
