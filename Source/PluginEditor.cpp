#include "PluginEditor.h"
#include <cmath>

using namespace solen;

namespace {
void fillComboFromParam(juce::AudioProcessorValueTreeState& apvts, const char* id, juce::ComboBox& box)
{
    box.clear(juce::dontSendNotification);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(id))) {
        for (int i = 0; i < p->choices.size(); ++i)
            box.addItem(p->choices[i], i + 1);
    }
}

void drawCard(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {})
{
    g.setColour(Palette::panelBg);
    g.fillRoundedRectangle(r.toFloat(), 8.0f);
    g.setColour(Palette::panelBorder);
    g.drawRoundedRectangle(r.toFloat(), 8.0f, 1.0f);
    if (title.isNotEmpty()) {
        g.setColour(Palette::inkDark);
        g.setFont(juce::FontOptions(11.5f).withStyle("Bold"));
        g.drawText(title, r.getX() + 10, r.getY() + 6, r.getWidth() - 20, 16, juce::Justification::centredLeft);
    }
}
} // namespace

// ============================================================================
// ModKnob
// ============================================================================
XoxicoaSolenEditor::ModKnob::ModKnob(XoxicoaSolenProcessor& proc, const juce::String& label,
                                     const char* paramId, ModDest modDest)
    : proc_(proc), modDest_(modDest)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 15);
    slider.setDoubleClickReturnValue(true, 0.0);
    slider.setColour(juce::Slider::textBoxTextColourId, Palette::inkDark);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, Palette::bgCream);
    addAndMakeVisible(slider);

    label_.setText(label, juce::dontSendNotification);
    label_.setJustificationType(juce::Justification::centred);
    label_.setFont(juce::FontOptions(10.5f).withStyle("Bold"));
    label_.setColour(juce::Label::textColourId, Palette::inkMuted);
    addAndMakeVisible(label_);

    attach_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), paramId, slider);
}

void XoxicoaSolenEditor::ModKnob::setModIndicator(float totalDepth) noexcept
{
    if (std::abs(modDepth_ - totalDepth) > 0.001f) {
        modDepth_ = totalDepth;
        repaint();
    }
}

void XoxicoaSolenEditor::ModKnob::setLabel(const juce::String& text)
{
    label_.setText(text, juce::dontSendNotification);
}

void XoxicoaSolenEditor::ModKnob::resized()
{
    auto r = getLocalBounds();
    label_.setBounds(r.removeFromTop(14));
    slider.setBounds(r);
}

void XoxicoaSolenEditor::ModKnob::paint(juce::Graphics& g)
{
    if (dragHover_) {
        g.setColour(Palette::terracotta.withAlpha(0.22f));
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 6.0f);
        g.setColour(Palette::terracotta);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 6.0f, 1.5f);
    }
    if (std::abs(modDepth_) > 0.005f) {
        // Visual modulation ring arc from current knob angle + indicator dot
        const auto sBounds = slider.getBounds().toFloat();
        const float knobH = std::max(16.0f, sBounds.getHeight() - 15.0f);
        const float r = std::min(sBounds.getWidth(), knobH) * 0.5f - 2.0f;
        const auto c = juce::Point<float>(sBounds.getCentreX(), sBounds.getY() + knobH * 0.5f);
        const auto rp = slider.getRotaryParameters();
        const double norm = slider.valueToProportionOfLength(slider.getValue());
        const float curAngle = rp.startAngleRadians + static_cast<float>(norm) * (rp.endAngleRadians - rp.startAngleRadians);
        const float targetAngle = std::clamp(curAngle + std::clamp(modDepth_, -1.0f, 1.0f) * (rp.endAngleRadians - rp.startAngleRadians) * 0.65f,
                                             rp.startAngleRadians, rp.endAngleRadians);
        g.setColour(Palette::sageActive.withAlpha(0.92f));
        juce::Path p;
        p.addCentredArc(c.x, c.y, r + 1.5f, r + 1.5f, 0.0f, std::min(curAngle, targetAngle), std::max(curAngle, targetAngle), true);
        g.strokePath(p, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse(static_cast<float>(getWidth() - 9), 3.0f, 6.0f, 6.0f);
    }
}

bool XoxicoaSolenEditor::ModKnob::isInterestedInDragSource(const SourceDetails& details)
{
    return modDest_ != ModDest::None && details.description.toString().startsWith("MODSRC:");
}

void XoxicoaSolenEditor::ModKnob::itemDropped(const SourceDetails& details)
{
    dragHover_ = false;
    const auto str = details.description.toString();
    if (modDest_ != ModDest::None && str.startsWith("MODSRC:")) {
        const int srcIdx = str.fromFirstOccurrenceOf(":", false, false).getIntValue();
        if (srcIdx >= 0 && srcIdx < kNumModSources) {
            proc_.addOrUpdateModRoute(static_cast<ModSource>(srcIdx), modDest_, 0.35f);
        }
    }
    repaint();
}

// ============================================================================
// ModSourceChip
// ============================================================================
XoxicoaSolenEditor::ModSourceChip::ModSourceChip(ModSource src, const juce::String& label)
    : src_(src), label_(label)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void XoxicoaSolenEditor::ModSourceChip::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(Palette::inkDark);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(Palette::terracotta);
    g.drawRoundedRectangle(r, 5.0f, 1.2f);
    g.setColour(Palette::bgCream);
    g.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
    g.drawText(label_, getLocalBounds(), juce::Justification::centred);
}

void XoxicoaSolenEditor::ModSourceChip::mouseDrag(const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 4) {
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this)) {
            container->startDragging("MODSRC:" + juce::String(static_cast<int>(src_)), this);
        }
    }
}

// ============================================================================
// LiveScope
// ============================================================================
void XoxicoaSolenEditor::LiveScope::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(Palette::scopeBg);
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(Palette::panelBorder);
    g.drawRoundedRectangle(r, 6.0f, 1.0f);

    float samples[128]{};
    scope_.copyLatest(samples, 128);
    const auto inner = r.reduced(4.0f);
    const float midY = inner.getCentreY();
    g.setColour(Palette::scopeGrid);
    g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

    juce::Path path;
    for (int i = 0; i < 128; ++i) {
        const float x = inner.getX() + (static_cast<float>(i) / 127.0f) * inner.getWidth();
        const float y = midY - std::clamp(samples[i], -1.0f, 1.0f) * (inner.getHeight() * 0.45f);
        if (i == 0) path.startNewSubPath(x, y);
        else path.lineTo(x, y);
    }
    g.setColour(Palette::terracotta);
    g.strokePath(path, juce::PathStrokeType(1.6f));
}


