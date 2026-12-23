#pragma once
#include "PluginProcessor.h"
#include "ui/SolenLookAndFeel.h"
#include "ui/WaveEditorComponent.h"
#include "ui/PresetBrowserComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
#include <vector>

class XoxicoaSolenEditor : public juce::AudioProcessorEditor,
                           public juce::DragAndDropContainer,
                           private juce::Timer {
public:
    explicit XoxicoaSolenEditor(XoxicoaSolenProcessor&);
    ~XoxicoaSolenEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void setActiveTab(int tabIdx);
    int getActiveTab() const noexcept { return activeTab_; }
    void refreshDisplays();

private:
    void timerCallback() override;

    // Rotary knob with optional DragAndDropTarget support for Modulation Matrix routing + visual mod ring
    class ModKnob : public juce::Component, public juce::DragAndDropTarget {
    public:
        ModKnob(XoxicoaSolenProcessor& proc, const juce::String& label, const char* paramId,
                solen::ModDest modDest = solen::ModDest::None);

        void setModIndicator(float totalDepth) noexcept;
        void setLabel(const juce::String& text);
        void resized() override;
        void paint(juce::Graphics& g) override;

        bool isInterestedInDragSource(const SourceDetails& details) override;
        void itemDragEnter(const SourceDetails&) override { dragHover_ = true; repaint(); }
        void itemDragExit(const SourceDetails&) override { dragHover_ = false; repaint(); }
        void itemDropped(const SourceDetails& details) override;

        juce::Slider slider;

    private:
        XoxicoaSolenProcessor& proc_;
        juce::Label label_;
        solen::ModDest modDest_ = solen::ModDest::None;
        float modDepth_ = 0.0f;
        bool dragHover_ = false;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach_;
    };

    // Draggable modulation source chip
    class ModSourceChip : public juce::Component {
    public:
        ModSourceChip(solen::ModSource src, const juce::String& label);
        void paint(juce::Graphics& g) override;
        void mouseDrag(const juce::MouseEvent& e) override;

    private:
        solen::ModSource src_;
        juce::String label_;
    };

    // Live oscilloscope in top bar
    class LiveScope : public juce::Component {
    public:
        explicit LiveScope(const solen::ScopeBuffer& buf) : scope_(buf) {}
        void paint(juce::Graphics& g) override;
    private:
        const solen::ScopeBuffer& scope_;
    };

    // Drag-out WAV pill

    class FilterDisplay : public juce::Component {
    public:
        explicit FilterDisplay(XoxicoaSolenProcessor& p) : proc_(p) {}
        void paint(juce::Graphics& g) override;
    private:
        XoxicoaSolenProcessor& proc_;
    };

    class DragWavButton : public juce::Component {
    public:
        explicit DragWavButton(XoxicoaSolenProcessor& proc) : proc_(proc) {}
        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
    private:
        XoxicoaSolenProcessor& proc_;
        bool dragging_ = false;
    };

    // Scrollable editable Modulation Matrix list
    class ModMatrixPanel : public juce::Component {
    public:
        explicit ModMatrixPanel(XoxicoaSolenProcessor& proc);
        void rebuildRows();
        void resized() override;
        void paint(juce::Graphics& g) override;

    private:
        struct RowComp : public juce::Component {
            RowComp(XoxicoaSolenProcessor& proc, int idx, const solen::ModRoute& rt, std::function<void()> onChange);
            void resized() override;
            void paint(juce::Graphics& g) override;
            juce::ToggleButton enBtn;
            juce::Label routeLbl;
            juce::Slider depthSlider;
            juce::TextButton delBtn{ "X" };
        };

        XoxicoaSolenProcessor& proc_;
        juce::ComboBox addSrcBox_, addDstBox_;
        juce::TextButton addBtn_{ "+ Add Route" };
        juce::TextButton clearBtn_{ "Clear All" };
        juce::Viewport viewport_;
        juce::Component listContainer_;
        std::vector<std::unique_ptr<RowComp>> rows_;
    };

    void updateTabVisibility();
    void syncFromProcessor();
    void updateModIndicators();
    void rebuildFxOrderBar();

    XoxicoaSolenProcessor& processor_;
    solen::SolenLookAndFeel lnf_;
    int activeTab_ = 0; // 0=SYNTH, 1=WAVE EDIT, 2=MOD, 3=FX
    int activeEnvTab_ = 0; // 0=ENV1, 1=ENV2, 2=ENV3
    uint64_t lastRevision_ = 0;

    // --- Persistent Top Bar ---
    std::array<juce::TextButton, 5> tabBtns_;
    juce::TextButton prevPresetBtn_{ "<" };
    juce::TextButton presetNameBtn_{ "Init Solen" };
    juce::TextButton nextPresetBtn_{ ">" };
    juce::ComboBox qualityBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> qualityAttach_;
    juce::ComboBox tuningBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuningAttach_;
    juce::TextButton loadSclBtn_{ ".scl" };
    std::unique_ptr<ModKnob> masterKnob_;
    LiveScope scope_;

    // --- Persistent Generate & Macro Strip ---
    juce::TextButton genBtn_{ "GENERATE" };
    juce::ComboBox typeBox_, moodBox_;
    juce::TextButton mutateBtn_{ "Mutate" }, breedBtn_{ "Breed" }, setBBtn_{ "Set B" }, moreBtn_{ "More" };
    juce::TextButton undoBtn_{ "Undo" }, redoBtn_{ "Redo" }, favBtn_{ "Fav" };
    DragWavButton dragWavBtn_;
    juce::Slider brightSlider_, moveSlider_, compSlider_, weirdSlider_;
    juce::Label brightLbl_, moveLbl_, compLbl_, weirdLbl_;
    std::array<std::unique_ptr<ModKnob>, 4> macroKnobs_;
    juce::Label statusLbl_;

    // --- Tab 0: SYNTH Page ---
    juce::Component synthPage_;
    // Osc 1
    juce::ComboBox osc1ModeBox_, osc1TableBox_, osc1SrcBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osc1ModeAtt_, osc1TableAtt_, osc1SrcAtt_;
    std::unique_ptr<ModKnob> osc1LevelK_, osc1SemiK_, osc1PosK_, osc1DetK_, osc1UniK_, osc1WidthK_;
    // Osc 2
    juce::ComboBox osc2ModeBox_, osc2TableBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osc2ModeAtt_, osc2TableAtt_;
    juce::TextButton loadWavBtn_{ "Load WAV" };
    std::unique_ptr<ModKnob> osc2LevelK_, osc2SemiK_, osc2PosK_, osc2DetK_, osc2UniK_, osc2WidthK_;
    // Osc 3
    juce::ComboBox osc3ModeBox_, osc3TableBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osc3ModeAtt_, osc3TableAtt_;
    std::unique_ptr<ModKnob> osc3LevelK_, osc3SemiK_, osc3PosK_, osc3DetK_, osc3UniK_, osc3WidthK_;
    // Sub & Noise
    juce::ComboBox noiseTypeBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> noiseTypeAtt_;
    std::unique_ptr<ModKnob> subLevelK_, punchAmtK_, punchDecK_, noiseLevelK_, noiseToneK_;
    // Filter
    juce::ComboBox fltTypeBox_, fltSplitBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fltTypeAtt_, fltSplitAtt_;
    FilterDisplay filterDisplay_;
    std::unique_ptr<ModKnob> fltCutK_, fltResoK_, fltEnvK_, fltDriveK_;
    // Envelopes (ENV1 / ENV2 / ENV3 selector)
    std::array<juce::TextButton, 3> envTabBtns_;
    std::array<std::unique_ptr<ModKnob>, 4> env1Knobs_, env2Knobs_, env3Knobs_;
    // Voice
    juce::ComboBox voiceModeBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> voiceModeAtt_;
    std::unique_ptr<ModKnob> glideK_, bendK_, velSensK_;

    // --- Tab 1: WAVE EDIT Page ---
    solen::WaveEditorComponent waveEditor_;

    // --- Tab 2: MOD Page ---
    juce::Component modPage_;
    std::array<std::unique_ptr<ModSourceChip>, solen::kNumModSources> modChips_;
    juce::ComboBox lfo1ShapeBox_, lfo1SyncBox_, lfo2ShapeBox_, lfo2SyncBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfo1ShapeAtt_, lfo1SyncAtt_, lfo2ShapeAtt_, lfo2SyncAtt_;
    std::unique_ptr<ModKnob> lfo1RateK_, lfo1ToWtK_, lfo1ToCutK_, env2ToWtK_, lfo2RateK_;
    juce::ToggleButton randLockBtn_{ "Random Lock (Deterministic Export)" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> randLockAtt_;
    juce::TextButton rerollSeedBtn_{ "New Seed" };
    std::unique_ptr<ModMatrixPanel> modMatrixPanel_;

    // --- Tab 3: FX Page ---
    juce::Component fxPage_;
    solen::PresetBrowserComponent presetBrowser_;
    std::array<juce::Label, solen::kNumEffects> fxOrderLabels_;
    std::array<juce::TextButton, solen::kNumEffects> fxMoveLeftBtns_, fxMoveRightBtns_;

    juce::ToggleButton fxDistOnBtn_{ "DISTORTION" }, fxChorusOnBtn_{ "CHORUS" }, fxPhaserOnBtn_{ "PHASER" };
    juce::ToggleButton fxDelayOnBtn_{ "DELAY" }, fxReverbOnBtn_{ "REVERB" }, fxEqOnBtn_{ "3-BAND EQ" }, fxCompOnBtn_{ "COMPRESSOR" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fxDistOnAtt_, fxChorusOnAtt_, fxPhaserOnAtt_,
        fxDelayOnAtt_, fxReverbOnAtt_, fxEqOnAtt_, fxCompOnAtt_;

    juce::ComboBox fxDistTypeBox_, fxDelaySyncBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fxDistTypeAtt_, fxDelaySyncAtt_;

    std::unique_ptr<ModKnob> fxDistDriveK_, fxDistToneK_, fxDistMixK_;
    std::unique_ptr<ModKnob> fxChorusRateK_, fxChorusDepthK_, fxChorusMixK_;
    std::unique_ptr<ModKnob> fxPhaserRateK_, fxPhaserDepthK_, fxPhaserFbK_, fxPhaserMixK_;
    std::unique_ptr<ModKnob> fxDelayTimeK_, fxDelayFbK_, fxDelayToneK_, fxDelayMixK_;
    std::unique_ptr<ModKnob> fxReverbSizeK_, fxReverbDampK_, fxReverbMixK_;
    std::unique_ptr<ModKnob> fxEqLowK_, fxEqMidK_, fxEqHighK_;
    std::unique_ptr<ModKnob> fxCompThreshK_, fxCompRatioK_, fxCompMakeupK_, fxCompMixK_;

    std::vector<ModKnob*> allModKnobs_;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoxicoaSolenEditor)
};
