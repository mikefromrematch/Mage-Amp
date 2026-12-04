#pragma once
#include <JuceHeader.h>
#include "familiar/FamiliarProcessor.h"
#include "ui/Widgets.h"

namespace familiarui
{
// The cat. Its pupils open with every pick and narrow as the note dies away, and it dozes when nothing plays.
class CatView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void paint(juce::Graphics&) override;
    void update(int picks, float energy, bool awake);
private:
    int seenPicks = 0;
    float open = 0.0f, wide = 0.0f, glow = 0.0f;
    float shownOpen = 0.0f, shownWide = 0.0f, shownGlow = 0.0f;         // as last drawn
    juce::Image face, halo;
    // Where the eyes are in the painting, as parts of its size (assets/brand/brush_symbols.py).
    static constexpr float eyeX[] = { 0.3527f, 0.6490f }, eyeY = 0.4428f;
    juce::Rectangle<float> facePlace() const;
};

// What it has heard in the last few seconds, as notes rising and falling.
class TrailView final : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void push(int note, bool chord);
private:
    static constexpr int length = 100;
    struct Moment { int note = -1; bool chord = false; };
    std::array<Moment, length> moments;
    float low = 33.0f, high = 45.0f;
    bool empty = true;
};

// One layer of the synth: its switch, where it plays, its level and its character.
class LayerView final : public juce::Component
{
public:
    LayerView(juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name, const juce::String& toneName, juce::Colour);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    mage::ui::LedToggle on;
    juce::ComboBox interval;
    mage::ui::Knob level, tone;
    const juce::String id;
private:
    juce::Colour colour;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    bool wasOn = true;
};

class Panel final : public juce::Component, public mage::ui::ThemeHolder
{
public:
    static constexpr int designWidth = 1000, designHeight = 744;
    explicit Panel(FamiliarAudioProcessor&);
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

    FamiliarAudioProcessor& processor;
    void paintBackdrop(juce::Graphics&);
    juce::Image backdrop;
    CatView cat;
    TrailView trail;
    std::vector<std::unique_ptr<LayerView>> layers;
    std::vector<std::unique_ptr<mage::ui::Knob>> knobs;
    mage::ui::ChoicePills follow;
    juce::ComboBox lowest;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lowestAttachment;
    mage::ui::LevelMeter inMeter, outMeter;
    int shownNote = -1, lastNote = -1, frame = 0;
    bool shownChord = false, shownSide = false;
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
} // namespace familiarui

class FamiliarEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FamiliarEditor(FamiliarAudioProcessor&);
    ~FamiliarEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    FamiliarAudioProcessor& familiar;
    mage::ui::MageLookAndFeel lookAndFeel;
    familiarui::Panel panel;
    juce::TooltipWindow tooltips { this, 600 };
};
