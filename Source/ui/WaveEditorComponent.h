#pragma once
#include "../PluginProcessor.h"
#include "SolenLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace solen {

// Interactive single-cycle Hand Wave Editor for Osc 1's 8-frame wavetable.
class WaveEditorComponent : public juce::Component {
public:
    explicit WaveEditorComponent(XoxicoaSolenProcessor& proc) : proc_(proc)
    {
        for (int f = 0; f < 8; ++f) {
            auto& btn = frameBtns_[static_cast<size_t>(f)];
            btn.setButtonText("F" + juce::String(f + 1));
            btn.setClickingTogglesState(false);
            btn.onClick = [this, f]() { selectFrame(f); };
            addAndMakeVisible(btn);
        }

        auto setupBtn = [this](juce::TextButton& b, const juce::String& label, std::function<void()> fn) {
            b.setButtonText(label);
            b.onClick = std::move(fn);
            addAndMakeVisible(b);
        };

        setupBtn(smoothBtn_, "Smooth", [this]() { applySmooth(); });
        setupBtn(normBtn_,   "Normalize", [this]() { applyNormalize(); });
        setupBtn(invertBtn_, "Invert", [this]() { applyInvert(); });
        setupBtn(sineBtn_,   "Sine", [this]() { fillShape(0); });
        setupBtn(sawBtn_,    "Saw", [this]() { fillShape(1); });
        setupBtn(squareBtn_, "Square", [this]() { fillShape(2); });

        bankSeedBox_.addItem("Seed from Bank: Classic", 1);
        bankSeedBox_.addItem("Seed from Bank: Formant", 2);
        bankSeedBox_.addItem("Seed from Bank: Rage Saw", 3);
        bankSeedBox_.addItem("Seed from Bank: Sub 808", 4);
        bankSeedBox_.addItem("Seed from Bank: Plugg Bell", 5);
        bankSeedBox_.addItem("Seed from Bank: Glass", 6);
        bankSeedBox_.addItem("Seed from Bank: Metal Fold", 7);
        bankSeedBox_.addItem("Seed from Bank: Digital Grit", 8);
        bankSeedBox_.setSelectedId(1, juce::dontSendNotification);
        bankSeedBox_.onChange = [this]() {
            const int idx = bankSeedBox_.getSelectedId() - 1;
            if (idx >= 0 && idx < 8) {
                proc_.seedEditableWavetableFromBank(idx);
                reloadFromProcessor();
            }
        };
        addAndMakeVisible(bankSeedBox_);

        reloadFromProcessor();
    }

    void reloadFromProcessor()
    {
        wt_ = proc_.getEditableWavetable();
        if (wt_.frameCount <= 0 || wt_.frameSize != WavetableBank::kTableSize) {
            wt_.frameCount = 8;
            wt_.frameSize = WavetableBank::kTableSize;
            wt_.samples.assign(static_cast<size_t>(wt_.frameCount * wt_.frameSize), 0.0f);
            for (int f = 0; f < wt_.frameCount; ++f)
                for (int i = 0; i < wt_.frameSize; ++i)
                    wt_.samples[static_cast<size_t>(f * wt_.frameSize + i)] =
                        std::sin(6.2831853f * static_cast<float>(i) / static_cast<float>(wt_.frameSize));
        }
        activeFrame_ = std::clamp(activeFrame_, 0, wt_.frameCount - 1);
        updateFrameButtonStyles();
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10);
        auto topBar = area.removeFromTop(34);
        for (int f = 0; f < 8; ++f) {
            frameBtns_[static_cast<size_t>(f)].setBounds(topBar.removeFromLeft(40).reduced(2));
        }
        topBar.removeFromLeft(12);
        smoothBtn_.setBounds(topBar.removeFromLeft(68).reduced(2));
        normBtn_.setBounds(topBar.removeFromLeft(78).reduced(2));
        invertBtn_.setBounds(topBar.removeFromLeft(58).reduced(2));
        sineBtn_.setBounds(topBar.removeFromLeft(50).reduced(2));
        sawBtn_.setBounds(topBar.removeFromLeft(48).reduced(2));
        squareBtn_.setBounds(topBar.removeFromLeft(62).reduced(2));
        topBar.removeFromLeft(10);
        bankSeedBox_.setBounds(topBar.removeFromLeft(std::min(210, topBar.getWidth())).reduced(2));