// ============================================================================
// FilterDisplay (live Filter & Split-Fold frequency response curve)
// ============================================================================
void XoxicoaSolenEditor::FilterDisplay::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(Palette::scopeBg);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(Palette::scopeGrid);
    g.drawHorizontalLine(static_cast<int>(r.getCentreY()), r.getX() + 2.0f, r.getRight() - 2.0f);

    const auto p = proc_.readParams();
    const float minLog = std::log10(30.0f);
    const float maxLog = std::log10(18000.0f);
    const float cutLog = std::log10(std::clamp(p.fltCutoffHz, 30.0f, 18000.0f));
    const float cutNorm = std::clamp((cutLog - minLog) / (maxLog - minLog), 0.02f, 0.98f);
    const float cutX = r.getX() + cutNorm * r.getWidth();

    // If Split-Fold, shade the upper band above cutoff to visualize Wavefold / Tube / Air Smear
    if (p.fltType == 4) {
        const float driveAlpha = 0.10f + 0.24f * std::clamp(p.fltDrive, 0.0f, 1.0f);
        g.setColour(Palette::terracotta.withAlpha(driveAlpha));
        g.fillRoundedRectangle(juce::Rectangle<float>(cutX, r.getY() + 1.0f, r.getRight() - cutX - 1.0f, r.getHeight() - 2.0f), 3.0f);
    }

    // Frequency response curve
    juce::Path curve;
    const int steps = 48;
    for (int i = 0; i <= steps; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(steps);
        const float x = r.getX() + 2.0f + u * (r.getWidth() - 4.0f);
        const float f = std::pow(10.0f, minLog + u * (maxLog - minLog));
        const float ratio = f / std::max(25.0f, p.fltCutoffHz);
        float mag = 1.0f;

        if (p.fltType == 0) { // Ladder 24dB
            const float r2 = ratio * ratio;
            const float q = 1.0f / std::max(0.18f, 1.0f - p.fltReso * 0.85f);
            const float denom = std::sqrt((1.0f - r2) * (1.0f - r2) + (ratio / q) * (ratio / q));
            mag = 1.0f / std::max(0.12f, denom * std::sqrt(1.0f + r2));
        } else if (p.fltType == 1) { // SVF LP 12dB
            const float r2 = ratio * ratio;
            const float q = 0.707f + p.fltReso * 3.5f;
            mag = 1.0f / std::max(0.15f, std::sqrt((1.0f - r2) * (1.0f - r2) + (ratio / q) * (ratio / q)));
        } else if (p.fltType == 2) { // SVF BP
            const float r2 = ratio * ratio;
            const float q = 0.8f + p.fltReso * 4.0f;
            mag = (ratio / q) / std::max(0.15f, std::sqrt((1.0f - r2) * (1.0f - r2) + (ratio / q) * (ratio / q)));
        } else if (p.fltType == 3) { // SVF HP
            const float r2 = ratio * ratio;
            const float q = 0.707f + p.fltReso * 3.5f;
            mag = r2 / std::max(0.15f, std::sqrt((1.0f - r2) * (1.0f - r2) + (ratio / q) * (ratio / q)));
        } else { // Split-Fold: clean flat sub below cutoff + harmonic fold/tube/air shelf above cutoff
            const float trans = 1.0f / (1.0f + std::exp(-5.0f * (u - cutNorm)));
            const float upperBoost = 0.85f + 0.55f * p.fltDrive + 0.25f * p.fltReso * std::exp(-18.0f * (u - cutNorm) * (u - cutNorm));
            mag = (1.0f - trans) * 1.0f + trans * upperBoost;
        }

        const float db = std::clamp(20.0f * std::log10(std::max(0.05f, mag)), -18.0f, 9.0f);
        const float yNorm = 1.0f - (db + 18.0f) / 27.0f;
        const float y = r.getY() + 4.0f + yNorm * (r.getHeight() - 8.0f);
        if (i == 0) curve.startNewSubPath(x, y);
        else curve.lineTo(x, y);
    }

    g.setColour(Palette::terracottaHi);
    g.strokePath(curve, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Cutoff marker line
    g.setColour(Palette::bgCream.withAlpha(0.55f));
    g.drawVerticalLine(static_cast<int>(cutX), r.getY() + 2.0f, r.getBottom() - 2.0f);

    // Subtle label
    g.setColour(Palette::bgCream.withAlpha(0.75f));
    g.setFont(juce::FontOptions(9.0f).withStyle("Bold"));
    const char* modeLbl = (p.fltType == 4)
        ? (p.fltSplitMode == 0 ? "SPLIT: FOLD" : p.fltSplitMode == 1 ? "SPLIT: TUBE" : "SPLIT: AIR")
        : (p.fltType == 0 ? "LADDER 24" : p.fltType == 1 ? "SVF LP" : p.fltType == 2 ? "SVF BP" : "SVF HP");
    g.drawText(modeLbl, r.toNearestInt().reduced(5, 2), juce::Justification::topRight);
}

// ============================================================================
// DragWavButton
// ============================================================================
void XoxicoaSolenEditor::DragWavButton::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(Palette::bgCream);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(Palette::terracotta);
    g.drawRoundedRectangle(r, 5.0f, 1.2f);
    g.setColour(Palette::inkDark);
    g.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
    g.drawText("Drag WAV", getLocalBounds(), juce::Justification::centred);
}

void XoxicoaSolenEditor::DragWavButton::mouseDown(const juce::MouseEvent&) { dragging_ = false; }

void XoxicoaSolenEditor::DragWavButton::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_ && e.getDistanceFromDragStart() > 5) {
        dragging_ = true;
        auto f = proc_.exportCurrentSoundToTempWav();
        if (f.existsAsFile()) {
            juce::StringArray files;
            files.add(f.getFullPathName());
            juce::DragAndDropContainer::performExternalDragDropOfFiles(files, false, this);
        }
    }
}

// ============================================================================
// ModMatrixPanel
// ============================================================================
XoxicoaSolenEditor::ModMatrixPanel::RowComp::RowComp(XoxicoaSolenProcessor& proc, int idx,
                                                     const ModRoute& rt, std::function<void()> onChange)
{
    enBtn.setToggleState(rt.enabled, juce::dontSendNotification);
    enBtn.onClick = [&proc, idx, this, onChange]() {
        proc.setModRouteEnabled(idx, enBtn.getToggleState());
        if (onChange) onChange();
    };
    addAndMakeVisible(enBtn);

    routeLbl.setText(juce::String(modSourceName(rt.source)) + "  ->  " + modDestName(rt.dest),
                     juce::dontSendNotification);
    routeLbl.setFont(juce::FontOptions(12.0f).withStyle("Bold"));
    routeLbl.setColour(juce::Label::textColourId, Palette::inkDark);
    addAndMakeVisible(routeLbl);

    depthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    depthSlider.setRange(-1.0, 1.0, 0.01);
    depthSlider.setValue(rt.depth, juce::dontSendNotification);
    depthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
    depthSlider.setColour(juce::Slider::textBoxTextColourId, Palette::inkDark);
    depthSlider.setColour(juce::Slider::textBoxBackgroundColourId, Palette::bgCream);
    depthSlider.onValueChange = [&proc, idx, this]() {
        proc.setModRouteDepth(idx, static_cast<float>(depthSlider.getValue()));
    };
    addAndMakeVisible(depthSlider);

    delBtn.onClick = [&proc, idx, onChange]() {
        proc.removeModRoute(idx);
        if (onChange) onChange();
    };
    addAndMakeVisible(delBtn);
}

void XoxicoaSolenEditor::ModMatrixPanel::RowComp::resized()
{
    auto r = getLocalBounds().reduced(4, 2);
    enBtn.setBounds(r.removeFromLeft(28));
    delBtn.setBounds(r.removeFromRight(30));
    r.removeFromRight(6);
    routeLbl.setBounds(r.removeFromLeft(185));
    depthSlider.setBounds(r);
}

void XoxicoaSolenEditor::ModMatrixPanel::RowComp::paint(juce::Graphics& g)
{
    g.setColour(Palette::bgCream);
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 5.0f);
    g.setColour(Palette::panelBorder.withAlpha(0.7f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 5.0f, 1.0f);
}

XoxicoaSolenEditor::ModMatrixPanel::ModMatrixPanel(XoxicoaSolenProcessor& proc) : proc_(proc)
{
    for (int s = 0; s < kNumModSources; ++s)
        addSrcBox_.addItem(modSourceName(static_cast<ModSource>(s)), s + 1);
    addSrcBox_.setSelectedId(4, juce::dontSendNotification); // LFO 1
    addAndMakeVisible(addSrcBox_);

    for (int d = 1; d < kNumModDests; ++d)
        addDstBox_.addItem(modDestName(static_cast<ModDest>(d)), d);
    addDstBox_.setSelectedId(static_cast<int>(ModDest::FilterCutoff), juce::dontSendNotification);
    addAndMakeVisible(addDstBox_);

    addBtn_.onClick = [this]() {
        const auto s = static_cast<ModSource>(std::max(0, addSrcBox_.getSelectedId() - 1));
        const auto d = static_cast<ModDest>(std::max(1, addDstBox_.getSelectedId()));
        proc_.addOrUpdateModRoute(s, d, 0.35f);
        rebuildRows();
    };
    addAndMakeVisible(addBtn_);

    clearBtn_.onClick = [this]() {
        proc_.clearModRoutes();
        rebuildRows();
    };
    addAndMakeVisible(clearBtn_);

    viewport_.setViewedComponent(&listContainer_, false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);

    rebuildRows();
}

void XoxicoaSolenEditor::ModMatrixPanel::rebuildRows()
{
    rows_.clear();
    const auto routes = proc_.getModRoutes();
    const int rowH = 30;
    const int w = std::max(300, viewport_.getWidth() - 14);
    for (int i = 0; i < static_cast<int>(routes.size()); ++i) {
        auto row = std::make_unique<RowComp>(proc_, i, routes[static_cast<size_t>(i)], [this]() {
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<ModMatrixPanel>(this)]() {
                if (safe) safe->rebuildRows();
            });
        });
        row->setBounds(0, i * (rowH + 3), w, rowH);
        listContainer_.addAndMakeVisible(*row);
        rows_.push_back(std::move(row));
    }
    listContainer_.setSize(w, std::max(rowH, static_cast<int>(routes.size()) * (rowH + 3)));
    repaint();
}

void XoxicoaSolenEditor::ModMatrixPanel::resized()
{
    auto r = getLocalBounds().reduced(8);
    r.removeFromTop(20); // header
    auto bar = r.removeFromTop(26);
    addSrcBox_.setBounds(bar.removeFromLeft(110).reduced(1));
    bar.removeFromLeft(6);
    addDstBox_.setBounds(bar.removeFromLeft(155).reduced(1));
    bar.removeFromLeft(6);
    addBtn_.setBounds(bar.removeFromLeft(96).reduced(1));
    clearBtn_.setBounds(bar.removeFromRight(80).reduced(1));
    r.removeFromTop(6);
    viewport_.setBounds(r);
    rebuildRows();
}

