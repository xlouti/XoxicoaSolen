#include "PluginEditor.h"
#include <cmath>

using namespace solen::Palette;

// ============================================================================
// LiveScopeComponent
// ============================================================================
LiveScopeComponent::LiveScopeComponent(const solen::ScopeBuffer& buf)
    : scope_(buf)
{
    startTimerHz(30);
}

void LiveScopeComponent::timerCallback()
{
    refreshFromScope();
}

void LiveScopeComponent::refreshFromScope()
{
    scope_.copyLatest(samples_.data(), static_cast<int>(samples_.size()));
    repaint();
}

void LiveScopeComponent::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(scopeBg);
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(panelBorder);
    g.drawRoundedRectangle(r.reduced(0.5f), 7.0f, 1.1f);

    const auto inner = r.reduced(7.0f, 6.0f);
    const float midY = inner.getCentreY();

    g.setColour(scopeGrid);
    g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());
    g.drawHorizontalLine(static_cast<int>(inner.getY() + inner.getHeight() * 0.25f), inner.getX(), inner.getRight());
    g.drawHorizontalLine(static_cast<int>(inner.getY() + inner.getHeight() * 0.75f), inner.getX(), inner.getRight());

    juce::Path wave;
    const int n = static_cast<int>(samples_.size());
    for (int i = 0; i < n; ++i) {
        const float x = inner.getX() + (static_cast<float>(i) / static_cast<float>(n - 1)) * inner.getWidth();
        const float y = midY - std::clamp(samples_[static_cast<size_t>(i)], -1.0f, 1.0f) * (inner.getHeight() * 0.44f);
        if (i == 0) wave.startNewSubPath(x, y);
        else        wave.lineTo(x, y);
    }

    g.setColour(terracottaHi.withAlpha(0.25f));
    g.strokePath(wave, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(terracottaHi);
    g.strokePath(wave, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(bgCream.withAlpha(0.65f));
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("OUTPUT SCOPE", inner.toNearestInt().removeFromTop(12), juce::Justification::topRight, false);
}

// ============================================================================
// WavetableDisplayComponent
// ============================================================================
WavetableDisplayComponent::WavetableDisplayComponent(XoxicoaSolenProcessor& proc)
    : processor_(proc)
{
    refreshNow();
    startTimerHz(20);
}

void WavetableDisplayComponent::timerCallback()
{
    auto& apvts = processor_.getAPVTS();
    const int src   = static_cast<int>(apvts.getRawParameterValue(solen::ParamID::osc1WtSource)->load());
    const int table = static_cast<int>(apvts.getRawParameterValue(solen::ParamID::osc1Table)->load());
    const int wave  = static_cast<int>(apvts.getRawParameterValue(solen::ParamID::osc1Wave)->load());
    const float pos = apvts.getRawParameterValue(solen::ParamID::osc1WtPos)->load();
    const uint64_t rev = processor_.getPatchRevision();

    if (src != lastSrc_ || table != lastTable_ || wave != lastWave_ || std::abs(pos - lastPos_) > 0.002f || rev != lastRev_)
        refreshNow();
}

void WavetableDisplayComponent::refreshNow()
{
    auto& apvts = processor_.getAPVTS();
    lastSrc_   = static_cast<int>(apvts.getRawParameterValue(solen::ParamID::osc1WtSource)->load());
    lastTable_ = static_cast<int>(apvts.getRawParameterValue(solen::ParamID::osc1Table)->load());
    lastWave_  = static_cast<int>(apvts.getRawParameterValue(solen::ParamID::osc1Wave)->load());
    lastPos_   = apvts.getRawParameterValue(solen::ParamID::osc1WtPos)->load();
    lastRev_   = processor_.getPatchRevision();

    processor_.copyCurrentPreviewWave(wave_.data(), static_cast<int>(wave_.size()));
    repaint();
}

void WavetableDisplayComponent::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(scopeBg);
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(panelBorder);
    g.drawRoundedRectangle(r.reduced(0.5f), 7.0f, 1.1f);

    const auto inner = r.reduced(7.0f, 6.0f);
    const float midY = inner.getCentreY() + 3.0f;

    g.setColour(scopeGrid);
    g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

    juce::Path path;
    const int n = static_cast<int>(wave_.size());
    for (int i = 0; i < n; ++i) {
        const float x = inner.getX() + (static_cast<float>(i) / static_cast<float>(n - 1)) * inner.getWidth();
        const float y = midY - std::clamp(wave_[static_cast<size_t>(i)], -1.1f, 1.1f) * (inner.getHeight() * 0.36f);
        if (i == 0) path.startNewSubPath(x, y);
        else        path.lineTo(x, y);
    }

    g.setColour(terracotta.withAlpha(0.28f));
    g.strokePath(path, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(bgCream);
    g.strokePath(path, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(bgCream.withAlpha(0.65f));
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    const juce::String tag = (lastSrc_ == 1) ? "GENERATED WT" : "WAVETABLE";
    g.drawText(tag, inner.toNearestInt().removeFromTop(12), juce::Justification::topLeft, false);
    g.drawText("POS " + juce::String(static_cast<int>(std::round(lastPos_ * 100.0f))) + "%",
               inner.toNearestInt().removeFromTop(12), juce::Justification::topRight, false);
}

// ============================================================================
// FilterDisplayComponent
// ============================================================================
FilterDisplayComponent::FilterDisplayComponent(juce::AudioProcessorValueTreeState& apvts)
    : apvts_(apvts)
{
    pType_  = apvts_.getRawParameterValue(solen::ParamID::fltType);
    pSplit_ = apvts_.getRawParameterValue(solen::ParamID::fltSplitMode);
    pCut_   = apvts_.getRawParameterValue(solen::ParamID::fltCutoff);
    pReso_  = apvts_.getRawParameterValue(solen::ParamID::fltReso);
    pDrive_ = apvts_.getRawParameterValue(solen::ParamID::fltDrive);
    refreshNow();
    startTimerHz(20);
}

void FilterDisplayComponent::timerCallback()
{
    const int t = static_cast<int>(pType_->load());
    const int s = static_cast<int>(pSplit_->load());
    const float c = pCut_->load();
    const float r = pReso_->load();
    const float d = pDrive_->load();
    if (t != type_ || s != split_ || std::abs(c - cutoff_) > 1.0f || std::abs(r - reso_) > 0.005f || std::abs(d - drive_) > 0.005f)
        refreshNow();
}

void FilterDisplayComponent::refreshNow()
{
    type_   = static_cast<int>(pType_->load());
    split_  = static_cast<int>(pSplit_->load());
    cutoff_ = pCut_->load();
    reso_   = pReso_->load();
    drive_  = pDrive_->load();
    repaint();
}

void FilterDisplayComponent::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(scopeBg);
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(panelBorder);
    g.drawRoundedRectangle(r.reduced(0.5f), 7.0f, 1.1f);

    const auto inner = r.reduced(7.0f, 6.0f);
    const float baseY = inner.getBottom() - 8.0f;
    const float topY = inner.getY() + 14.0f;
    const float spanY = std::max(10.0f, baseY - topY);

    g.setColour(scopeGrid);
    g.drawHorizontalLine(static_cast<int>(topY + spanY * 0.45f), inner.getX(), inner.getRight());

    juce::Path curve;
    const int pts = 96;
    const float fc = std::clamp(cutoff_, 20.0f, 20000.0f);
    const float q = 0.707f + reso_ * 4.5f;

    for (int i = 0; i < pts; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float f = 20.0f * std::pow(1000.0f, u);
        const float ratio = f / fc;
        float mag = 1.0f;

        if (type_ == 0) {
            const float r2 = ratio * ratio;
            const float denom = std::sqrt(std::pow(1.0f - r2, 2.0f) + r2 / (q * q));
            mag = 1.0f / std::max(0.15f, denom * (1.0f + 0.35f * r2));
        } else if (type_ == 1) {
            const float r2 = ratio * ratio;
            mag = 1.0f / std::sqrt(std::pow(1.0f - r2, 2.0f) + r2 / (q * q));
        } else if (type_ == 2) {
            const float r2 = ratio * ratio;
            mag = (ratio / q) / std::sqrt(std::pow(1.0f - r2, 2.0f) + r2 / (q * q));
        } else if (type_ == 3) {
            const float r2 = ratio * ratio;
            mag = r2 / std::sqrt(std::pow(1.0f - r2, 2.0f) + r2 / (q * q));
        } else {
            const float r2 = ratio * ratio;
            const float low = 1.0f / (1.0f + r2);
            const float high = (r2 / (1.0f + r2)) * (1.0f + drive_ * 0.9f + reso_ * 0.5f);
            mag = low + high;
        }

        const float db = std::clamp(20.0f * std::log10(std::max(0.01f, mag)), -24.0f, 12.0f);
        const float yNorm = (db + 24.0f) / 36.0f;
        const float x = inner.getX() + u * inner.getWidth();
        const float y = baseY - yNorm * spanY;
        if (i == 0) curve.startNewSubPath(x, y);
        else        curve.lineTo(x, y);
    }

    g.setColour(terracottaHi.withAlpha(0.28f));
    g.strokePath(curve, juce::PathStrokeType(3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(terracottaHi);
    g.strokePath(curve, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float cutU = std::clamp(std::log10(fc / 20.0f) / 3.0f, 0.0f, 1.0f);
    const float cutX = inner.getX() + cutU * inner.getWidth();
    g.setColour(bgCream.withAlpha(0.45f));
    g.drawVerticalLine(static_cast<int>(cutX), topY, baseY);

    static constexpr const char* kFltNames[5] = { "LADDER 24", "SVF LP", "SVF BP", "SVF HP", "SPLIT-FOLD" };
    g.setColour(bgCream.withAlpha(0.65f));
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText(kFltNames[std::clamp(type_, 0, 4)], inner.toNearestInt().removeFromTop(12), juce::Justification::topLeft, false);
    g.drawText(solen::formatHz(fc, 0), inner.toNearestInt().removeFromTop(12), juce::Justification::topRight, false);
}

// ============================================================================
// KnobCell / LocalKnobCell / ChoiceCell / DragWavPill
// ============================================================================
KnobCell::KnobCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title)
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centred);
    title_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    title_.setColour(juce::Label::textColourId, inkMuted);
    addAndMakeVisible(title_);

    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 62, 15);
    slider_.setColour(juce::Slider::textBoxTextColourId, inkDark);
    slider_.setPopupDisplayEnabled(false, false, this);
    addAndMakeVisible(slider_);

    attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider_);
}

