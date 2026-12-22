#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "ui/SolenLookAndFeel.h"
#include <array>
#include <memory>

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
    explicit WavetableDisplayComponent(XoxicoaSolenProcessor& proc);
    void paint(juce::Graphics& g) override;
    void refreshNow();

private:
    void timerCallback() override;
    XoxicoaSolenProcessor& processor_;
    std::array<float, 256> wave_{};
    int lastTable_ = -1;
    int lastWave_ = -1;
    int lastSrc_ = -1;
    float lastPos_ = -1.0f;
    uint64_t lastRev_ = 0;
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
    void setTitle(const juce::String& newTitle);
    void resized() override;

private:
    juce::Label title_;
    juce::Slider slider_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment_;
};

class LocalKnobCell : public juce::Component {
public:
    LocalKnobCell(const juce::String& title, float initialVal, std::function<void(float)> onChange);
    void setValue(float v, juce::NotificationType n = juce::dontSendNotification);
    float getValue() const noexcept { return static_cast<float>(slider_.getValue()); }
    void resized() override;

private:
    juce::Label title_;
    juce::Slider slider_;
    std::function<void(float)> onChange_;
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

class DragWavPill : public juce::Component {
public:
    explicit DragWavPill(XoxicoaSolenProcessor& proc);
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    XoxicoaSolenProcessor& processor_;
    bool dragging_ = false;
    bool hovered_ = false;
    void mouseEnter(const juce::MouseEvent&) override { hovered_ = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { hovered_ = false; repaint(); }
};

class XoxicoaSolenEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit XoxicoaSolenEditor(XoxicoaSolenProcessor&);
    ~XoxicoaSolenEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void refreshDisplays();

private:
    void timerCallback() override;
    void syncFromProcessorState();
    void pushGenControlsToProcessor();
    void pushLocksToProcessor();
    void rebuildHistoryBox();
    void drawModuleCard(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& heading,
                        const juce::String& badge = {}) const;

    XoxicoaSolenProcessor& processor_;
    solen::SolenLookAndFeel lnf_;
    uint64_t seenRevision_ = 0;
    bool seenGenerating_ = false;
    std::unique_ptr<juce::FileChooser> saveChooser_;

    // Header actions
    juce::TextButton undoBtn_{ "UNDO" };
    juce::TextButton redoBtn_{ "REDO" };
    juce::TextButton favBtn_{ "FAV" };
    DragWavPill dragWavPill_;
    juce::TextButton saveWavBtn_{ "SAVE WAV" };
    ChoiceCell qualityMode_;

    // Generate Hero controls
    juce::TextButton generateBtn_{ "GENERATE" };
    juce::TextButton mutateBtn_{ "MUTATE" };
    juce::TextButton breedBtn_{ "BREED" };
    juce::TextButton setBBtn_{ "SET B" };
    juce::TextButton moreLikeBtn_{ "MORE LIKE THIS" };

    juce::Label typeLabel_;
    juce::ComboBox typeBox_;
    juce::Label moodLabel_;
    juce::ComboBox moodBox_;
    LocalKnobCell genBright_;
    LocalKnobCell genMove_;
    LocalKnobCell genComplex_;
    LocalKnobCell genWeird_;

    juce::Label historyLabel_;
    juce::ComboBox historyBox_;
    std::vector<XoxicoaSolenProcessor::LibraryEntry> historyEntries_;

    juce::TextButton lockOscBtn_{ "OSC" };
    juce::TextButton lockFltBtn_{ "FLT" };
    juce::TextButton lockEnvBtn_{ "ENV" };
    juce::TextButton lockModBtn_{ "MOD" };
    juce::TextButton lockPlayBtn_{ "PLAY" };

    // 4 Named Macros
    KnobCell macro1_;
    KnobCell macro2_;
    KnobCell macro3_;
    KnobCell macro4_;

    // Live displays
    WavetableDisplayComponent wtDisplay_;
    FilterDisplayComponent fltDisplay_;
    LiveScopeComponent scope_;

    // OSC 1 + SUB
    ChoiceCell oscWtSource_;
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

    // AMP ENV
    KnobCell env1Attack_;
    KnobCell env1Decay_;
    KnobCell env1Sustain_;
    KnobCell env1Release_;

    // FILTER ENV
    KnobCell env2Attack_;
    KnobCell env2Decay_;
    KnobCell env2Sustain_;
    KnobCell env2Release_;

    // MOD (LFO & WT)
    ChoiceCell lfoShape_;
    KnobCell lfoRate_;
    KnobCell lfoToWt_;
    KnobCell lfoToCut_;
    KnobCell env2ToWt_;

    // 808 PUNCH
    KnobCell punchAmt_;
    KnobCell punchDecay_;

    // PLAY & OUT
    ChoiceCell voiceMode_;
    KnobCell glideMs_;
    KnobCell bendRange_;
    KnobCell velSens_;
    KnobCell masterGain_;

    juce::Rectangle<int> genCard_, macroCard_, oscCard_, fltCard_, env1Card_, env2Card_, modCard_, punchCard_, playCard_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenEditor)
};