void XoxicoaSolenEditor::ModMatrixPanel::paint(juce::Graphics& g)
{
    drawCard(g, getLocalBounds(), "MODULATION MATRIX (drag source chips onto SYNTH knobs or add routes below)");
    if (rows_.empty()) {
        g.setColour(Palette::inkMuted);
        g.setFont(juce::FontOptions(12.0f));
        g.drawText("No modulation routes yet — drag a source chip above onto a knob or click + Add Route.",
                   viewport_.getBounds(), juce::Justification::centred);
    }
}

// ============================================================================
// XoxicoaSolenEditor
// ============================================================================
XoxicoaSolenEditor::XoxicoaSolenEditor(XoxicoaSolenProcessor& p)
    : AudioProcessorEditor(&p), processor_(p), scope_(p.getScopeBuffer()),
      dragWavBtn_(p), filterDisplay_(p), waveEditor_(p)
{
    setLookAndFeel(&lnf_);
    auto& apvts = processor_.getAPVTS();

    auto makeKnob = [&](const juce::String& lbl, const char* id, ModDest md = ModDest::None) {
        auto k = std::make_unique<ModKnob>(processor_, lbl, id, md);
        allModKnobs_.push_back(k.get());
        return k;
    };

    // --- Top Bar ---
    static constexpr const char* kTabNames[5] = { "SYNTH", "WAVE", "MOD", "FX", "PRESETS" };
    for (int i = 0; i < 5; ++i) {
        tabBtns_[static_cast<size_t>(i)].setButtonText(kTabNames[i]);
        tabBtns_[static_cast<size_t>(i)].onClick = [this, i]() { setActiveTab(i); };
        addAndMakeVisible(tabBtns_[static_cast<size_t>(i)]);
    }

    prevPresetBtn_.onClick = [this]() { processor_.loadPrevFactoryPreset(); syncFromProcessor(); };
    nextPresetBtn_.onClick = [this]() { processor_.loadNextFactoryPreset(); syncFromProcessor(); };
    presetNameBtn_.onClick = [this]() { setActiveTab(activeTab_ == 4 ? 0 : 4); };
    for (auto* b : { &prevPresetBtn_, &presetNameBtn_, &nextPresetBtn_ })
        addAndMakeVisible(*b);

    fillComboFromParam(apvts, ParamID::qualityMode, qualityBox_);
    qualityAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::qualityMode, qualityBox_);
    addAndMakeVisible(qualityBox_);

    fillComboFromParam(apvts, ParamID::tuningMode, tuningBox_);
    tuningAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::tuningMode, tuningBox_);
    addAndMakeVisible(tuningBox_);

    loadSclBtn_.onClick = [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Load Scala Microtuning (.scl)", juce::File{}, "*.scl");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this](const juce::FileChooser& fc) {
                                      const auto f = fc.getResult();
                                      if (f.existsAsFile()) processor_.loadScalaFile(f);
                                  });
    };
    addAndMakeVisible(loadSclBtn_);

    masterKnob_ = makeKnob("Master", ParamID::masterGain, ModDest::MasterGain);
    addAndMakeVisible(*masterKnob_);
    addAndMakeVisible(scope_);

    // --- Persistent Generate & Macro Strip ---
    genBtn_.setColour(juce::TextButton::buttonColourId, Palette::terracotta);
    genBtn_.setColour(juce::TextButton::textColourOffId, Palette::bgCream);
    genBtn_.onClick = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Generate); };
    addAndMakeVisible(genBtn_);

    for (int i = 0; i < kNumSoundTypes; ++i) typeBox_.addItem(soundTypeName(static_cast<SoundType>(i)), i + 1);
    for (int i = 0; i < kNumSoundMoods; ++i) moodBox_.addItem(soundMoodName(static_cast<SoundMood>(i)), i + 1);
    auto pushGenCtrl = [this]() {
        GeneratorControls c;
        c.type = std::max(0, typeBox_.getSelectedId() - 1);
        c.mood = std::max(0, moodBox_.getSelectedId() - 1);
        c.brightness = static_cast<float>(brightSlider_.getValue());
        c.movement   = static_cast<float>(moveSlider_.getValue());
        c.complexity = static_cast<float>(compSlider_.getValue());
        c.weirdness  = static_cast<float>(weirdSlider_.getValue());
        processor_.setGeneratorControls(c);
    };
    typeBox_.onChange = pushGenCtrl;
    moodBox_.onChange = pushGenCtrl;
    addAndMakeVisible(typeBox_);
    addAndMakeVisible(moodBox_);

    mutateBtn_.onClick = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Mutate); };
    breedBtn_.onClick  = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Breed); };
    setBBtn_.onClick   = [this]() { processor_.setBreedSlotBFromCurrent(); };
    moreBtn_.onClick   = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::MoreLikeThis); };
    undoBtn_.onClick   = [this]() { processor_.undo(); };
    redoBtn_.onClick   = [this]() { processor_.redo(); };
    favBtn_.onClick    = [this]() { processor_.toggleFavoriteCurrent(); syncFromProcessor(); };
    for (auto* b : { &mutateBtn_, &breedBtn_, &setBBtn_, &moreBtn_, &undoBtn_, &redoBtn_, &favBtn_ })
        addAndMakeVisible(*b);
    addAndMakeVisible(dragWavBtn_);

    auto setupGenSlider = [&](juce::Slider& s, juce::Label& l, const char* name) {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setRange(0.0, 1.0, 0.01);
        s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        s.onValueChange = pushGenCtrl;
        addAndMakeVisible(s);
        l.setText(name, juce::dontSendNotification);
        l.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
        l.setColour(juce::Label::textColourId, Palette::inkMuted);
        addAndMakeVisible(l);
    };
    setupGenSlider(brightSlider_, brightLbl_, "Bright");
    setupGenSlider(moveSlider_,   moveLbl_,   "Move");
    setupGenSlider(compSlider_,   compLbl_,   "Cmplx");
    setupGenSlider(weirdSlider_,  weirdLbl_,  "Weird");

    static constexpr const char* kMacroIds[4] = { ParamID::macro1, ParamID::macro2, ParamID::macro3, ParamID::macro4 };
    for (int m = 0; m < 4; ++m) {
        macroKnobs_[static_cast<size_t>(m)] = makeKnob("M" + juce::String(m + 1), kMacroIds[m]);
        addAndMakeVisible(*macroKnobs_[static_cast<size_t>(m)]);
    }

    statusLbl_.setFont(juce::FontOptions(11.0f));
    statusLbl_.setColour(juce::Label::textColourId, Palette::inkMuted);
    statusLbl_.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(statusLbl_);

    // --- Tab 0: SYNTH Page ---
    addAndMakeVisible(synthPage_);

    fillComboFromParam(apvts, ParamID::osc1Mode, osc1ModeBox_);
    osc1ModeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc1Mode, osc1ModeBox_);
    fillComboFromParam(apvts, ParamID::osc1Table, osc1TableBox_);
    osc1TableAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc1Table, osc1TableBox_);
    fillComboFromParam(apvts, ParamID::osc1WtSource, osc1SrcBox_);
    osc1SrcAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc1WtSource, osc1SrcBox_);
    for (auto* c : { &osc1ModeBox_, &osc1TableBox_, &osc1SrcBox_ }) synthPage_.addAndMakeVisible(*c);

    osc1LevelK_ = makeKnob("Level",  ParamID::osc1Level,  ModDest::Osc1Level);
    osc1SemiK_  = makeKnob("Semi",   ParamID::osc1Semi,   ModDest::Osc1Pitch);
    osc1PosK_   = makeKnob("Pos/FM", ParamID::osc1WtPos,  ModDest::Osc1WtPos);
    osc1DetK_   = makeKnob("Detune", ParamID::osc1Detune, ModDest::Osc1Detune);
    osc1UniK_   = makeKnob("Unison", ParamID::osc1Unison);
    osc1WidthK_ = makeKnob("Width",  ParamID::osc1Width);
    for (auto* k : { osc1LevelK_.get(), osc1SemiK_.get(), osc1PosK_.get(), osc1DetK_.get(), osc1UniK_.get(), osc1WidthK_.get() })
        synthPage_.addAndMakeVisible(*k);

    fillComboFromParam(apvts, ParamID::osc2Mode, osc2ModeBox_);
    osc2ModeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc2Mode, osc2ModeBox_);
    fillComboFromParam(apvts, ParamID::osc2Table, osc2TableBox_);
    osc2TableAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc2Table, osc2TableBox_);
    synthPage_.addAndMakeVisible(osc2ModeBox_);
    synthPage_.addAndMakeVisible(osc2TableBox_);
    loadWavBtn_.onClick = [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Load Custom WAV Sample", juce::File{}, "*.wav;*.aif;*.aiff");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this](const juce::FileChooser& fc) {
                                      const auto f = fc.getResult();
                                      if (f.existsAsFile()) processor_.loadCustomSampleFile(f);
                                  });
    };
    synthPage_.addAndMakeVisible(loadWavBtn_);

    osc2LevelK_ = makeKnob("Level",  ParamID::osc2Level,  ModDest::Osc2Level);
    osc2SemiK_  = makeKnob("Semi",   ParamID::osc2Semi,   ModDest::Osc2Pitch);
    osc2PosK_   = makeKnob("Pos/FM", ParamID::osc2WtPos,  ModDest::Osc2WtPos);
    osc2DetK_   = makeKnob("Detune", ParamID::osc2Detune);
    osc2UniK_   = makeKnob("Unison", ParamID::osc2Unison);
    osc2WidthK_ = makeKnob("Width",  ParamID::osc2Width);
    for (auto* k : { osc2LevelK_.get(), osc2SemiK_.get(), osc2PosK_.get(), osc2DetK_.get(), osc2UniK_.get(), osc2WidthK_.get() })
        synthPage_.addAndMakeVisible(*k);

    fillComboFromParam(apvts, ParamID::osc3Mode, osc3ModeBox_);
    osc3ModeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc3Mode, osc3ModeBox_);
    fillComboFromParam(apvts, ParamID::osc3Table, osc3TableBox_);
    osc3TableAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::osc3Table, osc3TableBox_);
    synthPage_.addAndMakeVisible(osc3ModeBox_);
    synthPage_.addAndMakeVisible(osc3TableBox_);

    osc3LevelK_ = makeKnob("Level",  ParamID::osc3Level,  ModDest::Osc3Level);
    osc3SemiK_  = makeKnob("Semi",   ParamID::osc3Semi,   ModDest::Osc3Pitch);
    osc3PosK_   = makeKnob("Pos/FM", ParamID::osc3WtPos,  ModDest::Osc3WtPos);
    osc3DetK_   = makeKnob("Detune", ParamID::osc3Detune);
    osc3UniK_   = makeKnob("Unison", ParamID::osc3Unison);
    osc3WidthK_ = makeKnob("Width",  ParamID::osc3Width);
    for (auto* k : { osc3LevelK_.get(), osc3SemiK_.get(), osc3PosK_.get(), osc3DetK_.get(), osc3UniK_.get(), osc3WidthK_.get() })
        synthPage_.addAndMakeVisible(*k);

    // Sub & Noise
    fillComboFromParam(apvts, ParamID::noiseType, noiseTypeBox_);
    noiseTypeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::noiseType, noiseTypeBox_);
    synthPage_.addAndMakeVisible(noiseTypeBox_);
    subLevelK_   = makeKnob("Sub",    ParamID::subLevel,   ModDest::SubLevel);
    punchAmtK_   = makeKnob("Punch",  ParamID::punchAmt);
    punchDecK_   = makeKnob("P.Dec",  ParamID::punchDecay);
    noiseLevelK_ = makeKnob("Noise",  ParamID::noiseLevel, ModDest::NoiseLevel);
    noiseToneK_  = makeKnob("Tone",   ParamID::noiseTone);
    for (auto* k : { subLevelK_.get(), punchAmtK_.get(), punchDecK_.get(), noiseLevelK_.get(), noiseToneK_.get() })
        synthPage_.addAndMakeVisible(*k);

    // Filter
    fillComboFromParam(apvts, ParamID::fltType, fltTypeBox_);
    fltTypeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::fltType, fltTypeBox_);
    fillComboFromParam(apvts, ParamID::fltSplitMode, fltSplitBox_);
    fltSplitAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::fltSplitMode, fltSplitBox_);
    synthPage_.addAndMakeVisible(fltTypeBox_);
    synthPage_.addAndMakeVisible(fltSplitBox_);
    synthPage_.addAndMakeVisible(filterDisplay_);
    fltCutK_   = makeKnob("Cutoff",  ParamID::fltCutoff, ModDest::FilterCutoff);
    fltResoK_  = makeKnob("Reso",    ParamID::fltReso,   ModDest::FilterReso);
    fltEnvK_   = makeKnob("Env Amt", ParamID::fltEnvAmt);
    fltDriveK_ = makeKnob("Drive",   ParamID::fltDrive,  ModDest::FilterDrive);
    for (auto* k : { fltCutK_.get(), fltResoK_.get(), fltEnvK_.get(), fltDriveK_.get() })
        synthPage_.addAndMakeVisible(*k);

    // Envelopes (ENV1 / ENV2 / ENV3)
    static constexpr const char* kEnvNames[3] = { "ENV 1 Amp", "ENV 2 Flt", "ENV 3 Mod" };
    for (int e = 0; e < 3; ++e) {
        envTabBtns_[static_cast<size_t>(e)].setButtonText(kEnvNames[e]);
        envTabBtns_[static_cast<size_t>(e)].onClick = [this, e]() {
            activeEnvTab_ = e;
            updateTabVisibility();
        };
        synthPage_.addAndMakeVisible(envTabBtns_[static_cast<size_t>(e)]);
    }
    env1Knobs_[0] = makeKnob("Atk", ParamID::env1Attack);  env1Knobs_[1] = makeKnob("Dec", ParamID::env1Decay);
    env1Knobs_[2] = makeKnob("Sus", ParamID::env1Sustain); env1Knobs_[3] = makeKnob("Rel", ParamID::env1Release);
    env2Knobs_[0] = makeKnob("Atk", ParamID::env2Attack);  env2Knobs_[1] = makeKnob("Dec", ParamID::env2Decay);
    env2Knobs_[2] = makeKnob("Sus", ParamID::env2Sustain); env2Knobs_[3] = makeKnob("Rel", ParamID::env2Release);
    env3Knobs_[0] = makeKnob("Atk", ParamID::env3Attack);  env3Knobs_[1] = makeKnob("Dec", ParamID::env3Decay);
    env3Knobs_[2] = makeKnob("Sus", ParamID::env3Sustain); env3Knobs_[3] = makeKnob("Rel", ParamID::env3Release);
    for (int i = 0; i < 4; ++i) {
        synthPage_.addAndMakeVisible(*env1Knobs_[static_cast<size_t>(i)]);
        synthPage_.addAndMakeVisible(*env2Knobs_[static_cast<size_t>(i)]);
        synthPage_.addAndMakeVisible(*env3Knobs_[static_cast<size_t>(i)]);
    }

    // Voice
    fillComboFromParam(apvts, ParamID::voiceMode, voiceModeBox_);
    voiceModeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::voiceMode, voiceModeBox_);
    synthPage_.addAndMakeVisible(voiceModeBox_);
    glideK_   = makeKnob("Glide", ParamID::glideMs);
    bendK_    = makeKnob("Bend",  ParamID::pitchBendRange);
    velSensK_ = makeKnob("Vel",   ParamID::velSens);
    for (auto* k : { glideK_.get(), bendK_.get(), velSensK_.get() })
        synthPage_.addAndMakeVisible(*k);

    // --- Tab 1: WAVE EDIT ---
    addChildComponent(waveEditor_);

    // --- Tab 2: MOD Page ---
    addChildComponent(modPage_);
    for (int s = 0; s < kNumModSources; ++s) {
        modChips_[static_cast<size_t>(s)] = std::make_unique<ModSourceChip>(
            static_cast<ModSource>(s), modSourceName(static_cast<ModSource>(s)));
        modPage_.addAndMakeVisible(*modChips_[static_cast<size_t>(s)]);
    }

    fillComboFromParam(apvts, ParamID::lfo1Shape, lfo1ShapeBox_);
    lfo1ShapeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::lfo1Shape, lfo1ShapeBox_);
    fillComboFromParam(apvts, ParamID::lfo1Sync, lfo1SyncBox_);
    lfo1SyncAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::lfo1Sync, lfo1SyncBox_);
    fillComboFromParam(apvts, ParamID::lfo2Shape, lfo2ShapeBox_);
    lfo2ShapeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::lfo2Shape, lfo2ShapeBox_);
    fillComboFromParam(apvts, ParamID::lfo2Sync, lfo2SyncBox_);
    lfo2SyncAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::lfo2Sync, lfo2SyncBox_);
    for (auto* c : { &lfo1ShapeBox_, &lfo1SyncBox_, &lfo2ShapeBox_, &lfo2SyncBox_ })
        modPage_.addAndMakeVisible(*c);

    lfo1RateK_  = makeKnob("LFO1 Rate", ParamID::lfo1Rate, ModDest::Lfo1Rate);
    lfo1ToWtK_  = makeKnob("->WT",      ParamID::lfo1ToWt);
    lfo1ToCutK_ = makeKnob("->Cut",     ParamID::lfo1ToCut);
    env2ToWtK_  = makeKnob("E2->WT",    ParamID::env2ToWt);
    lfo2RateK_  = makeKnob("LFO2 Rate", ParamID::lfo2Rate, ModDest::Lfo2Rate);
    for (auto* k : { lfo1RateK_.get(), lfo1ToWtK_.get(), lfo1ToCutK_.get(), env2ToWtK_.get(), lfo2RateK_.get() })
        modPage_.addAndMakeVisible(*k);

    randLockAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::randLock, randLockBtn_);
    modPage_.addAndMakeVisible(randLockBtn_);
    rerollSeedBtn_.onClick = [this]() { processor_.rerollRandomSeed(); };
    modPage_.addAndMakeVisible(rerollSeedBtn_);

    modMatrixPanel_ = std::make_unique<ModMatrixPanel>(processor_);
    modPage_.addAndMakeVisible(*modMatrixPanel_);

    // --- Tab 3: FX Page ---
    addChildComponent(fxPage_);
    for (int i = 0; i < kNumEffects; ++i) {
        auto& lbl = fxOrderLabels_[static_cast<size_t>(i)];
        lbl.setJustificationType(juce::Justification::centred);
        lbl.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
        lbl.setColour(juce::Label::backgroundColourId, Palette::inkDark);
        lbl.setColour(juce::Label::textColourId, Palette::bgCream);
        fxPage_.addAndMakeVisible(lbl);

        auto& lb = fxMoveLeftBtns_[static_cast<size_t>(i)];
        lb.setButtonText("<");
        lb.onClick = [this, i]() { if (i > 0) { processor_.moveFxSlot(i, i - 1); rebuildFxOrderBar(); } };
        fxPage_.addAndMakeVisible(lb);

        auto& rb = fxMoveRightBtns_[static_cast<size_t>(i)];
        rb.setButtonText(">");
        rb.onClick = [this, i]() { if (i < kNumEffects - 1) { processor_.moveFxSlot(i, i + 1); rebuildFxOrderBar(); } };
        fxPage_.addAndMakeVisible(rb);
    }

    fxDistOnAtt_   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxDistOn, fxDistOnBtn_);
    fxChorusOnAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxChorusOn, fxChorusOnBtn_);
    fxPhaserOnAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxPhaserOn, fxPhaserOnBtn_);
    fxDelayOnAtt_  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxDelayOn, fxDelayOnBtn_);
    fxReverbOnAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxReverbOn, fxReverbOnBtn_);
    fxEqOnAtt_     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxEqOn, fxEqOnBtn_);
    fxCompOnAtt_   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::fxCompOn, fxCompOnBtn_);
    for (auto* t : { &fxDistOnBtn_, &fxChorusOnBtn_, &fxPhaserOnBtn_, &fxDelayOnBtn_, &fxReverbOnBtn_, &fxEqOnBtn_, &fxCompOnBtn_ })
        fxPage_.addAndMakeVisible(*t);

    fillComboFromParam(apvts, ParamID::fxDistType, fxDistTypeBox_);
    fxDistTypeAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::fxDistType, fxDistTypeBox_);
    fillComboFromParam(apvts, ParamID::fxDelaySync, fxDelaySyncBox_);
    fxDelaySyncAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::fxDelaySync, fxDelaySyncBox_);
    fxPage_.addAndMakeVisible(fxDistTypeBox_);
    fxPage_.addAndMakeVisible(fxDelaySyncBox_);

    fxDistDriveK_   = makeKnob("Drive", ParamID::fxDistDrive, ModDest::FxDistDrive);
    fxDistToneK_    = makeKnob("Tone",  ParamID::fxDistTone);
    fxDistMixK_     = makeKnob("Mix",   ParamID::fxDistMix);
    fxChorusRateK_  = makeKnob("Rate",  ParamID::fxChorusRate);
    fxChorusDepthK_ = makeKnob("Depth", ParamID::fxChorusDepth);
    fxChorusMixK_   = makeKnob("Mix",   ParamID::fxChorusMix, ModDest::FxChorusMix);
    fxPhaserRateK_  = makeKnob("Rate",  ParamID::fxPhaserRate);
    fxPhaserDepthK_ = makeKnob("Depth", ParamID::fxPhaserDepth);
    fxPhaserFbK_    = makeKnob("Fdbk",  ParamID::fxPhaserFb);
    fxPhaserMixK_   = makeKnob("Mix",   ParamID::fxPhaserMix);
    fxDelayTimeK_   = makeKnob("Time",  ParamID::fxDelayTime);
    fxDelayFbK_     = makeKnob("Fdbk",  ParamID::fxDelayFb);
    fxDelayToneK_   = makeKnob("Tone",  ParamID::fxDelayTone);
    fxDelayMixK_    = makeKnob("Mix",   ParamID::fxDelayMix, ModDest::FxDelayMix);
    fxReverbSizeK_  = makeKnob("Size",  ParamID::fxReverbSize);
    fxReverbDampK_  = makeKnob("Damp",  ParamID::fxReverbDamp);
    fxReverbMixK_   = makeKnob("Mix",   ParamID::fxReverbMix, ModDest::FxReverbMix);
    fxEqLowK_       = makeKnob("Low",   ParamID::fxEqLow);
    fxEqMidK_       = makeKnob("Mid",   ParamID::fxEqMid);
    fxEqHighK_      = makeKnob("High",  ParamID::fxEqHigh);
    fxCompThreshK_  = makeKnob("Thresh", ParamID::fxCompThresh);
    fxCompRatioK_   = makeKnob("Ratio",  ParamID::fxCompRatio);
    fxCompMakeupK_  = makeKnob("Makeup", ParamID::fxCompMakeup);
    fxCompMixK_     = makeKnob("Mix",    ParamID::fxCompMix);

    for (auto* k : {
        fxDistDriveK_.get(), fxDistToneK_.get(), fxDistMixK_.get(),
        fxChorusRateK_.get(), fxChorusDepthK_.get(), fxChorusMixK_.get(),
        fxPhaserRateK_.get(), fxPhaserDepthK_.get(), fxPhaserFbK_.get(), fxPhaserMixK_.get(),
        fxDelayTimeK_.get(), fxDelayFbK_.get(), fxDelayToneK_.get(), fxDelayMixK_.get(),
        fxReverbSizeK_.get(), fxReverbDampK_.get(), fxReverbMixK_.get(),
        fxEqLowK_.get(), fxEqMidK_.get(), fxEqHighK_.get(),
        fxCompThreshK_.get(), fxCompRatioK_.get(), fxCompMakeupK_.get(), fxCompMixK_.get()
    }) fxPage_.addAndMakeVisible(*k);


    // --- Tab 4: PRESETS Browser ---
    presetBrowser_.onSelectPreset = [this](int idx) {
        processor_.loadFactoryPreset(idx);
        syncFromProcessor();
    };
    presetBrowser_.onToggleFavorite = [this](int idx) {
        processor_.toggleFactoryPresetFavorite(idx);
        syncFromProcessor();
    };
    presetBrowser_.isFavoriteQuery = [this](int idx) {
        return processor_.isFactoryPresetFavorite(idx);
    };
    presetBrowser_.onSaveUserPreset = [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Save Solen Preset (.solen)", juce::File{}, "*.solen");
        fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this](const juce::FileChooser& fc) {
                                      auto f = fc.getResult();
                                      if (f != juce::File{}) {
                                          if (!f.hasFileExtension(".solen"))
                                              f = f.withFileExtension(".solen");
                                          processor_.saveUserPresetToFile(f);
                                          syncFromProcessor();
                                      }
                                  });
    };
    presetBrowser_.onLoadUserPreset = [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Load Solen Preset (.solen)", juce::File{}, "*.solen");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this](const juce::FileChooser& fc) {
                                      const auto f = fc.getResult();
                                      if (f.existsAsFile()) {
                                          processor_.loadUserPresetFromFile(f);
                                          syncFromProcessor();
                                      }
                                  });
    };
    addChildComponent(presetBrowser_);

    // Default 1060 x 740 (<= 760 px tall to fit MacBook Air ~800 px usable height), resizable
    setResizable(true, true);
    setResizeLimits(960, 650, 1600, 1100);
    setSize(1060, 740);

    syncFromProcessor();
    updateTabVisibility();
    startTimerHz(20);
}

