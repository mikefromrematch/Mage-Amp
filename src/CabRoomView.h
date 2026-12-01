#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/Widgets.h"

// The Cab Room: a full-panel view over the amp face for blending up to three
// cabinet slots and placing a mic in front of each one.

// Side view of a speaker with a mic you drag around: up and down moves it from the
// dust cap to the edge of the cone, left and right moves it closer or further back.
class MicPad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MicPad(juce::AudioProcessorValueTreeState&, int slot, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void setAccent(juce::Colour a) { accent = a; repaint(); }

private:
    juce::Rectangle<float> field() const;   // where the mic can go
    juce::Point<float> micPoint() const;
    void moveTo(juce::Point<float>);
    juce::RangedAudioParameter* xParam = nullptr;
    juce::RangedAudioParameter* distParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> xAttach, distAttach;
    float micX = 0.0f, micDist = 0.0f;
    bool dragging = false;
    juce::Colour accent;
};

class CabSlotView final : public juce::Component
{
public:
    CabSlotView(MageAudioProcessor&, int slot, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();   // ~30 Hz from the editor while the Cab Room is open
    void setAccent(juce::Colour);
    // The controls that can be MIDI-learned, with their parameter IDs.
    std::vector<std::pair<juce::Component*, juce::String>> learnables();

private:
    void chooseIR();
    juce::Rectangle<float> screenArea() const;

    MageAudioProcessor& processor;
    const int slot;
    juce::Colour accent;
    mage::ui::LedToggle on;
    juce::TextButton solo { "SOLO" }, load { "LOAD IR" }, builtIn { "BUILT-IN" };
    mage::ui::IconButton prevIR { mage::ui::IconButton::Icon::previous, "Previous IR in this folder" },
                         nextIR { mage::ui::IconButton::Icon::next, "Next IR in this folder" };
    MicPad pad;
    mage::ui::Knob level, pan, delay;
    mage::ui::LedToggle invert;
    std::unique_ptr<juce::FileChooser> chooser;
    int shownVersion = -1;
    bool shownSolo = false;
    juce::String irName;
    bool usesIR = false, missing = false;
};

class CabRoomView final : public juce::Component
{
public:
    explicit CabRoomView(MageAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void applyTheme();   // after the amp channel (and so the palette) changes
    std::vector<std::pair<juce::Component*, juce::String>> learnables();
    std::function<void()> onClose;

private:
    MageAudioProcessor& processor;
    juce::TextButton back { "BACK TO AMP" }, align { "AUTO-ALIGN" };
    std::array<std::unique_ptr<CabSlotView>, mage::cab::numSlots> slots;
};