void KnobCell::setTitle(const juce::String& newTitle)
{
    title_.setText(newTitle.toUpperCase(), juce::dontSendNotification);
}

void KnobCell::resized()
{
    auto r = getLocalBounds();
    title_.setBounds(r.removeFromTop(13));
    slider_.setBounds(r);
}

LocalKnobCell::LocalKnobCell(const juce::String& title, float initialVal, std::function<void(float)> onChange)
    : onChange_(std::move(onChange))
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centred);
    title_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    title_.setColour(juce::Label::textColourId, inkMuted);
    addAndMakeVisible(title_);

    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setRange(0.0, 1.0, 0.01);
    slider_.setValue(initialVal, juce::dontSendNotification);
    slider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 14);
    slider_.setColour(juce::Slider::textBoxTextColourId, inkDark);
    slider_.textFromValueFunction = [](double v) { return juce::String(static_cast<int>(std::round(v * 100.0))) + "%"; };
    slider_.onValueChange = [this]() {
        if (onChange_) onChange_(static_cast<float>(slider_.getValue()));
    };
    addAndMakeVisible(slider_);
}

void LocalKnobCell::setValue(float v, juce::NotificationType n)
{
    slider_.setValue(std::clamp(v, 0.0f, 1.0f), n);
}

void LocalKnobCell::resized()
{
    auto r = getLocalBounds();
    title_.setBounds(r.removeFromTop(13));
    slider_.setBounds(r);
}

