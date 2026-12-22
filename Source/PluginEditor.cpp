#include "PluginEditor.h"
#include "dsp/WavetableBank.h"
#include "dsp/SolenFilters.h"
#include <cmath>

// --- LiveScopeComponent ---
LiveScopeComponent::LiveScopeComponent(const solen::ScopeBuffer& buf) : scope_(buf)
{
    startTimerHz(30);
}

void LiveScopeComponent::refreshFromScope()
{
    scope_.copyLatest(samples_.data(), static_cast<int>(samples_.size()));
    repaint();
}

void LiveScopeComponent::timerCallback()
{
    refreshFromScope();
}

void LiveScopeComponent::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(solen::Palette::scopeBg);
    g.fillRoundedRectangle(r, 6.0f);

    g.setColour(solen::Palette::scopeGrid);
    const float midY = r.getCentreY();
    g.drawHorizontalLine(static_cast<int>(midY), r.getX() + 6.0f, r.getRight() - 6.0f);
    g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);

    int startIdx = 0;
    for (int i = 1; i < 256; ++i) {
        if (samples_[static_cast<size_t>(i - 1)] <= 0.0f && samples_[static_cast<size_t>(i)] > 0.0f) {
            startIdx = i;
            break;
        }
    }

    juce::Path wave;
    const int drawPoints = 256;
    const float x0 = r.getX() + 8.0f;
    const float w = std::max(1.0f, r.getWidth() - 16.0f);
    const float amp = (r.getHeight() * 0.42f);

    for (int i = 0; i < drawPoints; ++i) {
        const float x = x0 + (static_cast<float>(i) / static_cast<float>(drawPoints - 1)) * w;
        const float s = std::clamp(samples_[static_cast<size_t>(startIdx + i)], -1.0f, 1.0f);
        const float y = midY - s * amp;
        if (i == 0) wave.startNewSubPath(x, y);
        else wave.lineTo(x, y);
    }

    g.setColour(solen::Palette::terracottaHi);
    g.strokePath(wave, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(solen::Palette::bgCream.withAlpha(0.45f));
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawText("OUT SCOPE", r.reduced(8.0f, 3.0f).toNearestInt(), juce::Justification::topRight);
}

// --- WavetableDisplayComponent ---
WavetableDisplayComponent::WavetableDisplayComponent(juce::AudioProcessorValueTreeState& apvts)
    : apvts_(apvts)
{
    pTable_ = apvts_.getRawParameterValue(solen::ParamID::osc1Table);
    pWave_  = apvts_.getRawParameterValue(solen::ParamID::osc1Wave);
    pWtPos_ = apvts_.getRawParameterValue(solen::ParamID::osc1WtPos);
    refreshNow();
    startTimerHz(25);
}

void WavetableDisplayComponent::refreshNow()
{
    const int t = static_cast<int>(std::round(pTable_->load(std::memory_order_relaxed)));
    const int w = static_cast<int>(std::round(pWave_->load(std::memory_order_relaxed)));
    const float p = pWtPos_->load(std::memory_order_relaxed);
    if (t != lastTable_ || w != lastWave_ || std::abs(p - lastPos_) > 0.0005f) {
        lastTable_ = t;
        lastWave_ = w;
        lastPos_ = p;
        solen::WavetableBank::instance().fillDisplayWaveform(t, w, p, wave_.data(), static_cast<int>(wave_.size()));
        repaint();
    }
}

void WavetableDisplayComponent::timerCallback()
{
    refreshNow();
}

