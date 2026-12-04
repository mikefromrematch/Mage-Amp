#pragma once
#include <JuceHeader.h>
#include "hex/HexProcessor.h"
#include "ui/Widgets.h"

namespace hexui
{
struct LaneLook { const char *name, *what, *tone, *toneTip; juce::uint32 colour; };
extern const std::array<LaneLook, mage::hex::numLanes> looks;
inline juce::Colour laneColour(int lane) { return juce::Colour(looks[(size_t)lane].colour); }

// What the window shows at one moment.
struct Moment
{
    mage::hex::Settings settings;
    int selected = 0;
    bool running = false;
    double beat = 0.0, lockLength = 0.0;
    int step(int lane) const;                   // -1: not going
    double round(int lane) const;               // how far round its pattern, 0..1
};

// All six patterns as rings inside the painted hexagon. Click one to edit it.
class RingsView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void update(const Moment&, bool changed);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    std::function<void(int)> onSelect;
private:
    juce::Point<float> centre() const;
    float radius() const;                       // of the painted hexagon, to its corners
    float ringRadius(int lane) const;
    juce::Point<float> onRing(int lane, double round) const;
    juce::Path segment(int lane, int step) const;
    float thickness(float value) const;
    void paintRings(juce::Graphics&);
    Moment shown;
    float flash = 0.0f;
    juce::Image frame, rings;
};

// The selected curse's steps. Drag to draw.
class StepsView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepsView(HexAudioProcessor& p) : hex(p) {}
    ~StepsView() override { finish(); }
    void update(const Moment&, bool changed);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { finish(); }
private:
    void draw(juce::Point<float>);
    void finish();
    HexAudioProcessor& hex;
    Moment shown;
    int lane = -1, last = -1;                   // while drawing
    float lastValue = 0.0f;
    juce::Array<juce::AudioProcessorParameter*> touched;
};

// One curse at the bottom: its switch and a small picture of its pattern.
class LaneCard final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LaneCard(juce::AudioProcessorValueTreeState&, int lane);
    void update(const Moment&, bool changed);
    void paint(juce::Graphics&) override;
    void resized() override { on.setBounds(10, 8, 30, 28); }
    void mouseDown(const juce::MouseEvent& e) override { if (!e.mods.isPopupMenu() && onSelect) onSelect(); }
    std::function<void()> onSelect;
    mage::ui::LedToggle on;
private:
    juce::Rectangle<float> bars() const { return { 14.0f, 42.0f, (float)getWidth() - 28.0f, 30.0f }; }
    const int lane;
    Moment shown;
    juce::Image panel;
};

class CurseButton final : public juce::Button
{
public:
    CurseButton() : juce::Button("Curse it") {}
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
};

class Panel final : public juce::Component, public mage::ui::ThemeHolder
{
public:
    static constexpr int designWidth = 1000, designHeight = 764;
    explicit Panel(HexAudioProcessor&);
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void mouseDown(const juce::MouseEvent&) override;   // right-click a control: MIDI Learn
    const mage::ui::Theme& getTheme() const override { return mage::ui::arcaneTheme(); }

private:
    using BoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    class PresetBox final : public juce::ComboBox
    {
    public:
        std::function<void()> onAboutToShow;
        void showPopup() override { if (onAboutToShow) onAboutToShow(); juce::ComboBox::showPopup(); }
    };
    // The controls of one curse. Only the selected one's are visible.
    struct LaneControls
    {
        std::unique_ptr<mage::ui::Stepper> length;
        std::unique_ptr<juce::ComboBox> speed;
        std::unique_ptr<BoxAttachment> speedAttachment;
        std::unique_ptr<mage::ui::Knob> amount, slide, tone;
    };

    void select(int lane);
    void fill(juce::ComboBox&, const juce::String& paramID, std::unique_ptr<BoxAttachment>&);
    juce::String explanation(const mage::hex::Settings&) const;
    void paintBackdrop(juce::Graphics&);
    void rebuildPresetList();
    void savePresetDialog();
    void showMidiMenu(juce::Component&, const juce::String& paramID);
    void updateMidiHighlight();
    juce::Component* findLearnable(const juce::String& id) const;
    juce::Rectangle<int> boundsInPanel(const juce::Component&) const;
    juce::Rectangle<int> midiBadgeArea(const juce::Component&) const;

    HexAudioProcessor& hex;
    juce::Image backdrop;
    Moment now;
    bool first = true;
    RingsView rings;
    StepsView steps;
    std::array<LaneControls, mage::hex::numLanes> controls;
    std::array<std::unique_ptr<LaneCard>, mage::hex::numLanes> cards;
    juce::ComboBox lock, echoTime;
    std::unique_ptr<BoxAttachment> lockAttachment, echoTimeAttachment;
    mage::ui::Stepper tempo;
    mage::ui::Knob mix, output;
    mage::ui::LevelMeter inMeter, outMeter;
    CurseButton curse;
    juce::String shownText, shownTempo;
    int frame = 0;

    PresetBox presetBox;
    mage::ui::IconButton undo { mage::ui::IconButton::Icon::undo, "Undo" };
    mage::ui::IconButton redo { mage::ui::IconButton::Icon::redo, "Redo" };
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
} // namespace hexui

class HexEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HexEditor(HexAudioProcessor&);
    ~HexEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { panel.refresh(); }
    HexAudioProcessor& hex;
    mage::ui::MageLookAndFeel lookAndFeel;
    hexui::Panel panel;
    juce::TooltipWindow tooltips { this, 600 };
};