ChoiceCell::ChoiceCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title)
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centredLeft);
    title_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    title_.setColour(juce::Label::textColourId, inkMuted);
    addAndMakeVisible(title_);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(paramId))) {
        int id = 1;
        for (const auto& item : choice->choices)
            box_.addItem(item, id++);
    }
    box_.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(box_);

    attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, paramId, box_);
}

void ChoiceCell::resized()
{
    auto r = getLocalBounds();
    if (title_.getText().isNotEmpty())
        title_.setBounds(r.removeFromTop(13));
    box_.setBounds(r.reduced(0, 1));
}

DragWavPill::DragWavPill(XoxicoaSolenProcessor& proc)
    : processor_(proc)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void DragWavPill::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(dragging_ ? terracotta : (hovered_ ? knobBody.brighter(0.10f) : knobBody));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(terracottaHi.withAlpha(0.6f));
    g.drawRoundedRectangle(r, 5.0f, 1.1f);
    g.setColour(bgCream);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText(dragging_ ? "DROPPING..." : "DRAG WAV", getLocalBounds(), juce::Justification::centred, false);
}

void DragWavPill::mouseDown(const juce::MouseEvent&) { dragging_ = false; repaint(); }

void DragWavPill::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_ && e.getDistanceFromDragStart() > 4) {
        dragging_ = true;
        repaint();
        const auto wavFile = processor_.exportCurrentSoundToTempWav();
        if (wavFile.existsAsFile()) {
            juce::DragAndDropContainer::performExternalDragDropOfFiles(
                juce::StringArray{ wavFile.getFullPathName() }, false, this);
        }
        dragging_ = false;
        repaint();
    }
}

void DragWavPill::mouseUp(const juce::MouseEvent&) { dragging_ = false; repaint(); }