        area.removeFromTop(8);
        canvasBounds_ = area.removeFromTop(std::max(180, area.getHeight() - 84));
        area.removeFromTop(8);
        stripBounds_ = area;
    }

    void paint(juce::Graphics& g) override
    {
        // Main drawing canvas
        g.setColour(Palette::scopeBg);
        g.fillRoundedRectangle(canvasBounds_.toFloat(), 8.0f);
        g.setColour(Palette::panelBorder);
        g.drawRoundedRectangle(canvasBounds_.toFloat(), 8.0f, 1.2f);

        const auto inner = canvasBounds_.toFloat().reduced(12.0f);
        const float midY = inner.getCentreY();

        // Subtle grid
        g.setColour(Palette::scopeGrid);
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());
        for (int q = 1; q <= 3; ++q) {
            const float gx = inner.getX() + inner.getWidth() * (static_cast<float>(q) / 4.0f);
            g.drawVerticalLine(static_cast<int>(gx), inner.getY(), inner.getBottom());
        }

        // Waveform path
        if (wt_.frameSize > 0 && static_cast<int>(wt_.samples.size()) >= (activeFrame_ + 1) * wt_.frameSize) {
            const float* frame = wt_.samples.data() + static_cast<size_t>(activeFrame_ * wt_.frameSize);
            juce::Path path;
            const int pts = std::max(128, static_cast<int>(inner.getWidth()));
            for (int p = 0; p < pts; ++p) {
                const float normX = static_cast<float>(p) / static_cast<float>(pts - 1);
                const int idx = std::min(wt_.frameSize - 1, static_cast<int>(normX * static_cast<float>(wt_.frameSize)));
                const float x = inner.getX() + normX * inner.getWidth();
                const float y = midY - std::clamp(frame[idx], -1.0f, 1.0f) * (inner.getHeight() * 0.45f);
                if (p == 0) path.startNewSubPath(x, y);
                else path.lineTo(x, y);
            }
            g.setColour(Palette::terracotta);
            g.strokePath(path, juce::PathStrokeType(2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Helper hint text
        g.setColour(Palette::bgCream.withAlpha(0.75f));
        g.setFont(juce::FontOptions(11.5f));
        g.drawText("Click & drag to draw Osc 1 Frame " + juce::String(activeFrame_ + 1)
                   + " (mipmaps rebuild automatically on release, saved inside project)",
                   inner.toNearestInt().removeFromTop(18), juce::Justification::centredLeft);

        // Mini 8-frame overview strip
        if (stripBounds_.getHeight() > 24 && wt_.frameCount > 0) {
            const float cellW = static_cast<float>(stripBounds_.getWidth()) / static_cast<float>(wt_.frameCount);
            for (int f = 0; f < wt_.frameCount; ++f) {
                auto cell = juce::Rectangle<float>(
                    static_cast<float>(stripBounds_.getX()) + f * cellW,
                    static_cast<float>(stripBounds_.getY()),
                    cellW,
                    static_cast<float>(stripBounds_.getHeight())).reduced(3.0f);
                g.setColour(f == activeFrame_ ? Palette::scopeBg : Palette::panelBg);
                g.fillRoundedRectangle(cell, 5.0f);
                g.setColour(f == activeFrame_ ? Palette::terracotta : Palette::panelBorder);
                g.drawRoundedRectangle(cell, 5.0f, f == activeFrame_ ? 1.8f : 1.0f);

                const float* fr = wt_.samples.data() + static_cast<size_t>(f * wt_.frameSize);
                juce::Path mp;
                const auto ci = cell.reduced(5.0f);
                for (int k = 0; k < 48; ++k) {
                    const float nx = static_cast<float>(k) / 47.0f;
                    const int sIdx = std::min(wt_.frameSize - 1, static_cast<int>(nx * wt_.frameSize));
                    const float px = ci.getX() + nx * ci.getWidth();
                    const float py = ci.getCentreY() - std::clamp(fr[sIdx], -1.0f, 1.0f) * (ci.getHeight() * 0.42f);
                    if (k == 0) mp.startNewSubPath(px, py);
                    else mp.lineTo(px, py);
                }
                g.setColour(f == activeFrame_ ? Palette::terracotta : Palette::inkMuted);
                g.strokePath(mp, juce::PathStrokeType(1.4f));
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (canvasBounds_.contains(e.getPosition())) {
            drawing_ = true;
            lastDrawIdx_ = -1;
            drawAt(e.getPosition());
        } else if (stripBounds_.contains(e.getPosition()) && wt_.frameCount > 0) {
            const int f = std::clamp(
                (e.getPosition().x - stripBounds_.getX()) * wt_.frameCount / std::max(1, stripBounds_.getWidth()),
                0, wt_.frameCount - 1);
            selectFrame(f);
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (drawing_)
            drawAt(e.getPosition());
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (drawing_) {
            drawing_ = false;
            lastDrawIdx_ = -1;
            commitToProcessor();
        }
    }

private:
    void selectFrame(int f)
    {
        activeFrame_ = std::clamp(f, 0, std::max(0, wt_.frameCount - 1));
        updateFrameButtonStyles();
        repaint();
    }

    void updateFrameButtonStyles()
    {
        for (int f = 0; f < 8; ++f) {
            auto& b = frameBtns_[static_cast<size_t>(f)];
            b.setColour(juce::TextButton::buttonColourId, f == activeFrame_ ? Palette::terracotta : Palette::bgCream);
            b.setColour(juce::TextButton::textColourOffId, f == activeFrame_ ? Palette::bgCream : Palette::inkDark);
        }
    }

    void drawAt(juce::Point<int> pt)
    {
        const auto inner = canvasBounds_.toFloat().reduced(12.0f);
        if (inner.getWidth() <= 4.0f || inner.getHeight() <= 4.0f) return;

        const float normX = std::clamp((static_cast<float>(pt.x) - inner.getX()) / inner.getWidth(), 0.0f, 1.0f);
        const float val = std::clamp((inner.getCentreY() - static_cast<float>(pt.y)) / (inner.getHeight() * 0.45f), -1.0f, 1.0f);
        const int idx = std::clamp(static_cast<int>(normX * static_cast<float>(wt_.frameSize - 1)), 0, wt_.frameSize - 1);

        float* frame = wt_.samples.data() + static_cast<size_t>(activeFrame_ * wt_.frameSize);
        if (lastDrawIdx_ < 0) {
            frame[idx] = val;
        } else {
            const int i0 = std::min(lastDrawIdx_, idx);
            const int i1 = std::max(lastDrawIdx_, idx);
            const float v0 = (lastDrawIdx_ <= idx) ? lastDrawVal_ : val;
            const float v1 = (lastDrawIdx_ <= idx) ? val : lastDrawVal_;
            const int span = std::max(1, i1 - i0);
            for (int i = i0; i <= i1; ++i) {
                const float t = static_cast<float>(i - i0) / static_cast<float>(span);
                frame[i] = v0 + (v1 - v0) * t;
            }
        }
        lastDrawIdx_ = idx;
        lastDrawVal_ = val;
        repaint();
    }

    void applySmooth()
    {
        float* frame = wt_.samples.data() + static_cast<size_t>(activeFrame_ * wt_.frameSize);
        const int N = wt_.frameSize;
        std::vector<float> tmp(static_cast<size_t>(N));
        for (int pass = 0; pass < 3; ++pass) {
            for (int i = 0; i < N; ++i) {
                const float prev = frame[(i - 1 + N) % N];
                const float cur  = frame[i];
                const float next = frame[(i + 1) % N];
                tmp[static_cast<size_t>(i)] = 0.25f * prev + 0.50f * cur + 0.25f * next;
            }
            std::copy(tmp.begin(), tmp.end(), frame);
        }
        commitToProcessor();
        repaint();
    }

    void applyNormalize()
    {
        float* frame = wt_.samples.data() + static_cast<size_t>(activeFrame_ * wt_.frameSize);
        const int N = wt_.frameSize;
        double mean = 0.0;
        for (int i = 0; i < N; ++i) mean += frame[i];
        mean /= static_cast<double>(N);
        float peak = 1.0e-5f;
        for (int i = 0; i < N; ++i) {
            frame[i] -= static_cast<float>(mean);
            peak = std::max(peak, std::abs(frame[i]));
        }
        const float scale = 0.95f / peak;
        for (int i = 0; i < N; ++i) frame[i] *= scale;
        commitToProcessor();
        repaint();
    }

    void applyInvert()
    {
        float* frame = wt_.samples.data() + static_cast<size_t>(activeFrame_ * wt_.frameSize);
        for (int i = 0; i < wt_.frameSize; ++i) frame[i] = -frame[i];
        commitToProcessor();
        repaint();
    }

    void fillShape(int shape)
    {
        float* frame = wt_.samples.data() + static_cast<size_t>(activeFrame_ * wt_.frameSize);
        const int N = wt_.frameSize;
        for (int i = 0; i < N; ++i) {
            const float ph = static_cast<float>(i) / static_cast<float>(N);
            if (shape == 0) frame[i] = std::sin(6.2831853f * ph);
            else if (shape == 1) frame[i] = 1.0f - 2.0f * ph;
            else frame[i] = (ph < 0.5f) ? 0.92f : -0.92f;
        }
        commitToProcessor();
        repaint();
    }

    void commitToProcessor()
    {
        wt_.name = "Hand Edited";
        proc_.setEditableWavetable(wt_, true);
    }

    XoxicoaSolenProcessor& proc_;
    EmbeddedWavetable wt_;
    int activeFrame_ = 0;
    bool drawing_ = false;
    int lastDrawIdx_ = -1;
    float lastDrawVal_ = 0.0f;

    juce::Rectangle<int> canvasBounds_;
    juce::Rectangle<int> stripBounds_;

    std::array<juce::TextButton, 8> frameBtns_;
    juce::TextButton smoothBtn_, normBtn_, invertBtn_, sineBtn_, sawBtn_, squareBtn_;
    juce::ComboBox bankSeedBox_;
};

} // namespace solen
