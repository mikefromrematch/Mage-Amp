#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "orb/OrbView.h"
#include "orb/OrbPresets.h"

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
    ~OrbRoomView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void applyTheme();
    void refresh();         // ~30 Hz from the editor while open
    void reloadPresets();   // picks up curves saved from MAGE Orb
    std::vector<std::pair<juce::Component*, juce::String>> learnables();
    std::function<void()> onClose;

private:
    class PresetBox final : public juce::ComboBox
    {
    public:
        std::function<void()> onAboutToShow;
        void showPopup() override { if (onAboutToShow) onAboutToShow(); juce::ComboBox::showPopup(); }
    };
    void rebuildMenu();
    void load(int index);
    void step(int delta);
    void saveDialog();

    MageAudioProcessor& processor;
    mage::orb::CurveLibrary library;
    PresetBox presetBox;
    mage::ui::IconButton prevCurve { mage::ui::IconButton::Icon::previous, "Previous Orb preset" },
                         nextCurve { mage::ui::IconButton::Icon::next, "Next Orb preset" },
                         saveCurve { mage::ui::IconButton::Icon::save, "Save this curve as an Orb preset" },
                         deleteCurve { mage::ui::IconButton::Icon::trash, "Delete this Orb preset" };
    std::unique_ptr<juce::AlertWindow> dialog;
    juce::String lastLoaded, shownText;
    juce::TextButton back { "BACK TO AMP" };
    mage::ui::LedToggle on;
    mage::ui::ChoicePills place;
    mage::orb::View view;
};
