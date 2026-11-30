#pragma once
#include <JuceHeader.h>
#include "AttunerProcessor.h"
#include "ui/Widgets.h"

class DesktopController;

namespace attunerui
{
// Shared drawing for the full window and the desktop strip.
juce::Colour noteColour(const mage::attuner::Reading&);
void drawLeds(juce::Graphics&, juce::Rectangle<float> area, const mage::attuner::Reading&, float diamond,
              float offAlpha);
juce::String centsText(const mage::attuner::Reading&);
juce::String hzText(const mage::attuner::Reading&);
juce::String statusText(const mage::attuner::Reading&);

// Round string buttons for the current tuning. Tap one to lock to it.
class StringRow final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StringRow(mage::attuner::Engine&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    std::function<void()> onChange;
private:
    juce::Rectangle<float> buttonArea(int index, int count) const;
    mage::attuner::Engine& engine;
};

// The reference-pitch stepper: [-] 440 Hz [+]
class A4Stepper final : public juce::Component
{
public:
    explicit A4Stepper(juce::AudioProcessorValueTreeState&);
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    void step(int delta);
    juce::RangedAudioParameter& param;
    juce::TextButton down { juce::String::fromUTF8("\xe2\x88\x92") }, up { "+" };
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int value = 440;
};

class Panel final : public juce::Component, public mage::ui::ThemeHolder
{
public:
    static constexpr int designWidth = 420, designHeight = 740;
    Panel(AttunerAudioProcessor&, bool standalone);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    const mage::ui::Theme& getTheme() const override { return mage::ui::arcaneTheme(); }

    juce::TextButton desktopButton { "DESKTOP MODE" };
    juce::TextButton audioButton { "AUDIO INPUT" };

private:
    void paintDial(juce::Graphics&, juce::Rectangle<float> area);

    AttunerAudioProcessor& processor;
    const bool standalone;
    StringRow strings;
    juce::ComboBox tuning;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuningAttachment;
    A4Stepper a4;
    mage::ui::LedToggle mute;
    float needle = 0.0f;   // displayed needle position in cents (eased)
    mage::attuner::Reading shown;
};
} // namespace attunerui

class AttunerEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AttunerEditor(AttunerAudioProcessor&);
    ~AttunerEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    AttunerAudioProcessor& processor;
    mage::ui::MageLookAndFeel lookAndFeel;
    attunerui::Panel panel;
    std::unique_ptr<DesktopController> desktop;   // standalone only
};