// ============================================================================
// XoxicoaSolenEditor
// ============================================================================
XoxicoaSolenEditor::XoxicoaSolenEditor(XoxicoaSolenProcessor& p)
    : AudioProcessorEditor(&p),
      processor_(p),
      dragWavPill_(p),
      qualityMode_(p.getAPVTS(), solen::ParamID::qualityMode, ""),
      genBright_("BRIGHT", 0.55f, [this](float) { pushGenControlsToProcessor(); }),
      genMove_("MOVE", 0.45f, [this](float) { pushGenControlsToProcessor(); }),
      genComplex_("COMPLEX", 0.50f, [this](float) { pushGenControlsToProcessor(); }),
      genWeird_("WEIRD", 0.25f, [this](float) { pushGenControlsToProcessor(); }),
      macro1_(p.getAPVTS(), solen::ParamID::macro1, "MACRO 1"),
      macro2_(p.getAPVTS(), solen::ParamID::macro2, "MACRO 2"),
      macro3_(p.getAPVTS(), solen::ParamID::macro3, "MACRO 3"),
      macro4_(p.getAPVTS(), solen::ParamID::macro4, "MACRO 4"),
      wtDisplay_(p),
      fltDisplay_(p.getAPVTS()),
      scope_(p.getScopeBuffer()),
      oscWtSource_(p.getAPVTS(), solen::ParamID::osc1WtSource, "SOURCE"),
      oscTable_(p.getAPVTS(), solen::ParamID::osc1Table, "TABLE"),
      oscWave_(p.getAPVTS(), solen::ParamID::osc1Wave, "CLASSIC"),
      oscWtPos_(p.getAPVTS(), solen::ParamID::osc1WtPos, "WT POS"),
      oscUnison_(p.getAPVTS(), solen::ParamID::osc1Unison, "UNISON"),
      oscDetune_(p.getAPVTS(), solen::ParamID::osc1Detune, "DETUNE"),
      oscWidth_(p.getAPVTS(), solen::ParamID::osc1Width, "WIDTH"),
      oscLevel_(p.getAPVTS(), solen::ParamID::osc1Level, "OSC LVL"),
      subLevel_(p.getAPVTS(), solen::ParamID::subLevel, "SUB LVL"),
      fltType_(p.getAPVTS(), solen::ParamID::fltType, "FILTER TYPE"),
      fltSplitMode_(p.getAPVTS(), solen::ParamID::fltSplitMode, "CHARACTER"),
      fltCutoff_(p.getAPVTS(), solen::ParamID::fltCutoff, "CUTOFF"),
      fltReso_(p.getAPVTS(), solen::ParamID::fltReso, "RESO"),
      fltDrive_(p.getAPVTS(), solen::ParamID::fltDrive, "DRIVE"),
      fltEnvAmt_(p.getAPVTS(), solen::ParamID::fltEnvAmt, "ENV AMT"),
      env1Attack_(p.getAPVTS(), solen::ParamID::env1Attack, "ATK"),
      env1Decay_(p.getAPVTS(), solen::ParamID::env1Decay, "DEC"),
      env1Sustain_(p.getAPVTS(), solen::ParamID::env1Sustain, "SUS"),
      env1Release_(p.getAPVTS(), solen::ParamID::env1Release, "REL"),
      env2Attack_(p.getAPVTS(), solen::ParamID::env2Attack, "ATK"),
      env2Decay_(p.getAPVTS(), solen::ParamID::env2Decay, "DEC"),
      env2Sustain_(p.getAPVTS(), solen::ParamID::env2Sustain, "SUS"),
      env2Release_(p.getAPVTS(), solen::ParamID::env2Release, "REL"),
      lfoShape_(p.getAPVTS(), solen::ParamID::lfo1Shape, "LFO SHAPE"),
      lfoRate_(p.getAPVTS(), solen::ParamID::lfo1Rate, "RATE"),
      lfoToWt_(p.getAPVTS(), solen::ParamID::lfo1ToWt, "LFO>WT"),
      lfoToCut_(p.getAPVTS(), solen::ParamID::lfo1ToCut, "LFO>CUT"),
      env2ToWt_(p.getAPVTS(), solen::ParamID::env2ToWt, "ENV>WT"),
      punchAmt_(p.getAPVTS(), solen::ParamID::punchAmt, "PUNCH"),
      punchDecay_(p.getAPVTS(), solen::ParamID::punchDecay, "DECAY"),
      voiceMode_(p.getAPVTS(), solen::ParamID::voiceMode, "MODE"),
      glideMs_(p.getAPVTS(), solen::ParamID::glideMs, "GLIDE"),
      bendRange_(p.getAPVTS(), solen::ParamID::pitchBendRange, "BEND"),
      velSens_(p.getAPVTS(), solen::ParamID::velSens, "VEL"),
      masterGain_(p.getAPVTS(), solen::ParamID::masterGain, "GAIN")
{
    setLookAndFeel(&lnf_);

    // Header buttons
    undoBtn_.onClick = [this]() { processor_.undo(); syncFromProcessorState(); };
    redoBtn_.onClick = [this]() { processor_.redo(); syncFromProcessorState(); };
    favBtn_.setClickingTogglesState(true);
    favBtn_.onClick = [this]() { processor_.toggleFavoriteCurrent(); syncFromProcessorState(); };
    saveWavBtn_.onClick = [this]() {
        saveChooser_ = std::make_unique<juce::FileChooser>("Save Solen WAV (48 kHz / 24-bit)",
            juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile("Solen_Sound.wav"), "*.wav");
        saveChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                const auto f = fc.getResult();
                if (f != juce::File{})
                    processor_.exportCurrentSoundToFile(f.withFileExtension(".wav"), 48000.0);
            });
    };

    // Hero GENERATE button
    generateBtn_.setColour(juce::TextButton::buttonColourId, terracotta);
    generateBtn_.setColour(juce::TextButton::textColourOffId, bgCream);
    generateBtn_.onClick = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Generate); };

    mutateBtn_.onClick   = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Mutate); };
    breedBtn_.onClick    = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::Breed); };
    setBBtn_.onClick     = [this]() { processor_.setBreedSlotBFromCurrent(); syncFromProcessorState(); };
    moreLikeBtn_.onClick = [this]() { processor_.requestAsyncAction(XoxicoaSolenProcessor::GenAction::MoreLikeThis); };

    // Type & Mood selectors
    typeLabel_.setText("TYPE", juce::dontSendNotification);
    typeLabel_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    typeLabel_.setColour(juce::Label::textColourId, inkMuted);
    for (int i = 0; i < solen::kNumSoundTypes; ++i)
        typeBox_.addItem(solen::soundTypeName(static_cast<solen::SoundType>(i)), i + 1);
    typeBox_.onChange = [this]() { pushGenControlsToProcessor(); };

    moodLabel_.setText("MOOD", juce::dontSendNotification);
    moodLabel_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    moodLabel_.setColour(juce::Label::textColourId, inkMuted);
    for (int i = 0; i < solen::kNumSoundMoods; ++i)
        moodBox_.addItem(solen::soundMoodName(static_cast<solen::SoundMood>(i)), i + 1);
    moodBox_.onChange = [this]() { pushGenControlsToProcessor(); };

    historyLabel_.setText("HISTORY / FAVS", juce::dontSendNotification);
    historyLabel_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    historyLabel_.setColour(juce::Label::textColourId, inkMuted);
    historyBox_.setTextWhenNothingSelected("Recent & Favorites");
    historyBox_.onChange = [this]() {
        const int sel = historyBox_.getSelectedId() - 1;
        if (sel >= 0 && sel < static_cast<int>(historyEntries_.size())) {
            const auto& e = historyEntries_[static_cast<size_t>(sel)];
            if (e.isFavorite) processor_.recallFavoriteIndex(e.index);
            else              processor_.recallHistoryIndex(e.index);
            syncFromProcessorState();
        }
    };

    for (auto* b : { &lockOscBtn_, &lockFltBtn_, &lockEnvBtn_, &lockModBtn_, &lockPlayBtn_ }) {
        b->setClickingTogglesState(true);
        b->setColour(juce::TextButton::buttonOnColourId, sageActive);
        b->setColour(juce::TextButton::textColourOnId, bgCream);
        b->onClick = [this]() { pushLocksToProcessor(); };
    }

    for (juce::Component* c : std::initializer_list<juce::Component*>{
             &undoBtn_, &redoBtn_, &favBtn_, &dragWavPill_, &saveWavBtn_, &qualityMode_,
             &generateBtn_, &mutateBtn_, &breedBtn_, &setBBtn_, &moreLikeBtn_,
             &typeLabel_, &typeBox_, &moodLabel_, &moodBox_,
             &genBright_, &genMove_, &genComplex_, &genWeird_,
             &historyLabel_, &historyBox_,
             &lockOscBtn_, &lockFltBtn_, &lockEnvBtn_, &lockModBtn_, &lockPlayBtn_,
             &macro1_, &macro2_, &macro3_, &macro4_,
             &wtDisplay_, &fltDisplay_, &scope_,
             &oscWtSource_, &oscTable_, &oscWave_, &oscWtPos_, &oscUnison_, &oscDetune_, &oscWidth_, &oscLevel_, &subLevel_,
             &fltType_, &fltSplitMode_, &fltCutoff_, &fltReso_, &fltDrive_, &fltEnvAmt_,
             &env1Attack_, &env1Decay_, &env1Sustain_, &env1Release_,
             &env2Attack_, &env2Decay_, &env2Sustain_, &env2Release_,
             &lfoShape_, &lfoRate_, &lfoToWt_, &lfoToCut_, &env2ToWt_,
             &punchAmt_, &punchDecay_,
             &voiceMode_, &glideMs_, &bendRange_, &velSens_, &masterGain_ }) {
        addAndMakeVisible(c);
    }

    setResizable(true, true);
    setResizeLimits(880, 620, 1440, 980);
    setSize(1040, 720);

    syncFromProcessorState();
    startTimerHz(15);
}