XoxicoaSolenEditor::~XoxicoaSolenEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void XoxicoaSolenEditor::setActiveTab(int tabIdx)
{
    activeTab_ = std::clamp(tabIdx, 0, 4);
    if (activeTab_ == 1) waveEditor_.reloadFromProcessor();
    if (activeTab_ == 2 && modMatrixPanel_) modMatrixPanel_->rebuildRows();
    if (activeTab_ == 4) presetBrowser_.setActivePreset(processor_.getCurrentFactoryPresetIndex(), processor_.getActiveEngineSummary());
    if (activeTab_ == 3) rebuildFxOrderBar();
    updateTabVisibility();
    repaint();
}

void XoxicoaSolenEditor::updateTabVisibility()
{
    synthPage_.setVisible(activeTab_ == 0);
    waveEditor_.setVisible(activeTab_ == 1);
    modPage_.setVisible(activeTab_ == 2);
    fxPage_.setVisible(activeTab_ == 3);
    presetBrowser_.setVisible(activeTab_ == 4);

    for (int i = 0; i < 5; ++i) {
        auto& b = tabBtns_[static_cast<size_t>(i)];
        b.setColour(juce::TextButton::buttonColourId, i == activeTab_ ? Palette::terracotta : Palette::bgCream);
        b.setColour(juce::TextButton::textColourOffId, i == activeTab_ ? Palette::bgCream : Palette::inkDark);
    }

    for (int e = 0; e < 3; ++e) {
        auto& b = envTabBtns_[static_cast<size_t>(e)];
        b.setColour(juce::TextButton::buttonColourId, e == activeEnvTab_ ? Palette::inkDark : Palette::bgCream);
        b.setColour(juce::TextButton::textColourOffId, e == activeEnvTab_ ? Palette::bgCream : Palette::inkDark);
    }
    for (int i = 0; i < 4; ++i) {
        env1Knobs_[static_cast<size_t>(i)]->setVisible(activeEnvTab_ == 0);
        env2Knobs_[static_cast<size_t>(i)]->setVisible(activeEnvTab_ == 1);
        env3Knobs_[static_cast<size_t>(i)]->setVisible(activeEnvTab_ == 2);
    }
}

