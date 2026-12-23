#pragma once
#include "../presets/FactoryPresets.h"
#include "SolenLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace solen {

class PresetBrowserComponent : public juce::Component,
                               private juce::ListBoxModel {
public:
    std::function<void(int)> onSelectPreset;
    std::function<void(int)> onToggleFavorite;
    std::function<bool(int)> isFavoriteQuery;
    std::function<void()> onSaveUserPreset;
    std::function<void()> onLoadUserPreset;

    PresetBrowserComponent()
    {
        // Category buttons: All + 9 types
        catBtns_[0].setButtonText("All (162)");
        for (int i = 0; i < kNumSoundTypes; ++i) {
            catBtns_[static_cast<size_t>(i + 1)].setButtonText(
                juce::String(soundTypeName(static_cast<SoundType>(i))) + " (18)");
        }
        for (int i = 0; i <= kNumSoundTypes; ++i) {
            auto& b = catBtns_[static_cast<size_t>(i)];
            b.setClickingTogglesState(false);
            b.onClick = [this, i]() {
                selectedCat_ = i - 1; // -1 = All
                updateCategoryButtons();
                rebuildFilter();
            };
            addAndMakeVisible(b);
        }

        favOnlyBtn_.setButtonText("Favorites Only");
        favOnlyBtn_.setClickingTogglesState(true);
        favOnlyBtn_.onClick = [this]() {
            favoritesOnly_ = favOnlyBtn_.getToggleState();
            rebuildFilter();
        };
        addAndMakeVisible(favOnlyBtn_);

        // Mood chips: All + 6 moods
        moodBtns_[0].setButtonText("All Moods");
        for (int i = 0; i < kNumSoundMoods; ++i) {
            moodBtns_[static_cast<size_t>(i + 1)].setButtonText(
                soundMoodName(static_cast<SoundMood>(i)));
        }
        for (int i = 0; i <= kNumSoundMoods; ++i) {
            auto& b = moodBtns_[static_cast<size_t>(i)];
            b.onClick = [this, i]() {
                selectedMood_ = i - 1; // -1 = All
                updateMoodButtons();
                rebuildFilter();
            };
            addAndMakeVisible(b);
        }

        searchBox_.setTextToShowWhenEmpty("Search presets, tags, modes (FM, Granular, Rage, Pluggnb)...", Palette::inkMuted);
        searchBox_.setFont(juce::FontOptions(12.0f));
        searchBox_.setColour(juce::TextEditor::backgroundColourId, Palette::bgCream);
        searchBox_.setColour(juce::TextEditor::outlineColourId, Palette::panelBorder);
        searchBox_.setColour(juce::TextEditor::focusedOutlineColourId, Palette::terracotta);
        searchBox_.onTextChange = [this]() { rebuildFilter(); };
        addAndMakeVisible(searchBox_);

        clearBtn_.setButtonText("Clear");
        clearBtn_.onClick = [this]() {
            searchBox_.clear();
            selectedCat_ = -1;
            selectedMood_ = -1;
            favoritesOnly_ = false;
            favOnlyBtn_.setToggleState(false, juce::dontSendNotification);
            updateCategoryButtons();
            updateMoodButtons();
            rebuildFilter();
        };
        addAndMakeVisible(clearBtn_);

        saveUserBtn_.setButtonText("Save .solen");
        saveUserBtn_.onClick = [this]() { if (onSaveUserPreset) onSaveUserPreset(); };
        addAndMakeVisible(saveUserBtn_);

        loadUserBtn_.setButtonText("Load .solen");
        loadUserBtn_.onClick = [this]() { if (onLoadUserPreset) onLoadUserPreset(); };
        addAndMakeVisible(loadUserBtn_);

        listBox_.setModel(this);
        listBox_.setRowHeight(30);
        listBox_.setColour(juce::ListBox::backgroundColourId, Palette::bgCream);
        listBox_.setColour(juce::ListBox::outlineColourId, Palette::panelBorder);
        listBox_.setOutlineThickness(1);
        addAndMakeVisible(listBox_);

        countLbl_.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
        countLbl_.setColour(juce::Label::textColourId, Palette::inkMuted);
        addAndMakeVisible(countLbl_);

        infoLbl_.setFont(juce::FontOptions(11.0f));
        infoLbl_.setColour(juce::Label::textColourId, Palette::inkDark);
        infoLbl_.setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(infoLbl_);

        updateCategoryButtons();
        updateMoodButtons();
        rebuildFilter();
    }

    void setActivePreset(int presetIndex, const juce::String& engineSummary)
    {
        activePresetIndex_ = presetIndex;
        infoLbl_.setText(engineSummary, juce::dontSendNotification);
        // Highlight row if visible
        for (int r = 0; r < static_cast<int>(filtered_.size()); ++r) {
            if (filtered_[static_cast<size_t>(r)] == presetIndex) {
                listBox_.selectRow(r, false, true);
                break;
            }
        }
        listBox_.repaint();
    }

    void refreshList()
    {
        rebuildFilter();
        listBox_.repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(Palette::panelBg);
        g.fillRoundedRectangle(b, 8.0f);
        g.setColour(Palette::panelBorder);
        g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.0f);

        // Column header strip above listBox
        if (!headerBounds_.isEmpty()) {
            g.setColour(Palette::trackBg.withAlpha(0.65f));
            g.fillRoundedRectangle(headerBounds_.toFloat(), 4.0f);
            g.setColour(Palette::inkMuted);
            g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
            auto hb = headerBounds_;
            hb.removeFromLeft(30); // fav col
            g.drawText("PRESET NAME", hb.removeFromLeft(178), juce::Justification::centredLeft);
            g.drawText("TYPE",        hb.removeFromLeft(66),  juce::Justification::centredLeft);
            g.drawText("MOOD",        hb.removeFromLeft(72),  juce::Justification::centredLeft);
            g.drawText("TAGS",        hb.removeFromLeft(186), juce::Justification::centredLeft);
            g.drawText("DESCRIPTION", hb,                     juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10, 8);

        // Left category sidebar (132 px)
        auto sidebar = area.removeFromLeft(132);
        area.removeFromLeft(10);

        const int catH = 26;
        for (int i = 0; i <= kNumSoundTypes; ++i) {
            catBtns_[static_cast<size_t>(i)].setBounds(sidebar.removeFromTop(catH).reduced(0, 1));
            sidebar.removeFromTop(2);
        }
        sidebar.removeFromTop(6);
        favOnlyBtn_.setBounds(sidebar.removeFromTop(28));
        sidebar.removeFromTop(8);
        saveUserBtn_.setBounds(sidebar.removeFromTop(26));
        sidebar.removeFromTop(4);
        loadUserBtn_.setBounds(sidebar.removeFromTop(26));

        // Top search & mood bar
        auto searchRow = area.removeFromTop(28);
        clearBtn_.setBounds(searchRow.removeFromRight(58).reduced(1));
        searchRow.removeFromRight(4);
        searchBox_.setBounds(searchRow.reduced(1));

        area.removeFromTop(6);
        auto moodRow = area.removeFromTop(26);
        const int mw = moodRow.getWidth() / (kNumSoundMoods + 1);
        for (int i = 0; i <= kNumSoundMoods; ++i) {
            moodBtns_[static_cast<size_t>(i)].setBounds(moodRow.removeFromLeft(mw).reduced(2, 1));
        }

        area.removeFromTop(6);
        headerBounds_ = area.removeFromTop(22);
        area.removeFromTop(3);

        auto bottomBar = area.removeFromBottom(22);
        area.removeFromBottom(4);

        listBox_.setBounds(area);

        countLbl_.setBounds(bottomBar.removeFromLeft(220));
        infoLbl_.setBounds(bottomBar);
    }

private:
    int getNumRows() override { return static_cast<int>(filtered_.size()); }

    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
    {
        if (rowNumber < 0 || rowNumber >= static_cast<int>(filtered_.size()))
            return;

        const int presetIdx = filtered_[static_cast<size_t>(rowNumber)];
        const auto& m = FactoryPresetBank::instance().meta(presetIdx);
        const bool isActive = (presetIdx == activePresetIndex_);
        const bool isFav = isFavoriteQuery ? isFavoriteQuery(presetIdx) : false;

        if (isActive) {
            g.setColour(Palette::terracotta.withAlpha(0.18f));
            g.fillRect(0, 0, width, height);
            g.setColour(Palette::terracotta);
            g.fillRect(0, 0, 3, height);
        } else if (rowIsSelected) {
            g.setColour(Palette::panelBg);
            g.fillRect(0, 0, width, height);
        } else if ((rowNumber & 1) == 1) {
            g.setColour(Palette::panelBg.withAlpha(0.45f));
            g.fillRect(0, 0, width, height);
        }

        // Subtle divider
        g.setColour(Palette::panelBorder.withAlpha(0.35f));
        g.drawHorizontalLine(height - 1, 0.0f, static_cast<float>(width));

        juce::Rectangle<int> row(4, 0, width - 8, height);

        // Favorite star column (26 px)
        auto starBox = row.removeFromLeft(26);
        g.setColour(isFav ? Palette::terracotta : Palette::panelBorder);
        g.setFont(juce::FontOptions(14.0f));
        g.drawText(isFav ? "*" : "o", starBox, juce::Justification::centred);

        // Name column (178 px)
        g.setColour(isActive ? Palette::terracottaLo : Palette::inkDark);
        g.setFont(juce::FontOptions(12.0f).withStyle(isActive ? "Bold" : "Regular"));
        g.drawText(m.name, row.removeFromLeft(178).reduced(2, 0), juce::Justification::centredLeft, true);

        // Type pill (66 px)
        auto typeCell = row.removeFromLeft(66).reduced(2, 5);
        g.setColour(Palette::trackBg);
        g.fillRoundedRectangle(typeCell.toFloat(), 4.0f);
        g.setColour(Palette::inkDark);
        g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
        g.drawText(soundTypeName(m.type), typeCell, juce::Justification::centred);

        // Mood pill (72 px)
        auto moodCell = row.removeFromLeft(72).reduced(2, 5);
        const bool isRageOrPlugg = (m.mood == SoundMood::Rage || m.mood == SoundMood::Pluggnb);
        g.setColour(m.mood == SoundMood::Rage ? Palette::terracotta.withAlpha(0.18f)
                   : m.mood == SoundMood::Pluggnb ? Palette::sageActive.withAlpha(0.20f)
                   : Palette::panelBg);
        g.fillRoundedRectangle(moodCell.toFloat(), 4.0f);
        g.setColour(m.mood == SoundMood::Rage ? Palette::terracottaLo
                   : m.mood == SoundMood::Pluggnb ? Palette::sageActive
                   : Palette::inkMuted);
        g.setFont(juce::FontOptions(10.0f).withStyle(isRageOrPlugg ? "Bold" : "Regular"));
        g.drawText(soundMoodName(m.mood), moodCell, juce::Justification::centred);

        // Tags (186 px)
        g.setColour(Palette::inkMuted);
        g.setFont(juce::FontOptions(10.5f));
        g.drawText(m.tags, row.removeFromLeft(186).reduced(4, 0), juce::Justification::centredLeft, true);

        // Description (remaining)
        g.setColour(Palette::inkMuted.darker(0.15f));
        g.setFont(juce::FontOptions(10.5f));
        g.drawText(m.description, row.reduced(4, 0), juce::Justification::centredLeft, true);
    }

    void listBoxItemClicked(int row, const juce::MouseEvent& e) override
    {
        if (row < 0 || row >= static_cast<int>(filtered_.size()))
            return;
        const int presetIdx = filtered_[static_cast<size_t>(row)];
        if (e.x < 30) {
            if (onToggleFavorite) onToggleFavorite(presetIdx);
            if (favoritesOnly_) rebuildFilter();
            else listBox_.repaintRow(row);
            return;
        }
        activePresetIndex_ = presetIdx;
        if (onSelectPreset) onSelectPreset(presetIdx);
        listBox_.repaint();
    }

    void updateCategoryButtons()
    {
        for (int i = 0; i <= kNumSoundTypes; ++i) {
            const bool active = (selectedCat_ == i - 1);
            auto& b = catBtns_[static_cast<size_t>(i)];
            b.setColour(juce::TextButton::buttonColourId, active ? Palette::terracotta : Palette::bgCream);
            b.setColour(juce::TextButton::textColourOffId, active ? Palette::bgCream : Palette::inkDark);
        }
    }

    void updateMoodButtons()
    {
        for (int i = 0; i <= kNumSoundMoods; ++i) {
            const bool active = (selectedMood_ == i - 1);
            auto& b = moodBtns_[static_cast<size_t>(i)];
            b.setColour(juce::TextButton::buttonColourId, active ? Palette::inkDark : Palette::bgCream);
            b.setColour(juce::TextButton::textColourOffId, active ? Palette::bgCream : Palette::inkDark);
        }
    }

    void rebuildFilter()
    {
        filtered_.clear();
        const auto& bank = FactoryPresetBank::instance();
        const auto query = searchBox_.getText().trim().toLowerCase();

        for (int i = 0; i < bank.size(); ++i) {
            const auto& m = bank.meta(i);
            if (selectedCat_ >= 0 && static_cast<int>(m.type) != selectedCat_)
                continue;
            if (selectedMood_ >= 0 && static_cast<int>(m.mood) != selectedMood_)
                continue;
            if (favoritesOnly_ && (!isFavoriteQuery || !isFavoriteQuery(i)))
                continue;
            if (query.isNotEmpty()) {
                const bool match = m.name.toLowerCase().contains(query)
                                || m.tags.toLowerCase().contains(query)
                                || m.description.toLowerCase().contains(query)
                                || juce::String(soundTypeName(m.type)).toLowerCase().contains(query)
                                || juce::String(soundMoodName(m.mood)).toLowerCase().contains(query);
                if (!match)
                    continue;
            }
            filtered_.push_back(i);
        }

        countLbl_.setText("Showing " + juce::String(filtered_.size()) + " of " + juce::String(bank.size()) + " factory presets",
                          juce::dontSendNotification);
        listBox_.updateContent();
        listBox_.repaint();
    }

    std::array<juce::TextButton, kNumSoundTypes + 1> catBtns_;
    std::array<juce::TextButton, kNumSoundMoods + 1> moodBtns_;
    juce::TextButton favOnlyBtn_;
    juce::TextButton saveUserBtn_;
    juce::TextButton loadUserBtn_;
    juce::TextEditor searchBox_;
    juce::TextButton clearBtn_;
    juce::ListBox listBox_;
    juce::Label countLbl_;
    juce::Label infoLbl_;
    juce::Rectangle<int> headerBounds_;

    int selectedCat_ = -1;
    int selectedMood_ = -1;
    bool favoritesOnly_ = false;
    int activePresetIndex_ = -1;
    std::vector<int> filtered_;
};

} // namespace solen
