#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "orb/OrbView.h"

// The ORB button on the amp face: a small glowing orb that lights up while the Orb is on.
class OrbButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OrbButton(juce::AudioProcessorValueTreeState&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { if (!e.mods.isPopupMenu() && onClick) onClick(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    std::function<void()> onClick;
private:
    std::unique_ptr<juce::ParameterAttachment> onWatcher, placeWatcher;
    bool on = false, post = false;
};

// The Orb inside the amp: a full-panel view like the Cab Room, with on/off and the
// choice of Pre (in front of the amp) or Post (after the cab).
class OrbRoomView final : public juce::Component
{
public:
    explicit OrbRoomView(MageAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void applyTheme();
    std::vector<std::pair<juce::Component*, juce::String>> learnables();
    std::function<void()> onClose;

private:
    juce::TextButton back { "BACK TO AMP" };
    mage::ui::LedToggle on;
    mage::ui::ChoicePills place;
    mage::orb::View view;
};
