#pragma once
#include <JuceHeader.h>
#include "attuner/TunerEngine.h"
#include "ui/Widgets.h"

// The Attuner's face (420 x 740 design canvas), used by the MAGE Attuner plugin and app
// and by the tuner overlay inside the MAGE amp.
namespace attunerui
{
// Shared drawing for the full window and the desktop strip.
juce::Colour noteColour(const mage::attuner::Reading&);
void drawLeds(juce::Graphics&, juce::Rectangle<float> area, const mage::attuner::Reading&, float diamond,
              float offAlpha);
int litLed(const mage::attuner::Reading&);              // 0 to 20, the middle one is in tune. -100: none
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
    void update();                                          // redraws if something about the strings changed
private:
    juce::Rectangle<float> buttonArea(int index, int count) const;
    mage::attuner::Engine& engine;
    int shownTuning = -1, shownLock = -1, shownString = -1;
    bool shownIn = false;
};

// The reference-pitch stepper: [-] 440 Hz [+]
class A4Stepper final : public juce::Component
{
public:
    A4Stepper(juce::AudioProcessorValueTreeState&, const juce::String& paramID);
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
    // standalone: the Attuner app (input picker, desktop mode); plugin: the Attuner in a
    // DAW (mute switch); amp: inside the MAGE amp (mute the amp while tuning).
    enum class Mode { standalone, plugin, amp };
    struct ParamIDs { juce::String tuning, a4, mute; };
    Panel(juce::AudioProcessorValueTreeState&, mage::attuner::Engine&, Mode, const ParamIDs&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    const mage::ui::Theme& getTheme() const override { return mage::ui::arcaneTheme(); }

    juce::TextButton desktopButton { "DESKTOP MODE" };
    juce::TextButton audioButton { "AUDIO INPUT" };

private:
    void paintBackdrop(juce::Graphics&, bool inTune);       // everything that doesn't move
    void paintDial(juce::Graphics&) const;
    void paintNeedle(juce::Graphics&) const;
    juce::Rectangle<int> needleArea() const;
    juce::Image backdrops[2];                               // the logo lights up when a string is in tune
    bool chromatic = false;

    mage::attuner::Engine& engine;
    const Mode mode;
    const bool standalone;
    StringRow strings;
    juce::ComboBox tuning;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuningAttachment;
    A4Stepper a4;
    mage::ui::LedToggle mute;
    float needle = 0.0f;   // displayed needle position in cents (eased)
    float drawnNeedle = 0.0f;
    mage::attuner::Reading shown;
};
} // namespace attunerui