XoxicoaSolenEditor::~XoxicoaSolenEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void XoxicoaSolenEditor::timerCallback()
{
    const uint64_t rev = processor_.getPatchRevision();
    const bool gen = processor_.isGenerating();
    if (rev != seenRevision_ || gen != seenGenerating_)
        syncFromProcessorState();
}

void XoxicoaSolenEditor::syncFromProcessorState()
{
    seenRevision_ = processor_.getPatchRevision();
    seenGenerating_ = processor_.isGenerating();

    const auto extra = processor_.getExtraState();
    typeBox_.setSelectedId(std::clamp(extra.genControls.type, 0, solen::kNumSoundTypes - 1) + 1, juce::dontSendNotification);
    moodBox_.setSelectedId(std::clamp(extra.genControls.mood, 0, solen::kNumSoundMoods - 1) + 1, juce::dontSendNotification);
    genBright_.setValue(extra.genControls.brightness, juce::dontSendNotification);
    genMove_.setValue(extra.genControls.movement, juce::dontSendNotification);
    genComplex_.setValue(extra.genControls.complexity, juce::dontSendNotification);
    genWeird_.setValue(extra.genControls.weirdness, juce::dontSendNotification);

    lockOscBtn_.setToggleState(extra.locks.osc, juce::dontSendNotification);
    lockFltBtn_.setToggleState(extra.locks.filter, juce::dontSendNotification);
    lockEnvBtn_.setToggleState(extra.locks.env, juce::dontSendNotification);
    lockModBtn_.setToggleState(extra.locks.mod, juce::dontSendNotification);
    lockPlayBtn_.setToggleState(extra.locks.play, juce::dontSendNotification);

    macro1_.setTitle(extra.macros[0].name);
    macro2_.setTitle(extra.macros[1].name);
    macro3_.setTitle(extra.macros[2].name);
    macro4_.setTitle(extra.macros[3].name);

    favBtn_.setToggleState(extra.isFavorite, juce::dontSendNotification);
    favBtn_.setButtonText(extra.isFavorite ? "FAV *" : "FAV");
    undoBtn_.setEnabled(processor_.canUndo());
    redoBtn_.setEnabled(processor_.canRedo());
    generateBtn_.setButtonText(seenGenerating_ ? "SCORING..." : "GENERATE");

    rebuildHistoryBox();
    wtDisplay_.refreshNow();
    fltDisplay_.refreshNow();
    repaint();
}

