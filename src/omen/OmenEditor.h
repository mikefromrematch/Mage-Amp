#pragma once
#include <JuceHeader.h>
#include "omen/OmenProcessor.h"
#include "omen/OmenRender.h"
#include "ui/Widgets.h"

namespace omenui
{
juce::Colour typeColour(mage::omen::Type);
// The little picture of each type: a rising wedge, a fall, a burst, waves, climbing steps.
void drawTypeGlyph(juce::Graphics&, mage::omen::Type, juce::Rectangle<float>, juce::Colour);

// A pad: click to play it and show its controls.
class PadButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PadButton(OmenAudioProcessor&, int pad);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    void refresh(bool updateName);
    void setSelected(bool s) { if (selected != s) { selected = s; repaint(); } }
    std::function<void()> onSelect;
private:
    OmenAudioProcessor& processor;
    int pad;
    bool selected = false, held = false;
    float progress = -1.0f, glow = 0.0f;
    juce::String name;
    mage::omen::Type type = mage::omen::Type::riser;
};

// Draws the selected pad's sound. The sound is rendered on a background thread
// whenever its settings change.
class WaveView final : public juce::Component, private juce::Thread
{
public:
    explicit WaveView(OmenAudioProcessor&);
    ~WaveView() override;
    void setPad(int);
    void refresh();
    void paint(juce::Graphics&) override;
    bool isUpToDate() const { return shownVersion == wantedVersion; }
private:
    struct Picture { std::vector<float> peaks; double seconds = 0.0, peakSeconds = 0.0; int version = 0; };
    void run() override;
    OmenAudioProcessor& processor;
    int pad = 0;
    juce::String signature;
    juce::uint32 changedAt = 0;
    bool waiting = false;
    juce::CriticalSection lock;
    mage::omen::Settings jobSettings;
    mage::omen::Transport jobTransport;
    int jobPad = 0;
    std::atomic<int> jobVersion { 0 };
    Picture ready, shown;
    bool hasNew = false;
    int wantedVersion = 0, shownVersion = 0;
    float progress = -1.0f;
};

// Drag onto a track (or the desktop) to export a WAV; click to choose where to save it.
class DragTile final : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragTile(OmenAudioProcessor&, const juce::String& text, std::function<int()> padToExport);
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    static juce::String fileNameFor(const OmenAudioProcessor&, int pad);
    static juce::File exportTo(const OmenAudioProcessor&, int pad, const juce::File& file);
private:
    OmenAudioProcessor& processor;
    juce::String text;
    std::function<int()> which;
    bool dragging = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

// Rolls a new version of the selected pad's sound.
class ConjureButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ConjureButton();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    void refresh();                     // fades the flash
    std::function<void()> onClick;
private:
    float glow = 0.0f;
};

// How far CONJURE strays. Click for the next setting.
class StrengthTile final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StrengthTile(juce::AudioProcessorValueTreeState&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
private:
    int value = 0;
    juce::ParameterAttachment attachment;
};

// The little padlock on a control: CONJURE leaves it alone while it's closed.
class LockButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LockButton();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    void setLocked(bool);
    bool isLocked() const { return locked; }
    std::function<void(bool)> onChange;
private:
    bool locked = false;
};

// A menu that is brought up to date just before it opens.
class FreshBox final : public juce::ComboBox
{
public:
    std::function<void()> onAboutToShow;
    void showPopup() override { if (onAboutToShow) onAboutToShow(); juce::ComboBox::showPopup(); }
};

// Everything belonging to one pad. Rebuilt when another pad is selected.
class PadControls final : public juce::Component
{
public:
    PadControls(OmenAudioProcessor&, int pad);
    void resized() override;
    void refresh();
    std::vector<std::pair<juce::Component*, juce::String>> learnables();
    // Where the waveform goes (arps need a row of their own above it).
    juce::Rectangle<int> waveArea() const;
    std::function<void()> onLayoutChanged, onSaveSound, onDeleteSound;
private:
    void rebuildSoundList();
    void showType(mage::omen::Type);
    juce::Component& lockable(int which);     // the control a lock belongs to
    OmenAudioProcessor& processor;
    int pad;
    FreshBox soundBox;
    std::vector<juce::String> listedOwn;         // the user's sounds as last listed
    mage::ui::IconButton saveSound { mage::ui::IconButton::Icon::save, "Save this sound to your list" };
    mage::ui::IconButton deleteSound { mage::ui::IconButton::Icon::trash, "Delete this sound from your list" };
    mage::ui::ChoicePills type, length;
    mage::ui::Stepper tune, variation;
    std::array<std::unique_ptr<mage::ui::Knob>, mage::omen::numMacros> macros;
    mage::ui::Knob drive, filter, space, width, level, sub, subLength;
    std::array<LockButton, mage::omen::numLocks> locks;
    std::array<juce::ComboBox, 4> arpBoxes;      // synth, pattern, chord, rate
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> arpAttachments;
    mage::omen::Type shownType = mage::omen::Type::riser;
    std::unique_ptr<juce::ParameterAttachment> typeWatcher;
    juce::String shownName;
};

