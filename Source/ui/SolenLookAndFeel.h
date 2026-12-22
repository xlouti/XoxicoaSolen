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
inline const juce::Colour scopeBg      { 0xFF1F1E1C };
inline const juce::Colour scopeGrid    { 0xFF33302C };
inline const juce::Colour knobBody     { 0xFF2B2825 };
inline const juce::Colour trackBg      { 0xFFD4CBB9 };
} // namespace Palette

class SolenLookAndFeel : public juce::LookAndFeel_V4 {
public:
    SolenLookAndFeel()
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
        setColour(juce::Slider::textBoxBackgroundColourId, Palette::bgCream);
        setColour(juce::Slider::textBoxOutlineColourId, Palette::panelBorder.withAlpha(0.75f));
        setColour(juce::TextEditor::textColourId, Palette::inkDark);
        setColour(juce::TextEditor::backgroundColourId, Palette::bgCream);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& /*slider*/) override
    {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float arcRadius = radius - 3.0f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Background track arc
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Palette::trackBg);
        g.strokePath(bgArc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active terracotta arc
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(Palette::terracotta);
        g.strokePath(valArc, juce::PathStrokeType(3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Tactile ceramic-charcoal knob cap
        const float capR = std::max(8.0f, arcRadius - 6.0f);
        g.setColour(Palette::knobBody);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        g.setColour(Palette::inkMuted.withAlpha(0.35f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

        // Pointer tick
        juce::Path pointer;
        const float pLen = capR * 0.62f;
        pointer.addRoundedRectangle(-1.3f, -capR + 3.0f, 2.6f, pLen, 1.2f);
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
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(box.hasKeyboardFocus(true) ? Palette::terracotta : Palette::panelBorder);
        g.drawRoundedRectangle(r, 6.0f, 1.2f);

        // Small terracotta chevron
        const float cx = static_cast<float>(width) - 14.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        juce::Path p;
        p.startNewSubPath(cx - 4.0f, cy - 2.0f);
        p.lineTo(cx, cy + 2.5f);
        p.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(Palette::terracotta);
        g.strokePath(p, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

} // namespace solen
