#include "PluginEditor.h"

LiveScopeComponent::LiveScopeComponent(const solen::ScopeBuffer& buf)
    : scope_(buf)
{
    samples_.fill(0.0f);
    startTimerHz(30);
}

void LiveScopeComponent::refreshFromScope()
{
    scope_.copyLatest(samples_.data(), samples_.size());
    repaint();
}

void LiveScopeComponent::timerCallback()
{
    refreshFromScope();
}

void LiveScopeComponent::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(solen::Palette::scopeBg);
    g.fillRoundedRectangle(r, 8.0f);

    // Subtle center & quarter gridlines
    g.setColour(solen::Palette::scopeGrid);
    const float midY = r.getCentreY();
    g.drawHorizontalLine(static_cast<int>(midY), r.getX() + 6.0f, r.getRight() - 6.0f);
    g.drawVerticalLine(static_cast<int>(r.getCentreX()), r.getY() + 6.0f, r.getBottom() - 6.0f);

    // Trigger on first rising zero-crossing for a steady waveform view
    size_t startIdx = 0;
    for (size_t i = 1; i < samples_.size() / 2; ++i) {
        if (samples_[i - 1] <= 0.0f && samples_[i] > 0.0f) {
            startIdx = i;
            break;
        }
    }

    const size_t drawCount = samples_.size() / 2;
    const float padX = 8.0f;
    const float w = std::max(1.0f, r.getWidth() - padX * 2.0f);
    const float amp = (r.getHeight() * 0.42f);

    juce::Path p;
    for (size_t i = 0; i < drawCount; ++i) {
        const float x = r.getX() + padX + (static_cast<float>(i) / static_cast<float>(drawCount - 1)) * w;
        const float s = juce::jlimit(-1.0f, 1.0f, samples_[startIdx + i]);
        const float y = midY - s * amp;
        if (i == 0) p.startNewSubPath(x, y);
        else p.lineTo(x, y);
    }

    g.setColour(solen::Palette::terracottaHi);
    g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(solen::Palette::panelBorder.withAlpha(0.5f));
    g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);
}

KnobCell::KnobCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title)
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centred);
    title_.setColour(juce::Label::textColourId, solen::Palette::inkDark);
    title_.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    addAndMakeVisible(title_);

    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 18);
    slider_.setColour(juce::Slider::textBoxTextColourId, solen::Palette::inkDark);
    slider_.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider_.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider_.setDoubleClickReturnValue(true, 0.0);
    addAndMakeVisible(slider_);

    attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider_);
}

void KnobCell::resized()
{
    auto b = getLocalBounds();
    title_.setBounds(b.removeFromTop(18));
    slider_.setBounds(b);
}

ChoiceCell::ChoiceCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title)
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centred);
    title_.setColour(juce::Label::textColourId, solen::Palette::inkDark);
    title_.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    addAndMakeVisible(title_);

    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(paramId))) {
        box_.addItemList(p->choices, 1);
    }
    box_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(box_);

    attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, paramId, box_);
}

void ChoiceCell::resized()
{
    auto b = getLocalBounds();
    title_.setBounds(b.removeFromTop(18));
    box_.setBounds(b.reduced(6, std::max(4, (b.getHeight() - 32) / 2)));
}

XoxicoaSolenEditor::XoxicoaSolenEditor(XoxicoaSolenProcessor& p)
    : AudioProcessorEditor(&p),
      processor_(p),
      scope_(p.getScopeBuffer()),
      oscWave_(p.getAPVTS(), solen::ParamID::osc1Wave, "WAVE"),
      oscDetune_(p.getAPVTS(), solen::ParamID::osc1Detune, "DETUNE"),
      oscLevel_(p.getAPVTS(), solen::ParamID::osc1Level, "LEVEL"),
      subLevel_(p.getAPVTS(), solen::ParamID::subLevel, "SUB"),
      fltCutoff_(p.getAPVTS(), solen::ParamID::fltCutoff, "CUTOFF"),
      fltReso_(p.getAPVTS(), solen::ParamID::fltReso, "RESO"),
      fltEnvAmt_(p.getAPVTS(), solen::ParamID::fltEnvAmt, "ENV AMT"),
      envAttack_(p.getAPVTS(), solen::ParamID::env1Attack, "ATTACK"),
      envDecay_(p.getAPVTS(), solen::ParamID::env1Decay, "DECAY"),
      envSustain_(p.getAPVTS(), solen::ParamID::env1Sustain, "SUSTAIN"),
      envRelease_(p.getAPVTS(), solen::ParamID::env1Release, "RELEASE"),
      voiceMode_(p.getAPVTS(), solen::ParamID::voiceMode, "MODE"),
      glideMs_(p.getAPVTS(), solen::ParamID::glideMs, "GLIDE"),
      bendRange_(p.getAPVTS(), solen::ParamID::pitchBendRange, "BEND ST"),
      velSens_(p.getAPVTS(), solen::ParamID::velSens, "VEL SENS"),
      masterGain_(p.getAPVTS(), solen::ParamID::masterGain, "MASTER")
{
    setLookAndFeel(&lnf_);

    addAndMakeVisible(scope_);
    for (auto* c : std::initializer_list<juce::Component*>{
             &oscWave_, &oscDetune_, &oscLevel_, &subLevel_,
             &fltCutoff_, &fltReso_, &fltEnvAmt_,
             &envAttack_, &envDecay_, &envSustain_, &envRelease_,
             &voiceMode_, &glideMs_, &bendRange_, &velSens_, &masterGain_ }) {
        addAndMakeVisible(c);
    }

    setResizable(true, true);
    setResizeLimits(720, 440, 1440, 900);
    setSize(880, 540);
}