class Panel final : public juce::Component, public mage::ui::ThemeHolder
{
public:
    static constexpr int designWidth = 1180, designHeight = 790;
    Panel(OmenAudioProcessor&, bool standalone);
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void mouseDown(const juce::MouseEvent&) override;   // right-click a control: MIDI Learn
    bool keyStateChanged(bool) override;                // standalone: 1-8 play pads, Space builds, Esc stops
    bool keyPressed(const juce::KeyPress&) override;
    const mage::ui::Theme& getTheme() const override { return mage::ui::arcaneTheme(); }
    void selectPad(int);
    WaveView& waveView() { return wave; }

private:
    class BuildButton final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent& e) override { if (!e.mods.isPopupMenu() && onClick) onClick(); }
        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override  { repaint(); }
        void setProgress(float p) { if (p >= 0.0f || progress >= 0.0f) { progress = p; repaint(); } }
        std::function<void()> onClick;
    private:
        float progress = -1.0f;
    };

    void rebuildPresetList();
    void savePresetDialog();
    void saveSoundDialog(int pad);
    void deleteSoundDialog(int pad);
    void askForName(const juce::String& title, const juce::String& question, const juce::String& suggestion,
                    std::function<void(Panel&, const juce::String&)> onSave);
    void collectLearnables();
    void placeWave();
    void showMidiMenu(juce::Component&, const juce::String& paramID);
    void updateMidiHighlight();
    juce::Component* findLearnable(const juce::String& id) const;
    juce::Rectangle<int> boundsInPanel(const juce::Component&) const;
    juce::Rectangle<int> midiBadgeArea(const juce::Component&) const;
    juce::Rectangle<int> padArea() const     { return { 24, 104, 384, 520 }; }
    juce::Rectangle<int> controlArea() const { return { 424, 104, 732, 520 }; }
    juce::Rectangle<int> buildArea() const   { return { 24, 640, 732, 126 }; }
    juce::Rectangle<int> spaceArea() const   { return { 772, 640, 384, 126 }; }

    OmenAudioProcessor& processor;
    bool standalone;
    int selected = 0, tick = 0;
    std::array<std::unique_ptr<PadButton>, mage::omen::numPads> pads;
    std::unique_ptr<PadControls> controls;
    WaveView wave;
    DragTile exportPad, exportBuild;
    ConjureButton conjure;
    StrengthTile strength;
    BuildButton build;
    juce::TextButton stop { "STOP" };
    juce::ComboBox buildPad;
    std::array<juce::ComboBox, mage::omen::numHits> hits;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    mage::ui::Stepper key, tempo;
    mage::ui::Knob spaceSize, spaceTone, output;
    mage::ui::LevelMeter meter;
    juce::String shownTempo;

    FreshBox presetBox;
    mage::ui::IconButton prevPreset { mage::ui::IconButton::Icon::previous, "Previous kit" };
    mage::ui::IconButton nextPreset { mage::ui::IconButton::Icon::next, "Next kit" };
    mage::ui::IconButton savePreset { mage::ui::IconButton::Icon::save, "Save all eight pads as a kit" };
    mage::ui::IconButton deletePreset { mage::ui::IconButton::Icon::trash, "Delete your kit" };
    mage::ui::IconButton undo { mage::ui::IconButton::Icon::undo, "Undo" };
    mage::ui::IconButton redo { mage::ui::IconButton::Icon::redo, "Redo" };
    std::unique_ptr<juce::AlertWindow> saveDialog;       // kit or sound
    juce::String shownPreset;
    bool shownModified = false;
    std::array<bool, mage::omen::numPads + 2> keyDown {};

    std::vector<std::pair<juce::Component*, juce::String>> learnables;
    juce::String highlightParam, flashParam;
    juce::Rectangle<int> highlightArea;
    int flashFrames = 0;
};
} // namespace omenui

class OmenEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OmenEditor(OmenAudioProcessor&);
    ~OmenEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    omenui::Panel& getPanel() { return panel; }

private:
    void timerCallback() override;
    OmenAudioProcessor& omen;
    mage::ui::MageLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    omenui::Panel panel;
};
