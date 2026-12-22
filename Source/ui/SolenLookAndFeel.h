#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace solen {

namespace Palette {
inline const juce::Colour bgCream      { 0xFFF4F0E8 };
inline const juce::Colour panelBg      { 0xFFEAE3D6 };
inline const juce::Colour panelBorder  { 0xFFCFC5B4 };
inline const juce::Colour inkDark      { 0xFF22201E };
inline const juce::Colour inkMuted     { 0xFF6B645B };
inline const juce::Colour terracotta   { 0xFFC85A32 };
inline const juce::Colour terracottaHi { 0xFFE3784E };
inline const juce::Colour terracottaLo { 0xFFA44522 };
inline const juce::Colour scopeBg      { 0xFF1F1E1C };
inline const juce::Colour scopeGrid    { 0xFF33302C };
inline const juce::Colour knobBody     { 0xFF2B2825 };
inline const juce::Colour trackBg      { 0xFFD4CBB9 };
inline const juce::Colour sageActive   { 0xFF3D6B59 };
} // namespace Palette

class SolenLookAndFeel : public juce::LookAndFeel_V4 {
public:
    SolenLookAndFeel() : juce::LookAndFeel_V4(getLightColourScheme())
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgCream);
        setColour(juce::Label::textColourId, Palette::inkDark);
        setColour(juce::ComboBox::backgroundColourId, Palette::bgCream);
        setColour(juce::ComboBox::textColourId, Palette::inkDark);
        setColour(juce::ComboBox::outlineColourId, Palette::panelBorder);
        setColour(juce::ComboBox::arrowColourId, Palette::terracotta);
        setColour(juce::PopupMenu::backgroundColourId, Palette::bgCream);
        setColour(juce::PopupMenu::textColourId, Palette::inkDark);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::terracotta);
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::bgCream);
        setColour(juce::Slider::textBoxTextColourId, Palette::inkDark);
        setColour(juce::Label::textColourId, Palette::inkDark);
        setColour(juce::Slider::trackColourId, Palette::terracotta);
        setColour(juce::Slider::backgroundColourId, Palette::trackBg);
        setColour(juce::Slider::thumbColourId, Palette::inkDark);
        setColour(juce::Slider::textBoxBackgroundColourId, Palette::bgCream);
        setColour(juce::Slider::textBoxOutlineColourId, Palette::panelBorder.withAlpha(0.75f));
        setColour(juce::TextEditor::textColourId, Palette::inkDark);
        setColour(juce::TextEditor::backgroundColourId, Palette::bgCream);
        setColour(juce::TextButton::buttonColourId, Palette::bgCream);
        setColour(juce::TextButton::buttonOnColourId, Palette::terracotta);
        setColour(juce::TextButton::textColourOffId, Palette::inkDark);
        setColour(juce::TextButton::textColourOnId, Palette::bgCream);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& /*slider*/) override
    {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(3.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float arcRadius = std::max(8.0f, radius - 2.5f);
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Palette::trackBg);
        g.strokePath(bgArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(Palette::terracotta);
        g.strokePath(valArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float capR = std::max(6.5f, arcRadius - 5.0f);
        g.setColour(Palette::knobBody);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        g.setColour(Palette::inkMuted.withAlpha(0.35f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

        juce::Path pointer;
        const float pLen = capR * 0.60f;
        pointer.addRoundedRectangle(-1.2f, -capR + 2.5f, 2.4f, pLen, 1.1f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(Palette::bgCream);
        g.fillPath(pointer);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                      int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f,
                                              static_cast<float>(height) - 1.0f);
        g.setColour(Palette::bgCream);
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(box.hasKeyboardFocus(true) ? Palette::terracotta : Palette::panelBorder);
        g.drawRoundedRectangle(r, 5.0f, 1.1f);

        const float cx = static_cast<float>(width) - 11.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        juce::Path p;
        p.startNewSubPath(cx - 3.5f, cy - 1.8f);
        p.lineTo(cx, cy + 2.2f);
        p.lineTo(cx + 3.5f, cy - 1.8f);
        g.setColour(Palette::terracotta);
        g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool isMouseOverButton, bool isButtonDown) override
    {
        const auto r = button.getLocalBounds().toFloat().reduced(0.5f);
        juce::Colour bg = backgroundColour;
        if (!button.isEnabled())
            bg = bg.withAlpha(0.45f);
        else if (isButtonDown)
            bg = bg.darker(0.12f);
        else if (isMouseOverButton)
            bg = bg.brighter(0.06f);

        const float corner = (button.getHeight() >= 44) ? 8.0f : 5.0f;
        g.setColour(bg);
        g.fillRoundedRectangle(r, corner);

        const bool isAccent = (backgroundColour == Palette::terracotta || button.getToggleState());
        g.setColour(isAccent ? Palette::terracottaLo : Palette::panelBorder);
        g.drawRoundedRectangle(r, corner, isAccent ? 1.3f : 1.0f);
    }

    juce::Font getTextButtonFont(juce::TextButton& /*button*/, int buttonHeight) override
    {
        if (buttonHeight >= 44)
            return juce::Font(juce::FontOptions(14.5f, juce::Font::bold));
        return juce::Font(juce::FontOptions(std::clamp(static_cast<float>(buttonHeight) * 0.48f, 9.5f, 11.5f), juce::Font::bold));
    }
};

} // namespace solen