void XoxicoaSolenEditor::rebuildFxOrderBar()
{
    const auto order = processor_.getFxOrder();
    for (int i = 0; i < kNumEffects; ++i) {
        const auto fx = static_cast<FxType>(order[static_cast<size_t>(i)]);
        fxOrderLabels_[static_cast<size_t>(i)].setText(
            juce::String(i + 1) + ". " + fxTypeName(fx), juce::dontSendNotification);
    }
}

void XoxicoaSolenEditor::updateModIndicators()
{
    const auto routes = processor_.getModRoutes();
    std::array<float, kNumModDests> sums{};
    for (const auto& rt : routes) {
        if (!rt.enabled || rt.dest == ModDest::None) continue;
        sums[static_cast<size_t>(rt.dest)] += rt.depth;
    }
    // Update key knobs
    osc1LevelK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc1Level)]);
    osc1SemiK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc1Pitch)]);
    osc1PosK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc1WtPos)]);
    osc1DetK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc1Detune)]);
    osc2LevelK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc2Level)]);
    osc2SemiK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc2Pitch)]);
    osc2PosK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc2WtPos)]);
    osc3LevelK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc3Level)]);
    osc3SemiK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc3Pitch)]);
    osc3PosK_->setModIndicator(sums[static_cast<size_t>(ModDest::Osc3WtPos)]);
    subLevelK_->setModIndicator(sums[static_cast<size_t>(ModDest::SubLevel)]);
    noiseLevelK_->setModIndicator(sums[static_cast<size_t>(ModDest::NoiseLevel)]);
    fltCutK_->setModIndicator(sums[static_cast<size_t>(ModDest::FilterCutoff)]);
    fltResoK_->setModIndicator(sums[static_cast<size_t>(ModDest::FilterReso)]);
    fltDriveK_->setModIndicator(sums[static_cast<size_t>(ModDest::FilterDrive)]);
    masterKnob_->setModIndicator(sums[static_cast<size_t>(ModDest::MasterGain)]);
    fxDistDriveK_->setModIndicator(sums[static_cast<size_t>(ModDest::FxDistDrive)]);
    fxChorusMixK_->setModIndicator(sums[static_cast<size_t>(ModDest::FxChorusMix)]);
    fxDelayMixK_->setModIndicator(sums[static_cast<size_t>(ModDest::FxDelayMix)]);
    fxReverbMixK_->setModIndicator(sums[static_cast<size_t>(ModDest::FxReverbMix)]);
}

