#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/Widgets.h"

// The Cab Room: a full-panel view over the amp face for blending up to three
// cabinet slots and placing a mic in front of each one.

// Where the mic goes, in two parts. On top, the front of the cab with one speaker
// uncovered: drag the mic across it, from the dust cap in the middle out to the edge
// of the cone. Underneath, a side-view strip: drag the mic back from the grille, up to
// a foot away. Double-click either part to put that part back at the reference spot.
class MicPad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MicPad(juce::AudioProcessorValueTreeState&, int slot, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void setAccent(juce::Colour a) { accent = a; repaint(); }

private:
    enum class Zone { none, face, strip };
    juce::Rectangle<float> faceArea() const;
    juce::Rectangle<float> stripArea() const;
    juce::Point<float> speakerCentre() const;
    float speakerRadius() const;
    float micTravel() const { return speakerRadius() * 0.9f; }   // micX = 1 here
    juce::Rectangle<float> track() const;                        // distance strip travel
    Zone zoneAt(juce::Point<float>) const;
    void moveTo(Zone, juce::Point<float>);
    void paintFace(juce::Graphics&);
    void paintStrip(juce::Graphics&);

    juce::RangedAudioParameter* xParam = nullptr;
    juce::RangedAudioParameter* distParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> xAttach, distAttach;
    float micX = 0.0f, micDist = 0.0f;
    float angle = -0.785f;   // where on the speaker the mic sits (sound only depends on micX)
    Zone dragging = Zone::none;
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
