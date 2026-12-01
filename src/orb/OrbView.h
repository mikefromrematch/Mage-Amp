#pragma once
#include <JuceHeader.h>
#include "orb/OrbDSP.h"
#include "ui/Widgets.h"

// The Orb's face, shared by the amp's overlay and the MAGE Orb plugin: a glowing sphere
// whose surface follows the EQ curve (lows at the bottom, highs at the top) and swirls
// with the audio, above a row of seven band faders and a level fader.
namespace mage::orb
{
// Vertical fader for one band. Right-clicks are left to the panel (MIDI Learn).
class Fader final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Fader(juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& caption, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void resized() override;
    void setAccent(juce::Colour a) { accent = a; repaint(); }
    juce::Slider& getSlider() { return slider; }

private:
    class Track final : public juce::Slider
    {
    public:
        explicit Track(Fader& f) : owner(f) {}
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent& e) override        { if (!e.mods.isPopupMenu()) Slider::mouseDown(e); }
        void mouseDrag(const juce::MouseEvent& e) override        { if (!e.mods.isPopupMenu()) Slider::mouseDrag(e); }
        void mouseUp(const juce::MouseEvent& e) override          { if (!e.mods.isPopupMenu()) Slider::mouseUp(e); }
        void mouseDoubleClick(const juce::MouseEvent& e) override { if (!e.mods.isPopupMenu()) Slider::mouseDoubleClick(e); }
        void mouseEnter(const juce::MouseEvent& e) override       { Slider::mouseEnter(e); owner.repaint(); }
        void mouseExit(const juce::MouseEvent& e) override        { Slider::mouseExit(e); owner.repaint(); }
    private:
        Fader& owner;
    };
    friend class Track;
    juce::String caption;
    juce::Colour accent;
    Track slider { *this };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// The sphere.
class Display final : public juce::Component, private juce::Timer
{
public:
    Display(juce::AudioProcessorValueTreeState&, SpectrumTap*);
    void paint(juce::Graphics&) override;

private:
    void timerCallback() override;
    juce::AudioProcessorValueTreeState& state;
    SpectrumTap* tap;
    juce::dsp::FFT fft { 11 };
    juce::dsp::WindowingFunction<float> window { 2048, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 4096> fftData {};
    std::array<float, 2048> history {};
    std::array<float, numBands> energy {};
    float loudness = 0.0f, phase = 0.0f;
};

class View final : public juce::Component
{
public:
    View(juce::AudioProcessorValueTreeState&, SpectrumTap*);
    void resized() override;
    void paint(juce::Graphics&) override;
    void applyTheme();
    std::vector<std::pair<juce::Component*, juce::String>> learnables();

private:
    juce::AudioProcessorValueTreeState& state;
    Display display;
    std::vector<std::unique_ptr<Fader>> faders;   // seven bands, then level
    juce::TextButton flat { "FLAT" };
};

// Colour of a band, from the warm lows to the bright highs (follows the theme).
juce::Colour bandColour(int band);
} // namespace mage::orb