void XoxicoaSolenEditor::syncFromProcessor()
{
    const auto extra = processor_.getExtraState();
    typeBox_.setSelectedId(std::clamp(extra.genControls.type, 0, kNumSoundTypes - 1) + 1, juce::dontSendNotification);
    moodBox_.setSelectedId(std::clamp(extra.genControls.mood, 0, kNumSoundMoods - 1) + 1, juce::dontSendNotification);
    brightSlider_.setValue(extra.genControls.brightness, juce::dontSendNotification);
    moveSlider_.setValue(extra.genControls.movement, juce::dontSendNotification);
    compSlider_.setValue(extra.genControls.complexity, juce::dontSendNotification);
    weirdSlider_.setValue(extra.genControls.weirdness, juce::dontSendNotification);

    for (int m = 0; m < 4; ++m)
        macroKnobs_[static_cast<size_t>(m)]->setLabel(extra.macros[static_cast<size_t>(m)].name);

    favBtn_.setColour(juce::TextButton::buttonColourId, extra.isFavorite ? Palette::terracotta : Palette::bgCream);
    favBtn_.setColour(juce::TextButton::textColourOffId, extra.isFavorite ? Palette::bgCream : Palette::inkDark);
    const auto st = processor_.getStatusText();
    const juce::String statusLine = st.startsWith(extra.patchName) ? st : (extra.patchName + "  |  " + st);
    statusLbl_.setText(statusLine, juce::dontSendNotification);
    presetNameBtn_.setButtonText(extra.patchName);

    const int fxCount = processor_.getActiveFxCount();
    tabBtns_[3].setButtonText(fxCount > 0 ? ("FX (" + juce::String(fxCount) + ")") : "FX");
    filterDisplay_.repaint();
    presetBrowser_.setActivePreset(processor_.getCurrentFactoryPresetIndex(), processor_.getActiveEngineSummary());

    rebuildFxOrderBar();
    updateModIndicators();
    if (activeTab_ == 1) waveEditor_.reloadFromProcessor();
    if (activeTab_ == 2 && modMatrixPanel_) modMatrixPanel_->rebuildRows();
}

void XoxicoaSolenEditor::refreshDisplays()
{
    syncFromProcessor();
    scope_.repaint();
    repaint();
}

void XoxicoaSolenEditor::timerCallback()
{
    scope_.repaint();
    if (activeTab_ == 0) filterDisplay_.repaint();
    const uint64_t rev = processor_.getPatchRevision();
    if (rev != lastRevision_) {
        lastRevision_ = rev;
        syncFromProcessor();
    }
    const bool busy = processor_.isGenerating();
    genBtn_.setButtonText(busy ? "SCORING..." : "GENERATE");
}

void XoxicoaSolenEditor::paint(juce::Graphics& g)
{
    g.fillAll(Palette::bgCream);

    // Top bar background
    auto topBar = getLocalBounds().removeFromTop(54);
    g.setColour(Palette::panelBg);
    g.fillRect(topBar);
    g.setColour(Palette::panelBorder);
    g.drawHorizontalLine(53, 0.0f, static_cast<float>(getWidth()));

    // Brand
    g.setColour(Palette::inkDark);
    g.setFont(juce::FontOptions(16.0f).withStyle("Bold"));
    g.drawText("XOXICOA SOLEN", 12, 8, 155, 22, juce::Justification::centredLeft);
    g.setColour(Palette::terracotta);
    g.setFont(juce::FontOptions(10.5f).withStyle("Bold"));
    g.drawText("v1.0.1 STUDIO", 12, 29, 130, 16, juce::Justification::centredLeft);

    // Persistent Generate & Macro Strip background
    auto genStrip = getLocalBounds().withTrimmedTop(58).removeFromTop(96).reduced(10, 0);
    drawCard(g, genStrip);

    // Active page card frames
    auto content = getLocalBounds().withTrimmedTop(160).reduced(10, 6);
    if (activeTab_ == 0) {
        auto topRow = content.removeFromTop(content.getHeight() * 48 / 100);
        content.removeFromTop(8);
        const int colW = (topRow.getWidth() - 16) / 3;
        drawCard(g, topRow.withWidth(colW), "OSC 1");
        drawCard(g, topRow.withX(topRow.getX() + colW + 8).withWidth(colW), "OSC 2");
        drawCard(g, topRow.withX(topRow.getX() + 2 * (colW + 8)).withWidth(topRow.getRight() - (topRow.getX() + 2 * (colW + 8))), "OSC 3");

        // Bottom row: Sub/Noise, Filter, Envelopes, Voice
        auto b = content;
        const int w1 = b.getWidth() * 26 / 100;
        const int w2 = b.getWidth() * 26 / 100;
        const int w3 = b.getWidth() * 28 / 100;
        drawCard(g, b.removeFromLeft(w1), "SUB & NOISE");
        b.removeFromLeft(8);
        drawCard(g, b.removeFromLeft(w2), "FILTER");
        b.removeFromLeft(8);
        drawCard(g, b.removeFromLeft(w3), "ENVELOPES");
        b.removeFromLeft(8);
        drawCard(g, b, "VOICE");
    } else if (activeTab_ == 1) {
        drawCard(g, content, "HAND WAVE EDITOR - OSC 1");
    } else if (activeTab_ == 2) {
        auto topStrip = content.removeFromTop(54);
        drawCard(g, topStrip, "MOD SOURCES (drag chip onto any knob)");
        content.removeFromTop(8);
        auto midRow = content.removeFromTop(148);
        const int w1 = midRow.getWidth() * 44 / 100;
        const int w2 = midRow.getWidth() * 28 / 100;
        drawCard(g, midRow.removeFromLeft(w1), "LFO 1 & ENV2");
        midRow.removeFromLeft(8);
        drawCard(g, midRow.removeFromLeft(w2), "LFO 2");
        midRow.removeFromLeft(8);
        drawCard(g, midRow, "CONTROLLED RANDOMNESS");
    } else if (activeTab_ == 3) {
        auto chainBar = content.removeFromTop(60);
        drawCard(g, chainBar, "REORDERABLE FX CHAIN (click < / > to reorder signal flow)");
        content.removeFromTop(8);
        auto row1 = content.removeFromTop(content.getHeight() / 2 - 4);
        content.removeFromTop(8);
        auto row2 = content;
        const int c4 = (row1.getWidth() - 24) / 4;
        for (int i = 0; i < 4; ++i)
            drawCard(g, row1.withX(row1.getX() + i * (c4 + 8)).withWidth(c4));
        const int c3 = (row2.getWidth() - 16) / 3;
        for (int i = 0; i < 3; ++i)
            drawCard(g, row2.withX(row2.getX() + i * (c3 + 8)).withWidth(c3));
    }
}