void WavetableDisplayComponent::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(solen::Palette::scopeBg);
    g.fillRoundedRectangle(r, 6.0f);

    g.setColour(solen::Palette::scopeGrid);
    const float midY = r.getCentreY();
    g.drawHorizontalLine(static_cast<int>(midY), r.getX() + 6.0f, r.getRight() - 6.0f);
    for (int i = 1; i < 4; ++i) {
        const float gx = r.getX() + r.getWidth() * (static_cast<float>(i) * 0.25f);
        g.drawVerticalLine(static_cast<int>(gx), r.getY() + 6.0f, r.getBottom() - 6.0f);
    }
    g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);

    const float x0 = r.getX() + 8.0f;
    const float w = std::max(1.0f, r.getWidth() - 16.0f);
    const float amp = r.getHeight() * 0.38f;

    juce::Path fillPath;
    juce::Path strokePath;
    const int n = static_cast<int>(wave_.size());
    for (int i = 0; i < n; ++i) {
        const float x = x0 + (static_cast<float>(i) / static_cast<float>(n - 1)) * w;
        const float y = midY - std::clamp(wave_[static_cast<size_t>(i)], -1.1f, 1.1f) * amp;
        if (i == 0) {
            strokePath.startNewSubPath(x, y);
            fillPath.startNewSubPath(x, midY);
            fillPath.lineTo(x, y);
        } else {
            strokePath.lineTo(x, y);
            fillPath.lineTo(x, y);
        }
    }
    fillPath.lineTo(x0 + w, midY);
    fillPath.closeSubPath();

    g.setColour(solen::Palette::terracotta.withAlpha(0.18f));
    g.fillPath(fillPath);

    g.setColour(solen::Palette::bgCream.withAlpha(0.92f));
    g.strokePath(strokePath, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(solen::Palette::terracottaHi);
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawText("WAVETABLE  " + juce::String(static_cast<int>(std::round(lastPos_ * 100.0f))) + "%",
               r.reduced(8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);
}

// --- FilterDisplayComponent ---
FilterDisplayComponent::FilterDisplayComponent(juce::AudioProcessorValueTreeState& apvts)
    : apvts_(apvts)
{
    pType_  = apvts_.getRawParameterValue(solen::ParamID::fltType);
    pSplit_ = apvts_.getRawParameterValue(solen::ParamID::fltSplitMode);
    pCut_   = apvts_.getRawParameterValue(solen::ParamID::fltCutoff);
    pReso_  = apvts_.getRawParameterValue(solen::ParamID::fltReso);
    pDrive_ = apvts_.getRawParameterValue(solen::ParamID::fltDrive);
    refreshNow();
    startTimerHz(25);
}

void FilterDisplayComponent::refreshNow()
{
    const int t = static_cast<int>(std::round(pType_->load(std::memory_order_relaxed)));
    const int s = static_cast<int>(std::round(pSplit_->load(std::memory_order_relaxed)));
    const float c = pCut_->load(std::memory_order_relaxed);
    const float r = pReso_->load(std::memory_order_relaxed);
    const float d = pDrive_->load(std::memory_order_relaxed);
    if (t != type_ || s != split_ || std::abs(c - cutoff_) > 0.5f || std::abs(r - reso_) > 0.001f || std::abs(d - drive_) > 0.001f) {
        type_ = t; split_ = s; cutoff_ = c; reso_ = r; drive_ = d;
        repaint();
    }
}

void FilterDisplayComponent::timerCallback()
{
    refreshNow();
}

void FilterDisplayComponent::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(solen::Palette::scopeBg);
    g.fillRoundedRectangle(r, 6.0f);

    const float x0 = r.getX() + 8.0f;
    const float w = std::max(1.0f, r.getWidth() - 16.0f);
    const float yTop = r.getY() + 10.0f;
    const float h = std::max(1.0f, r.getHeight() - 18.0f);

    auto freqToX = [&](float hz) {
        const float norm = std::log(std::clamp(hz, 20.0f, 20000.0f) / 20.0f) / std::log(1000.0f);
        return x0 + norm * w;
    };
    auto dbToY = [&](float db) {
        // +18 dB at top, -36 dB at bottom
        const float norm = (18.0f - std::clamp(db, -36.0f, 18.0f)) / 54.0f;
        return yTop + norm * h;
    };

    // Grid lines (100 Hz, 1 kHz, 10 kHz and 0 dB)
    g.setColour(solen::Palette::scopeGrid);
    g.drawHorizontalLine(static_cast<int>(dbToY(0.0f)), x0, x0 + w);
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        g.drawVerticalLine(static_cast<int>(freqToX(f)), r.getY() + 6.0f, r.getBottom() - 6.0f);
    g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);

    const auto fType = static_cast<solen::FilterType>(std::clamp(type_, 0, 4));
    const auto sMode = static_cast<solen::SplitMode>(std::clamp(split_, 0, 2));
    const float cutX = freqToX(cutoff_);

    // Highlight Split-Fold upper active zone above cutoff
    if (fType == solen::FilterType::SplitFold) {
        g.setColour(solen::Palette::terracotta.withAlpha(0.11f + drive_ * 0.12f));
        g.fillRect(juce::Rectangle<float>(cutX, r.getY() + 2.0f, (x0 + w) - cutX, r.getHeight() - 4.0f));
    }

    // Cutoff vertical marker
    g.setColour(solen::Palette::terracotta.withAlpha(0.55f));
    g.drawVerticalLine(static_cast<int>(cutX), r.getY() + 4.0f, r.getBottom() - 4.0f);

    // Response curve
    juce::Path curve;
    const int pts = 160;
    for (int i = 0; i < pts; ++i) {
        const float norm = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float hz = 20.0f * std::pow(1000.0f, norm);
        const float db = solen::SolenFilterChannel::computeDisplayDb(fType, sMode, cutoff_, reso_, drive_, hz);
        const float x = x0 + norm * w;
        const float y = dbToY(db);
        if (i == 0) curve.startNewSubPath(x, y);
        else curve.lineTo(x, y);
    }

    g.setColour(fType == solen::FilterType::SplitFold ? solen::Palette::terracottaHi : solen::Palette::bgCream.withAlpha(0.92f));
    g.strokePath(curve, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Badge label
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.setColour(solen::Palette::bgCream.withAlpha(0.75f));
    const juce::String modeLabel = (fType == solen::FilterType::SplitFold)
        ? (split_ == 0 ? "SPLIT-FOLD  |  CLEAN SUB  /  WAVEFOLD"
         : split_ == 1 ? "SPLIT-FOLD  |  CLEAN SUB  /  TUBE CLIP"
                       : "SPLIT-FOLD  |  CLEAN SUB  /  AIR SMEAR")
        : (type_ == 0 ? "LADDER 24dB" : type_ == 1 ? "SVF LP 12dB" : type_ == 2 ? "SVF BP 12dB" : "SVF HP 12dB");
    g.drawText(modeLabel, r.reduced(8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);
}

// --- KnobCell ---
KnobCell::KnobCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title)
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centred);
    title_.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, solen::Palette::inkMuted);
    addAndMakeVisible(title_);

    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 16);
    slider_.setColour(juce::Slider::textBoxTextColourId, solen::Palette::inkDark);
    slider_.setColour(juce::Slider::textBoxBackgroundColourId, solen::Palette::bgCream);
    slider_.setColour(juce::Slider::textBoxOutlineColourId, solen::Palette::panelBorder);
    slider_.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible(slider_);

    attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider_);
}