void XoxicoaSolenEditor::pushGenControlsToProcessor()
{
    solen::GeneratorControls c = processor_.getGeneratorControls();
    c.type = std::max(0, typeBox_.getSelectedId() - 1);
    c.mood = std::max(0, moodBox_.getSelectedId() - 1);
    c.brightness = genBright_.getValue();
    c.movement   = genMove_.getValue();
    c.complexity = genComplex_.getValue();
    c.weirdness  = genWeird_.getValue();
    processor_.setGeneratorControls(c);
}

void XoxicoaSolenEditor::pushLocksToProcessor()
{
    solen::SectionLocks l;
    l.osc    = lockOscBtn_.getToggleState();
    l.filter = lockFltBtn_.getToggleState();
    l.env    = lockEnvBtn_.getToggleState();
    l.mod    = lockModBtn_.getToggleState();
    l.play   = lockPlayBtn_.getToggleState();
    processor_.setSectionLocks(l);
}

void XoxicoaSolenEditor::rebuildHistoryBox()
{
    historyEntries_ = processor_.getHistoryAndFavorites();
    historyBox_.clear(juce::dontSendNotification);
    int id = 1;
    for (const auto& e : historyEntries_)
        historyBox_.addItem(e.label, id++);
}

void XoxicoaSolenEditor::refreshDisplays()
{
    syncFromProcessorState();
    scope_.refreshFromScope();
    wtDisplay_.refreshNow();
    fltDisplay_.refreshNow();
}

void XoxicoaSolenEditor::drawModuleCard(juce::Graphics& g, juce::Rectangle<int> area,
                                        const juce::String& heading, const juce::String& badge) const
{
    const auto f = area.toFloat();
    g.setColour(panelBg);
    g.fillRoundedRectangle(f, 8.0f);
    g.setColour(panelBorder);
    g.drawRoundedRectangle(f.reduced(0.5f), 8.0f, 1.1f);

    auto header = area.reduced(10, 5).removeFromTop(14);
    g.setColour(terracotta);
    g.fillRoundedRectangle(static_cast<float>(header.getX()), static_cast<float>(header.getY() + 2), 3.0f, 10.0f, 1.5f);
    g.setColour(inkDark);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText(heading, header.withTrimmedLeft(8), juce::Justification::centredLeft, false);

    if (badge.isNotEmpty()) {
        g.setColour(inkMuted);
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::plain)));
        g.drawText(badge, header, juce::Justification::centredRight, false);
    }
}

void XoxicoaSolenEditor::paint(juce::Graphics& g)
{
    g.fillAll(bgCream);

    // Top Header Bar
    auto header = getLocalBounds().reduced(12, 8).removeFromTop(34);
    g.setColour(inkDark);
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText("XOXICOA SOLEN", header.removeFromLeft(185), juce::Justification::centredLeft, false);

    g.setColour(terracotta);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText("v0.3.0  |  GENERATE", header.removeFromLeft(130), juce::Justification::centredLeft, false);

    // Status pill in center of header
    auto statusArea = header.withTrimmedRight(400).reduced(4, 5);
    if (statusArea.getWidth() > 90) {
        g.setColour(panelBg);
        g.fillRoundedRectangle(statusArea.toFloat(), 5.0f);
        g.setColour(panelBorder);
        g.drawRoundedRectangle(statusArea.toFloat().reduced(0.5f), 5.0f, 1.0f);
        g.setColour(inkDark);
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::plain)));
        g.drawText(processor_.getStatusText(), statusArea.reduced(8, 0), juce::Justification::centredLeft, true);
    }

    // Module Cards
    drawModuleCard(g, genCard_,   "GENERATE ENGINE", "OFFLINE SCORED  |  LOCKS:");
    drawModuleCard(g, macroCard_, "NAMED MACROS",    "PER-SOUND");
    drawModuleCard(g, oscCard_,   "OSC 1 + SUB",     "BAND-LIMITED WAVETABLE");
    drawModuleCard(g, fltCard_,   "FILTER",          "SPLIT-FOLD & ANALOG");
    drawModuleCard(g, env1Card_,  "AMP ENV");
    drawModuleCard(g, env2Card_,  "FILTER ENV");
    drawModuleCard(g, modCard_,   "MOD (LFO & WT)");
    drawModuleCard(g, punchCard_, "808 PUNCH");
    drawModuleCard(g, playCard_,  "PLAY & OUT");
}