void XoxicoaSolenEditor::resized()
{
    auto area = getLocalBounds();

    // --- Top Bar (54 px) ---
    auto topBar = area.removeFromTop(54).reduced(10, 8);
    topBar.removeFromLeft(138); // brand
    static constexpr int kTabWidths[5] = { 62, 56, 48, 58, 70 };
    for (int i = 0; i < 5; ++i) {
        tabBtns_[static_cast<size_t>(i)].setBounds(topBar.removeFromLeft(kTabWidths[i]).reduced(1, 2));
    }
    topBar.removeFromLeft(6);
    prevPresetBtn_.setBounds(topBar.removeFromLeft(22).reduced(1, 2));
    presetNameBtn_.setBounds(topBar.removeFromLeft(134).reduced(1, 2));
    nextPresetBtn_.setBounds(topBar.removeFromLeft(22).reduced(1, 2));
    topBar.removeFromLeft(6);

    scope_.setBounds(topBar.removeFromRight(96).reduced(1, 2));
    topBar.removeFromRight(4);
    masterKnob_->setBounds(topBar.removeFromRight(62).expanded(0, 6));
    topBar.removeFromRight(4);

    loadSclBtn_.setBounds(topBar.removeFromRight(34).reduced(1, 2));
    tuningBox_.setBounds(topBar.removeFromRight(std::min(96, std::max(72, topBar.getWidth() / 2))).reduced(1, 2));
    qualityBox_.setBounds(topBar.reduced(1, 2));

    // --- Persistent Generate & Macro Strip (96 px) ---
    area.removeFromTop(4);
    auto genStrip = area.removeFromTop(96).reduced(18, 6);
    auto macroZone = genStrip.removeFromRight(290);
    genStrip.removeFromRight(10);

    auto gRow1 = genStrip.removeFromTop(30);
    genBtn_.setBounds(gRow1.removeFromLeft(96).reduced(1));
    gRow1.removeFromLeft(4);
    typeBox_.setBounds(gRow1.removeFromLeft(82).reduced(1));
    moodBox_.setBounds(gRow1.removeFromLeft(84).reduced(1));
    gRow1.removeFromLeft(4);
    mutateBtn_.setBounds(gRow1.removeFromLeft(56).reduced(1));
    breedBtn_.setBounds(gRow1.removeFromLeft(52).reduced(1));
    setBBtn_.setBounds(gRow1.removeFromLeft(44).reduced(1));
    moreBtn_.setBounds(gRow1.removeFromLeft(46).reduced(1));
    undoBtn_.setBounds(gRow1.removeFromLeft(44).reduced(1));
    redoBtn_.setBounds(gRow1.removeFromLeft(44).reduced(1));
    favBtn_.setBounds(gRow1.removeFromLeft(38).reduced(1));
    dragWavBtn_.setBounds(gRow1.removeFromLeft(std::min(72, gRow1.getWidth())).reduced(1));

    genStrip.removeFromTop(4);
    auto gRow2 = genStrip.removeFromTop(24);
    const int sw = gRow2.getWidth() / 4;
    auto placeGenSlider = [&](juce::Label& l, juce::Slider& s) {
        auto cell = gRow2.removeFromLeft(sw).reduced(2, 0);
        l.setBounds(cell.removeFromLeft(42));
        s.setBounds(cell);
    };
    placeGenSlider(brightLbl_, brightSlider_);
    placeGenSlider(moveLbl_,   moveSlider_);
    placeGenSlider(compLbl_,   compSlider_);
    placeGenSlider(weirdLbl_,  weirdSlider_);

    genStrip.removeFromTop(2);
    statusLbl_.setBounds(genStrip);

    const int mw = macroZone.getWidth() / 4;
    for (int m = 0; m < 4; ++m)
        macroKnobs_[static_cast<size_t>(m)]->setBounds(macroZone.removeFromLeft(mw).reduced(2, 0));

    // --- Tab Content Area ---
    area.removeFromTop(6);
    auto content = area.reduced(10, 6);
    synthPage_.setBounds(content);
    waveEditor_.setBounds(content.withTrimmedTop(20));
    modPage_.setBounds(content);
    fxPage_.setBounds(content);
    presetBrowser_.setBounds(content);

    // Layout Tab 0: SYNTH
    {
        auto b = synthPage_.getLocalBounds();
        auto topRow = b.removeFromTop(b.getHeight() * 48 / 100);
        b.removeFromTop(8);
        const int colW = (topRow.getWidth() - 16) / 3;

        auto layoutOscCard = [](juce::Rectangle<int> card,
                                juce::ComboBox& modeBox, juce::ComboBox& tblBox, juce::Component* extraBtn,
                                std::array<ModKnob*, 6> knobs) {
            card = card.reduced(10, 8);
            card.removeFromTop(18);
            auto comboRow = card.removeFromTop(24);
            modeBox.setBounds(comboRow.removeFromLeft(94).reduced(1));
            comboRow.removeFromLeft(4);
            if (extraBtn != nullptr) {
                extraBtn->setBounds(comboRow.removeFromRight(88).reduced(1));
                comboRow.removeFromRight(4);
            }
            tblBox.setBounds(comboRow.reduced(1));
            card.removeFromTop(6);
            auto r1 = card.removeFromTop(card.getHeight() / 2);
            auto r2 = card;
            const int kw = r1.getWidth() / 3;
            for (int i = 0; i < 3; ++i) knobs[static_cast<size_t>(i)]->setBounds(r1.removeFromLeft(kw).reduced(2));
            for (int i = 3; i < 6; ++i) knobs[static_cast<size_t>(i)]->setBounds(r2.removeFromLeft(kw).reduced(2));
        };

        layoutOscCard(topRow.withWidth(colW), osc1ModeBox_, osc1TableBox_, &osc1SrcBox_,
                      { osc1LevelK_.get(), osc1SemiK_.get(), osc1PosK_.get(), osc1DetK_.get(), osc1UniK_.get(), osc1WidthK_.get() });
        layoutOscCard(topRow.withX(topRow.getX() + colW + 8).withWidth(colW), osc2ModeBox_, osc2TableBox_, &loadWavBtn_,
                      { osc2LevelK_.get(), osc2SemiK_.get(), osc2PosK_.get(), osc2DetK_.get(), osc2UniK_.get(), osc2WidthK_.get() });
        layoutOscCard(topRow.withX(topRow.getX() + 2 * (colW + 8)).withWidth(topRow.getRight() - (topRow.getX() + 2 * (colW + 8))),
                      osc3ModeBox_, osc3TableBox_, nullptr,
                      { osc3LevelK_.get(), osc3SemiK_.get(), osc3PosK_.get(), osc3DetK_.get(), osc3UniK_.get(), osc3WidthK_.get() });

        // Bottom Row
        const int w1 = b.getWidth() * 26 / 100;
        const int w2 = b.getWidth() * 26 / 100;
        const int w3 = b.getWidth() * 28 / 100;

        // Sub & Noise
        {
            auto c = b.removeFromLeft(w1).reduced(10, 8);
            c.removeFromTop(18);
            noiseTypeBox_.setBounds(c.removeFromTop(24).reduced(1));
            c.removeFromTop(6);
            auto r1 = c.removeFromTop(c.getHeight() / 2);
            auto r2 = c;
            const int kw = r1.getWidth() / 3;
            subLevelK_->setBounds(r1.removeFromLeft(kw).reduced(2));
            punchAmtK_->setBounds(r1.removeFromLeft(kw).reduced(2));
            punchDecK_->setBounds(r1.reduced(2));
            noiseLevelK_->setBounds(r2.removeFromLeft(r2.getWidth() / 2).reduced(2));
            noiseToneK_->setBounds(r2.reduced(2));
        }
        b.removeFromLeft(8);

        // Filter
        {
            auto c = b.removeFromLeft(w2).reduced(10, 8);
            c.removeFromTop(18);
            auto cr = c.removeFromTop(22);
            fltTypeBox_.setBounds(cr.removeFromLeft(cr.getWidth() / 2).reduced(1));
            fltSplitBox_.setBounds(cr.reduced(1));
            c.removeFromTop(4);
            filterDisplay_.setBounds(c.removeFromTop(38));
            c.removeFromTop(4);
            auto r1 = c.removeFromTop(c.getHeight() / 2);
            auto r2 = c;
            fltCutK_->setBounds(r1.removeFromLeft(r1.getWidth() / 2).reduced(2, 1));
            fltResoK_->setBounds(r1.reduced(2, 1));
            fltEnvK_->setBounds(r2.removeFromLeft(r2.getWidth() / 2).reduced(2, 1));
            fltDriveK_->setBounds(r2.reduced(2, 1));
        }
        b.removeFromLeft(8);

        // Envelopes
        {
            auto c = b.removeFromLeft(w3).reduced(10, 8);
            c.removeFromTop(18);
            auto tabRow = c.removeFromTop(24);
            const int tw = tabRow.getWidth() / 3;
            for (int e = 0; e < 3; ++e)
                envTabBtns_[static_cast<size_t>(e)].setBounds(tabRow.removeFromLeft(tw).reduced(1));
            c.removeFromTop(6);
            auto r1 = c.removeFromTop(c.getHeight() / 2);
            auto r2 = c;
            auto placeEnv = [&](std::array<std::unique_ptr<ModKnob>, 4>& arr) {
                arr[0]->setBounds(r1.withWidth(r1.getWidth() / 2).reduced(2));
                arr[1]->setBounds(r1.withTrimmedLeft(r1.getWidth() / 2).reduced(2));
                arr[2]->setBounds(r2.withWidth(r2.getWidth() / 2).reduced(2));
                arr[3]->setBounds(r2.withTrimmedLeft(r2.getWidth() / 2).reduced(2));
            };
            placeEnv(env1Knobs_);
            placeEnv(env2Knobs_);
            placeEnv(env3Knobs_);
        }
        b.removeFromLeft(8);

        // Voice
        {
            auto c = b.reduced(10, 8);
            c.removeFromTop(18);
            voiceModeBox_.setBounds(c.removeFromTop(24).reduced(1));
            c.removeFromTop(6);
            auto r1 = c.removeFromTop(c.getHeight() / 2);
            auto r2 = c;
            glideK_->setBounds(r1.removeFromLeft(r1.getWidth() / 2).reduced(2));
            bendK_->setBounds(r1.reduced(2));
            velSensK_->setBounds(r2.reduced(2));
        }
    }

    // Layout Tab 2: MOD
    {
        auto b = modPage_.getLocalBounds();
        auto chipBar = b.removeFromTop(54).reduced(10, 6);
        chipBar.removeFromTop(18);
        const int cw = chipBar.getWidth() / kNumModSources;
        for (int s = 0; s < kNumModSources; ++s)
            modChips_[static_cast<size_t>(s)]->setBounds(chipBar.removeFromLeft(cw).reduced(2));

        b.removeFromTop(8);
        auto midRow = b.removeFromTop(148);
        const int w1 = midRow.getWidth() * 44 / 100;
        const int w2 = midRow.getWidth() * 28 / 100;

        // LFO 1
        {
            auto c = midRow.removeFromLeft(w1).reduced(10, 8);
            c.removeFromTop(18);
            auto cr = c.removeFromTop(24);
            lfo1ShapeBox_.setBounds(cr.removeFromLeft(cr.getWidth() / 2).reduced(1));
            lfo1SyncBox_.setBounds(cr.reduced(1));
            c.removeFromTop(4);
            const int kw = c.getWidth() / 4;
            lfo1RateK_->setBounds(c.removeFromLeft(kw).reduced(2));
            lfo1ToWtK_->setBounds(c.removeFromLeft(kw).reduced(2));
            lfo1ToCutK_->setBounds(c.removeFromLeft(kw).reduced(2));
            env2ToWtK_->setBounds(c.reduced(2));
        }
        midRow.removeFromLeft(8);

        // LFO 2
        {
            auto c = midRow.removeFromLeft(w2).reduced(10, 8);
            c.removeFromTop(18);
            auto cr = c.removeFromTop(24);
            lfo2ShapeBox_.setBounds(cr.removeFromLeft(cr.getWidth() / 2).reduced(1));
            lfo2SyncBox_.setBounds(cr.reduced(1));
            c.removeFromTop(4);
            lfo2RateK_->setBounds(c.reduced(2));
        }
        midRow.removeFromLeft(8);

        // Random
        {
            auto c = midRow.reduced(10, 8);
            c.removeFromTop(24);
            randLockBtn_.setBounds(c.removeFromTop(28));
            c.removeFromTop(8);
            rerollSeedBtn_.setBounds(c.removeFromTop(28).withWidth(110));
        }

        b.removeFromTop(8);
        if (modMatrixPanel_)
            modMatrixPanel_->setBounds(b);
    }

    // Layout Tab 3: FX
    {
        auto b = fxPage_.getLocalBounds();
        auto chainBar = b.removeFromTop(60).reduced(10, 6);
        chainBar.removeFromTop(18);
        const int slotW = chainBar.getWidth() / kNumEffects;
        for (int i = 0; i < kNumEffects; ++i) {
            auto slot = chainBar.removeFromLeft(slotW).reduced(3, 1);
            fxMoveLeftBtns_[static_cast<size_t>(i)].setBounds(slot.removeFromLeft(22));
            fxMoveRightBtns_[static_cast<size_t>(i)].setBounds(slot.removeFromRight(22));
            fxOrderLabels_[static_cast<size_t>(i)].setBounds(slot.reduced(2, 0));
        }

        b.removeFromTop(8);
        auto row1 = b.removeFromTop(b.getHeight() / 2 - 4);
        b.removeFromTop(8);
        auto row2 = b;

        auto layoutFxCard = [](juce::Rectangle<int> card, juce::ToggleButton& onBtn,
                               juce::ComboBox* optBox, std::initializer_list<ModKnob*> knobs) {
            card = card.reduced(8, 6);
            auto hdr = card.removeFromTop(24);
            if (optBox != nullptr) {
                optBox->setBounds(hdr.removeFromRight(84).reduced(1));
                hdr.removeFromRight(4);
            }
            onBtn.setBounds(hdr);
            card.removeFromTop(6);
            const int n = static_cast<int>(knobs.size());
            const int kw = card.getWidth() / std::max(1, n);
            for (auto* k : knobs)
                k->setBounds(card.removeFromLeft(kw).reduced(2));
        };

        const int c4 = (row1.getWidth() - 24) / 4;
        layoutFxCard(row1.withWidth(c4), fxDistOnBtn_, &fxDistTypeBox_,
                     { fxDistDriveK_.get(), fxDistToneK_.get(), fxDistMixK_.get() });
        layoutFxCard(row1.withX(row1.getX() + c4 + 8).withWidth(c4), fxChorusOnBtn_, nullptr,
                     { fxChorusRateK_.get(), fxChorusDepthK_.get(), fxChorusMixK_.get() });
        layoutFxCard(row1.withX(row1.getX() + 2 * (c4 + 8)).withWidth(c4), fxPhaserOnBtn_, nullptr,
                     { fxPhaserRateK_.get(), fxPhaserDepthK_.get(), fxPhaserFbK_.get(), fxPhaserMixK_.get() });
        layoutFxCard(row1.withX(row1.getX() + 3 * (c4 + 8)).withWidth(c4), fxDelayOnBtn_, &fxDelaySyncBox_,
                     { fxDelayTimeK_.get(), fxDelayFbK_.get(), fxDelayToneK_.get(), fxDelayMixK_.get() });

        const int c3 = (row2.getWidth() - 16) / 3;
        layoutFxCard(row2.withWidth(c3), fxReverbOnBtn_, nullptr,
                     { fxReverbSizeK_.get(), fxReverbDampK_.get(), fxReverbMixK_.get() });
        layoutFxCard(row2.withX(row2.getX() + c3 + 8).withWidth(c3), fxEqOnBtn_, nullptr,
                     { fxEqLowK_.get(), fxEqMidK_.get(), fxEqHighK_.get() });
        layoutFxCard(row2.withX(row2.getX() + 2 * (c3 + 8)).withWidth(c3), fxCompOnBtn_, nullptr,
                     { fxCompThreshK_.get(), fxCompRatioK_.get(), fxCompMakeupK_.get(), fxCompMixK_.get() });
    }
}