void KnobCell::resized()
{
    auto b = getLocalBounds();
    title_.setBounds(b.removeFromTop(16));
    slider_.setBounds(b.reduced(1));
}

// --- ChoiceCell ---
ChoiceCell::ChoiceCell(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& title)
{
    title_.setText(title, juce::dontSendNotification);
    title_.setJustificationType(juce::Justification::centredLeft);
    title_.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, solen::Palette::inkMuted);
    addAndMakeVisible(title_);

    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(paramId))) {
        box_.addItemList(p->choices, 1);
    }
    addAndMakeVisible(box_);
    attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, paramId, box_);
}

void ChoiceCell::resized()
{
    auto b = getLocalBounds().reduced(2, 0);
    title_.setBounds(b.removeFromTop(14));
    box_.setBounds(b.removeFromTop(26));
}

// --- XoxicoaSolenEditor ---
XoxicoaSolenEditor::XoxicoaSolenEditor(XoxicoaSolenProcessor& p)
    : AudioProcessorEditor(&p),
      processor_(p),
      scope_(p.getScopeBuffer()),
      wtDisplay_(p.getAPVTS()),
      fltDisplay_(p.getAPVTS()),
      qualityMode_(p.getAPVTS(), solen::ParamID::qualityMode, "ENGINE"),
      oscTable_(p.getAPVTS(), solen::ParamID::osc1Table, "WAVETABLE"),
      oscWave_(p.getAPVTS(), solen::ParamID::osc1Wave, "BASE / TINT"),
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
      env1Attack_(p.getAPVTS(), solen::ParamID::env1Attack, "ATTACK"),
      env1Decay_(p.getAPVTS(), solen::ParamID::env1Decay, "DECAY"),
      env1Sustain_(p.getAPVTS(), solen::ParamID::env1Sustain, "SUSTAIN"),
      env1Release_(p.getAPVTS(), solen::ParamID::env1Release, "RELEASE"),
      env2Attack_(p.getAPVTS(), solen::ParamID::env2Attack, "ATTACK"),
      env2Decay_(p.getAPVTS(), solen::ParamID::env2Decay, "DECAY"),
      env2Sustain_(p.getAPVTS(), solen::ParamID::env2Sustain, "SUSTAIN"),
      env2Release_(p.getAPVTS(), solen::ParamID::env2Release, "RELEASE"),
      punchAmt_(p.getAPVTS(), solen::ParamID::punchAmt, "PITCH DROP"),
      punchDecay_(p.getAPVTS(), solen::ParamID::punchDecay, "DECAY"),
      voiceMode_(p.getAPVTS(), solen::ParamID::voiceMode, "MODE"),
      glideMs_(p.getAPVTS(), solen::ParamID::glideMs, "GLIDE"),
      bendRange_(p.getAPVTS(), solen::ParamID::pitchBendRange, "BEND"),
      velSens_(p.getAPVTS(), solen::ParamID::velSens, "VEL"),
      masterGain_(p.getAPVTS(), solen::ParamID::masterGain, "MASTER")
{
    setLookAndFeel(&lnf_);

    for (auto* c : std::initializer_list<juce::Component*>{
             &scope_, &wtDisplay_, &fltDisplay_, &qualityMode_,
             &oscTable_, &oscWave_, &oscWtPos_, &oscUnison_, &oscDetune_, &oscWidth_, &oscLevel_, &subLevel_,
             &fltType_, &fltSplitMode_, &fltCutoff_, &fltReso_, &fltDrive_, &fltEnvAmt_,
             &env1Attack_, &env1Decay_, &env1Sustain_, &env1Release_,
             &env2Attack_, &env2Decay_, &env2Sustain_, &env2Release_,
             &punchAmt_, &punchDecay_,
             &voiceMode_, &glideMs_, &bendRange_, &velSens_, &masterGain_ }) {
        addAndMakeVisible(c);
    }

    setResizable(true, true);
    setResizeLimits(780, 540, 1440, 960);
    setSize(960, 660);
}

