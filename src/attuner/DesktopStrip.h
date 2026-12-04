#pragma once
#include <JuceHeader.h>
#include "AttunerProcessor.h"
#include "DesktopNative.h"
#include "ui/Widgets.h"

class DesktopController;

// Desktop mode (standalone app only): a slim, frameless strip that floats above every
// other window. Its background opacity is adjustable down to fully see-through, and it
// can be made click-through so it can sit over your DAW while you record.
class DesktopStrip final : public juce::Component, public mage::ui::ThemeHolder
{
public:
    DesktopStrip(AttunerAudioProcessor&, DesktopController&);
    ~DesktopStrip() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    const mage::ui::Theme& getTheme() const override { return mage::ui::arcaneTheme(); }

    void refresh();
    void showThrough(bool on);
    bool isMouseOverThroughButton() const;
    void saveBounds();
    void restoreBounds();

private:
    void layoutTools();

    AttunerAudioProcessor& processor;
    DesktopController& controller;
    mage::ui::MageLookAndFeel lookAndFeel;
    juce::Slider glass { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::TextButton throughButton { "Click-through" }, backButton { "Window mode" };
    juce::ComponentBoundsConstrainer constrainer;
    juce::ResizableBorderComponent resizer { this, &constrainer };
    juce::ComponentDragger dragger;
    juce::TooltipWindow tooltips { this, 600 };
    mage::attuner::Reading shown;
    bool through = false, hot = false, hover = false, toolsLit = false;
};

class DesktopController final : private juce::MenuBarModel
{
public:
    DesktopController(AttunerAudioProcessor&, juce::Component& editor);
    ~DesktopController() override;

    void setDesktop(bool on);
    bool isDesktop() const { return desktop; }
    void setClickThrough(bool on);
    bool isClickThrough() const { return through; }
    void refresh();   // ~30 Hz, from the editor's timer

private:
    juce::StringArray getMenuBarNames() override { return { "Attuner" }; }
    juce::PopupMenu getMenuForIndex(int, const juce::String&) override;
    void menuItemSelected(int itemID, int) override;

    AttunerAudioProcessor& processor;
    juce::Component& editor;
    std::unique_ptr<DesktopStrip> strip;
    std::unique_ptr<mage::attuner::native::HotKeys> hotKeys;
    std::unique_ptr<mage::attuner::native::ActivationWatcher> activation;
    bool desktop = false, through = false;
};
