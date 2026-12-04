#pragma once
#include <JuceHeader.h>
#include "orb/OrbProcessor.h"
#include "orb/OrbView.h"

namespace orbui
{
class Panel final : public juce::Component, public mage::ui::ThemeHolder
{
public:
    static constexpr int designWidth = 1000, designHeight = 720;
    explicit Panel(OrbAudioProcessor&);
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void mouseDown(const juce::MouseEvent&) override;   // right-click a control: MIDI Learn
    const mage::ui::Theme& getTheme() const override { return mage::ui::arcaneTheme(); }

private:
    class PresetBox final : public juce::ComboBox
    {
    public:
        std::function<void()> onAboutToShow;
        void showPopup() override { if (onAboutToShow) onAboutToShow(); juce::ComboBox::showPopup(); }
    };

    void rebuildPresetList();
    void savePresetDialog();
    void showMidiMenu(juce::Component&, const juce::String& paramID);
    void updateMidiHighlight();
    juce::Component* findLearnable(const juce::String& id) const;
    juce::Rectangle<int> boundsInPanel(const juce::Component&) const;
    juce::Rectangle<int> midiBadgeArea(const juce::Component&) const;

    OrbAudioProcessor& processor;
    mage::ui::LedToggle on;
    mage::orb::View view;
    PresetBox presetBox;
    mage::ui::IconButton prevPreset { mage::ui::IconButton::Icon::previous, "Previous preset" };
    mage::ui::IconButton nextPreset { mage::ui::IconButton::Icon::next, "Next preset" };
    mage::ui::IconButton savePreset { mage::ui::IconButton::Icon::save, "Save preset" };
    mage::ui::IconButton deletePreset { mage::ui::IconButton::Icon::trash, "Delete user preset" };
    std::unique_ptr<juce::AlertWindow> saveDialog;
    juce::String shownPreset;
    bool shownModified = false;

    std::vector<std::pair<juce::Component*, juce::String>> learnables;
    juce::String highlightParam, flashParam;
    juce::Rectangle<int> highlightArea;
    int flashFrames = 0;
};
} // namespace orbui

class OrbEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OrbEditor(OrbAudioProcessor&);
    ~OrbEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    OrbAudioProcessor& processor;
    mage::ui::MageLookAndFeel lookAndFeel;
    orbui::Panel panel;
    juce::TooltipWindow tooltips { this, 600 };
};