XoxicoaSolenEditor::~XoxicoaSolenEditor()
{
    setLookAndFeel(nullptr);
}

void XoxicoaSolenEditor::refreshDisplays()
{
    scope_.refreshFromScope();
    wtDisplay_.refreshNow();
    fltDisplay_.refreshNow();
}

void XoxicoaSolenEditor::drawModuleCard(juce::Graphics& g, juce::Rectangle<int> area,
                                        const juce::String& heading, const juce::String& badge) const
{
    const auto f = area.toFloat();
    g.setColour(solen::Palette::panelBg);
    g.fillRoundedRectangle(f, 9.0f);
    g.setColour(solen::Palette::panelBorder);
    g.drawRoundedRectangle(f.reduced(0.5f), 9.0f, 1.0f);

    auto header = area.reduced(12, 8).removeFromTop(18);
    g.setColour(solen::Palette::terracotta);
    g.fillRoundedRectangle(static_cast<float>(header.getX()), static_cast<float>(header.getY() + 3), 3.0f, 12.0f, 1.5f);

    g.setColour(solen::Palette::inkDark);
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.drawText(heading, header.withTrimmedLeft(9), juce::Justification::centredLeft);

    if (badge.isNotEmpty()) {
        g.setColour(solen::Palette::inkMuted);
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(badge, header, juce::Justification::centredRight);
    }
}