void XoxicoaSolenEditor::resized()
{
    auto area = getLocalBounds().reduced(12, 8);

    // 1. Header Bar (34 px)
    auto header = area.removeFromTop(34);
    auto rightHdr = header.removeFromRight(396);
    qualityMode_.setBounds(rightHdr.removeFromRight(110).reduced(2, 4));
    saveWavBtn_.setBounds(rightHdr.removeFromRight(72).reduced(2, 4));
    dragWavPill_.setBounds(rightHdr.removeFromRight(74).reduced(2, 4));
    favBtn_.setBounds(rightHdr.removeFromRight(46).reduced(2, 4));
    redoBtn_.setBounds(rightHdr.removeFromRight(46).reduced(2, 4));
    undoBtn_.setBounds(rightHdr.removeFromRight(46).reduced(2, 4));

    area.removeFromTop(6);

    // 2. Generate Hero Card (106 px)
    genCard_ = area.removeFromTop(106);
    {
        auto inner = genCard_.reduced(10, 6);
        inner.removeFromTop(16);

        // Big GENERATE button
        generateBtn_.setBounds(inner.removeFromLeft(138).reduced(0, 2));
        inner.removeFromLeft(8);

        // 2x2 action grid: MUTATE, BREED / SET B, MORE LIKE THIS
        auto actCol = inner.removeFromLeft(166);
        auto actTop = actCol.removeFromTop(actCol.getHeight() / 2);
        mutateBtn_.setBounds(actTop.removeFromLeft(80).reduced(2));
        breedBtn_.setBounds(actTop.reduced(2));
        setBBtn_.setBounds(actCol.removeFromLeft(56).reduced(2));
        moreLikeBtn_.setBounds(actCol.reduced(2));
        inner.removeFromLeft(8);

        // Type + Mood dropdowns stacked cleanly
        auto selCol = inner.removeFromLeft(118);
        auto typeRow = selCol.removeFromTop(selCol.getHeight() / 2);
        typeLabel_.setBounds(typeRow.removeFromTop(12));
        typeBox_.setBounds(typeRow.reduced(0, 1));
        moodLabel_.setBounds(selCol.removeFromTop(12));
        moodBox_.setBounds(selCol.reduced(0, 1));
        inner.removeFromLeft(6);

        // 4 Generator knobs (BRIGHT, MOVE, COMPLEX, WEIRD)
        auto knobsCol = inner.removeFromLeft(264);
        const int kw = knobsCol.getWidth() / 4;
        genBright_.setBounds(knobsCol.removeFromLeft(kw).reduced(2, 0));
        genMove_.setBounds(knobsCol.removeFromLeft(kw).reduced(2, 0));
        genComplex_.setBounds(knobsCol.removeFromLeft(kw).reduced(2, 0));
        genWeird_.setBounds(knobsCol.reduced(2, 0));
        inner.removeFromLeft(8);

        // Right: History/Favs box on top, 5 Section Locks on bottom
        auto histTop = inner.removeFromTop(38);
        historyLabel_.setBounds(histTop.removeFromTop(12));
        historyBox_.setBounds(histTop.reduced(0, 1));
        inner.removeFromTop(4);
        auto lockRow = inner;
        const int lw = lockRow.getWidth() / 5;
        lockOscBtn_.setBounds(lockRow.removeFromLeft(lw).reduced(2, 4));
        lockFltBtn_.setBounds(lockRow.removeFromLeft(lw).reduced(2, 4));
        lockEnvBtn_.setBounds(lockRow.removeFromLeft(lw).reduced(2, 4));
        lockModBtn_.setBounds(lockRow.removeFromLeft(lw).reduced(2, 4));
        lockPlayBtn_.setBounds(lockRow.reduced(2, 4));
    }

    area.removeFromTop(8);

    // 3. Macros + 3 Live Displays Row (104 px)
    auto midRow = area.removeFromTop(104);
    macroCard_ = midRow.removeFromLeft(316);
    {
        auto inner = macroCard_.reduced(8, 6);
        inner.removeFromTop(15);
        const int mw = inner.getWidth() / 4;
        macro1_.setBounds(inner.removeFromLeft(mw).reduced(2, 0));
        macro2_.setBounds(inner.removeFromLeft(mw).reduced(2, 0));
        macro3_.setBounds(inner.removeFromLeft(mw).reduced(2, 0));
        macro4_.setBounds(inner.reduced(2, 0));
    }
    midRow.removeFromLeft(8);
    const int dispW = (midRow.getWidth() - 16) / 3;
    wtDisplay_.setBounds(midRow.removeFromLeft(dispW));
    midRow.removeFromLeft(8);
    fltDisplay_.setBounds(midRow.removeFromLeft(dispW));
    midRow.removeFromLeft(8);
    scope_.setBounds(midRow);

    area.removeFromTop(8);

    // 4. Row 1 Modules (OSC 1 + SUB | FILTER)
    const int rowGap = 8;
    const int rowH = (area.getHeight() - rowGap) / 2;

    auto row1 = area.removeFromTop(rowH);
    oscCard_ = row1.removeFromLeft(static_cast<int>(row1.getWidth() * 0.56f));
    row1.removeFromLeft(8);
    fltCard_ = row1;

    // OSC 1 + SUB layout
    {
        auto inner = oscCard_.reduced(10, 6);
        inner.removeFromTop(18);
        auto topBar = inner.removeFromTop(38);
        const int cw = (topBar.getWidth() - 12) / 3;
        oscWtSource_.setBounds(topBar.removeFromLeft(cw));
        topBar.removeFromLeft(6);
        oscTable_.setBounds(topBar.removeFromLeft(cw));
        topBar.removeFromLeft(6);
        oscWave_.setBounds(topBar);

        inner.removeFromTop(6);
        const int kw = inner.getWidth() / 6;
        oscWtPos_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        oscUnison_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        oscDetune_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        oscWidth_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        oscLevel_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        subLevel_.setBounds(inner.reduced(2, 0));
    }

    // FILTER layout
    {
        auto inner = fltCard_.reduced(10, 6);
        inner.removeFromTop(18);
        auto topBar = inner.removeFromTop(38);
        const int half = (topBar.getWidth() - 8) / 2;
        fltType_.setBounds(topBar.removeFromLeft(half));
        topBar.removeFromLeft(8);
        fltSplitMode_.setBounds(topBar);

        inner.removeFromTop(6);
        const int kw = inner.getWidth() / 4;
        fltCutoff_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        fltReso_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        fltDrive_.setBounds(inner.removeFromLeft(kw).reduced(2, 0));
        fltEnvAmt_.setBounds(inner.reduced(2, 0));
    }

    area.removeFromTop(rowGap);

    // 5. Row 2 Modules (AMP ENV | FILTER ENV | MOD | 808 PUNCH | PLAY & OUT)
    auto row2 = area;
    const int totalW = row2.getWidth() - 32; // four 8px gaps
    env1Card_  = row2.removeFromLeft(static_cast<int>(totalW * 0.20f));
    row2.removeFromLeft(8);
    env2Card_  = row2.removeFromLeft(static_cast<int>(totalW * 0.20f));
    row2.removeFromLeft(8);
    modCard_   = row2.removeFromLeft(static_cast<int>(totalW * 0.25f));
    row2.removeFromLeft(8);
    punchCard_ = row2.removeFromLeft(static_cast<int>(totalW * 0.12f));
    row2.removeFromLeft(8);
    playCard_  = row2;

    auto layout2x2 = [](juce::Rectangle<int> card, KnobCell& a, KnobCell& b, KnobCell& c, KnobCell& d) {
        auto inner = card.reduced(6, 6);
        inner.removeFromTop(16);
        auto top = inner.removeFromTop(inner.getHeight() / 2);
        a.setBounds(top.removeFromLeft(top.getWidth() / 2).reduced(2, 0));
        b.setBounds(top.reduced(2, 0));
        c.setBounds(inner.removeFromLeft(inner.getWidth() / 2).reduced(2, 0));
        d.setBounds(inner.reduced(2, 0));
    };

    layout2x2(env1Card_, env1Attack_, env1Decay_, env1Sustain_, env1Release_);
    layout2x2(env2Card_, env2Attack_, env2Decay_, env2Sustain_, env2Release_);

    // MOD card (LFO Shape on top, 4 knobs in 2x2 or 4-across below)
    {
        auto inner = modCard_.reduced(8, 6);
        inner.removeFromTop(16);
        lfoShape_.setBounds(inner.removeFromTop(36));
        inner.removeFromTop(4);
        const int kw = inner.getWidth() / 4;
        lfoRate_.setBounds(inner.removeFromLeft(kw).reduced(1, 0));
        lfoToWt_.setBounds(inner.removeFromLeft(kw).reduced(1, 0));
        lfoToCut_.setBounds(inner.removeFromLeft(kw).reduced(1, 0));
        env2ToWt_.setBounds(inner.reduced(1, 0));
    }

    // 808 PUNCH card
    {
        auto inner = punchCard_.reduced(6, 6);
        inner.removeFromTop(16);
        const int h = inner.getHeight() / 2;
        punchAmt_.setBounds(inner.removeFromTop(h).reduced(2, 0));
        punchDecay_.setBounds(inner.reduced(2, 0));
    }

    // PLAY & OUT card
    {
        auto inner = playCard_.reduced(8, 6);
        inner.removeFromTop(16);
        voiceMode_.setBounds(inner.removeFromTop(36));
        inner.removeFromTop(4);
        const int kw = inner.getWidth() / 4;
        glideMs_.setBounds(inner.removeFromLeft(kw).reduced(1, 0));
        bendRange_.setBounds(inner.removeFromLeft(kw).reduced(1, 0));
        velSens_.setBounds(inner.removeFromLeft(kw).reduced(1, 0));
        masterGain_.setBounds(inner.reduced(1, 0));
    }
}