XoxicoaSolenEditor::~XoxicoaSolenEditor()
{
    setLookAndFeel(nullptr);
}

void XoxicoaSolenEditor::drawModuleCard(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& heading) const
{
    const auto r = area.toFloat();
    g.setColour(solen::Palette::panelBg);
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(solen::Palette::panelBorder);
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);

    // Terracotta accent dot + uppercase module heading
    g.setColour(solen::Palette::terracotta);
    g.fillEllipse(r.getX() + 14.0f, r.getY() + 14.0f, 6.0f, 6.0f);

    g.setColour(solen::Palette::inkDark);
    g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText(heading, area.getX() + 26, area.getY() + 9, area.getWidth() - 36, 18, juce::Justification::centredLeft);

    g.setColour(solen::Palette::panelBorder.withAlpha(0.7f));
    g.drawHorizontalLine(area.getY() + 32, r.getX() + 12.0f, r.getRight() - 12.0f);
}

void XoxicoaSolenEditor::paint(juce::Graphics& g)
{
    g.fillAll(solen::Palette::bgCream);

    // Header brand block
    auto header = getLocalBounds().reduced(18, 14).removeFromTop(68);
    g.setColour(solen::Palette::inkDark);
    g.setFont(juce::FontOptions(26.0f, juce::Font::bold));
    g.drawText("SOLEN", header.getX(), header.getY() + 4, 160, 32, juce::Justification::centredLeft);

    g.setColour(solen::Palette::terracotta);
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.drawText("XOXICOA  |  v0.1.0", header.getX(), header.getY() + 38, 180, 18, juce::Justification::centredLeft);

    drawModuleCard(g, oscCard_, "OSC 1  +  SUB");
    drawModuleCard(g, fltCard_, "FILTER  24dB");
    drawModuleCard(g, envCard_, "AMP ENVELOPE");
    drawModuleCard(g, playCard_, "PLAY  &  OUTPUT");
}

void XoxicoaSolenEditor::resized()
{
    auto area = getLocalBounds().reduced(18, 14);
    auto header = area.removeFromTop(68);
    header.removeFromLeft(190);
    scope_.setBounds(header.reduced(0, 4));

    area.removeFromTop(14);
    const int gap = 14;
    const int topH = (area.getHeight() - gap) / 2;
    auto topRow = area.removeFromTop(topH);
    area.removeFromTop(gap);
    auto botRow = area;

    // Top row: OSC 1 (57%) + FILTER (43%)
    const int oscW = static_cast<int>(topRow.getWidth() * 0.56f);
    oscCard_ = topRow.removeFromLeft(oscW);
    topRow.removeFromLeft(gap);
    fltCard_ = topRow;

    // Bottom row: AMP ENV (46%) + PLAY & OUT (54%)
    const int envW = static_cast<int>(botRow.getWidth() * 0.45f);
    envCard_ = botRow.removeFromLeft(envW);
    botRow.removeFromLeft(gap);
    playCard_ = botRow;

    auto layoutRow = [](juce::Rectangle<int> card, std::initializer_list<juce::Component*> items) {
        auto inner = card.reduced(10, 10);
        inner.removeFromTop(28);
        const int n = static_cast<int>(items.size());
        const int cellW = inner.getWidth() / std::max(1, n);
        int idx = 0;
        for (auto* c : items) {
            c->setBounds(inner.getX() + idx * cellW, inner.getY(), cellW, inner.getHeight());
            ++idx;
        }
    };

    layoutRow(oscCard_,  { &oscWave_, &oscDetune_, &oscLevel_, &subLevel_ });
    layoutRow(fltCard_,  { &fltCutoff_, &fltReso_, &fltEnvAmt_ });
    layoutRow(envCard_,  { &envAttack_, &envDecay_, &envSustain_, &envRelease_ });
    layoutRow(playCard_, { &voiceMode_, &glideMs_, &bendRange_, &velSens_, &masterGain_ });
}