void XoxicoaSolenEditor::paint(juce::Graphics& g)
{
    g.fillAll(solen::Palette::bgCream);

    auto header = getLocalBounds().reduced(16, 12).removeFromTop(60);
    g.setColour(solen::Palette::inkDark);
    g.setFont(juce::FontOptions(26.0f, juce::Font::bold));
    g.drawText("SOLEN", header.getX(), header.getY() + 2, 130, 32, juce::Justification::centredLeft);

    g.setColour(solen::Palette::terracotta);
    g.fillEllipse(static_cast<float>(header.getX() + 102), static_cast<float>(header.getY() + 13), 7.5f, 7.5f);

    g.setColour(solen::Palette::inkMuted);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText("XOXICOA  |  v0.2.0", header.getX(), header.getY() + 35, 160, 16, juce::Justification::centredLeft);

    drawModuleCard(g, oscCard_,   "OSC 1  WAVETABLE  +  SUB", "MIPMAPPED");
    drawModuleCard(g, fltCard_,   "FILTER  &  SPLIT-FOLD",    "PHASE-LOCKED SUB");
    drawModuleCard(g, env1Card_,  "AMP ENVELOPE",             "ENV 1");
    drawModuleCard(g, env2Card_,  "FILTER ENVELOPE",          "ENV 2");
    drawModuleCard(g, punchCard_, "808 PUNCH");
    drawModuleCard(g, playCard_,  "PLAY  &  OUTPUT",          "MONO-SAFE LOWS");
}

