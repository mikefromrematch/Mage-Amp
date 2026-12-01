#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "attuner/AttunerPanel.h"

// The TUNER button on the amp face (next to ORB).
class TunerButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    TunerButton();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { if (!e.mods.isPopupMenu() && onClick) onClick(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    std::function<void()> onClick;
};

// The MAGE Attuner inside the amp: the same tuner face, listening to the guitar input.
// While it's open the amp can be muted (its MUTE AMP switch), like a tuner pedal.
class TunerRoomView final : public juce::Component
{
public:
    explicit TunerRoomView(MageAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();   // ~30 Hz from the editor while open
    std::function<void()> onClose;

private:
    MageAudioProcessor& processor;
    juce::TextButton back { "BACK TO AMP" };
    attunerui::Panel panel;
    int shownTranspose = 0;
};