void XoxicoaSolenEditor::resized()
{
    auto area = getLocalBounds().reduced(16, 12);

    // Header: Wordmark (165) + Quality dropdown (118) + Live Output Scope (rest)
    auto header = area.removeFromTop(60);
    header.removeFromLeft(168);
    qualityMode_.setBounds(header.removeFromLeft(122).reduced(2, 8));
    header.removeFromLeft(10);
    scope_.setBounds(header.reduced(0, 3));

    area.removeFromTop(10);
    const int gap = 12;

    // Top Row (55% height): OSC 1 + SUB (left 54%) | FILTER (right 46%)
    const int topH = static_cast<int>((area.getHeight() - gap) * 0.56f);
    auto topRow = area.removeFromTop(topH);
    area.removeFromTop(gap);
    auto botRow = area;

    const int oscW = static_cast<int>((topRow.getWidth() - gap) * 0.545f);
    oscCard_ = topRow.removeFromLeft(oscW);
    topRow.removeFromLeft(gap);
    fltCard_ = topRow;

    // Bottom Row: AMP ENV (25%) | FILTER ENV (25%) | 808 PUNCH (15%) | PLAY & OUT (35%)
    const int remW = botRow.getWidth() - 3 * gap;
    const int env1W  = static_cast<int>(remW * 0.255f);
    const int env2W  = static_cast<int>(remW * 0.255f);
    const int punchW = static_cast<int>(remW * 0.155f);
    env1Card_ = botRow.removeFromLeft(env1W);
    botRow.removeFromLeft(gap);
    env2Card_ = botRow.removeFromLeft(env2W);
    botRow.removeFromLeft(gap);
    punchCard_ = botRow.removeFromLeft(punchW);
    botRow.removeFromLeft(gap);
    playCard_ = botRow;

    auto layoutKnobsRow = [](juce::Rectangle<int> row, std::initializer_list<juce::Component*> items) {
        const int n = static_cast<int>(items.size());
        const int cellW = row.getWidth() / std::max(1, n);
        int idx = 0;
        for (auto* c : items) {
            c->setBounds(row.getX() + idx * cellW, row.getY(), cellW, row.getHeight());
            ++idx;
        }
    };

    // Layout OSC 1 Card
    {
        auto inner = oscCard_.reduced(10, 8);
        inner.removeFromTop(24);
        auto upper = inner.removeFromTop(std::max(72, static_cast<int>(inner.getHeight() * 0.44f)));
        auto leftDrops = upper.removeFromLeft(155);
        oscTable_.setBounds(leftDrops.removeFromTop(42));
        leftDrops.removeFromTop(4);
        oscWave_.setBounds(leftDrops.removeFromTop(42));
        upper.removeFromLeft(8);
        wtDisplay_.setBounds(upper.reduced(0, 2));

        inner.removeFromTop(8);
        layoutKnobsRow(inner, { &oscWtPos_, &oscUnison_, &oscDetune_, &oscWidth_, &oscLevel_, &subLevel_ });
    }

    // Layout FILTER Card
    {
        auto inner = fltCard_.reduced(10, 8);
        inner.removeFromTop(24);
        auto upper = inner.removeFromTop(std::max(72, static_cast<int>(inner.getHeight() * 0.44f)));
        auto leftDrops = upper.removeFromLeft(132);
        fltType_.setBounds(leftDrops.removeFromTop(42));
        leftDrops.removeFromTop(4);
        fltSplitMode_.setBounds(leftDrops.removeFromTop(42));
        upper.removeFromLeft(8);
        fltDisplay_.setBounds(upper.reduced(0, 2));

        inner.removeFromTop(8);
        layoutKnobsRow(inner, { &fltCutoff_, &fltReso_, &fltDrive_, &fltEnvAmt_ });
    }

    // Layout 2x2 Envelope Cards
    auto layout2x2 = [](juce::Rectangle<int> card, juce::Component& a, juce::Component& b,
                        juce::Component& c, juce::Component& d) {
        auto inner = card.reduced(8, 8);
        inner.removeFromTop(24);
        const int halfH = inner.getHeight() / 2;
        auto r1 = inner.removeFromTop(halfH);
        auto r2 = inner;
        const int halfW = r1.getWidth() / 2;
        a.setBounds(r1.getX(), r1.getY(), halfW, r1.getHeight());
        b.setBounds(r1.getX() + halfW, r1.getY(), halfW, r1.getHeight());
        c.setBounds(r2.getX(), r2.getY(), halfW, r2.getHeight());
        d.setBounds(r2.getX() + halfW, r2.getY(), halfW, r2.getHeight());
    };
    layout2x2(env1Card_, env1Attack_, env1Decay_, env1Sustain_, env1Release_);
    layout2x2(env2Card_, env2Attack_, env2Decay_, env2Sustain_, env2Release_);

    // Layout 808 PUNCH Card (2 stacked knobs)
    {
        auto inner = punchCard_.reduced(8, 8);
        inner.removeFromTop(24);
        const int halfH = inner.getHeight() / 2;
        punchAmt_.setBounds(inner.removeFromTop(halfH));
        punchDecay_.setBounds(inner);
    }

    // Layout PLAY & OUTPUT Card (Mode dropdown top, 4 knobs below)
    {
        auto inner = playCard_.reduced(10, 8);
        inner.removeFromTop(24);
        auto topBar = inner.removeFromTop(44);
        voiceMode_.setBounds(topBar.removeFromLeft(std::min(150, topBar.getWidth())));
        inner.removeFromTop(6);
        layoutKnobsRow(inner, { &glideMs_, &bendRange_, &velSens_, &masterGain_ });
    }
}
