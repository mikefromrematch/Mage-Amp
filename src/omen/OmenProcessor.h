#pragma once
#include <JuceHeader.h>
#include "omen/OmenSounds.h"
#include "MidiLearn.h"
#include "PresetManager.h"

namespace mage::omen
{
// Parameter IDs. Each pad has its own set: "p1Type", "p1Macro3", ...
inline juce::String padID(int pad, const char* what) { return "p" + juce::String(pad + 1) + what; }
inline juce::String macroID(int pad, int m)          { return padID(pad, "Macro") + juce::String(m + 1); }
inline juce::String hitID(int h)                     { return "hit" + juce::String(h + 1); }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
std::vector<PresetManager::Factory> factoryKits();

// Pads play from C1 (MIDI note 36) up; the note after the last pad is Build and hit.
constexpr int firstNote = 36, buildNote = firstNote + numPads;
inline juce::String noteName(int note) { return juce::MidiMessage::getMidiNoteName(note, true, true, 3); }
} // namespace mage::omen

// MAGE Omen: cinematic FX instrument (risers, drops, impacts, atmospheres, arps).
class OmenAudioProcessor final : public juce::AudioProcessor
{
public:
    OmenAudioProcessor();
    ~OmenAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAGE Omen"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // From the window (message thread).
    void playPad(int pad)    { padOn[(size_t)pad].store(true); }
    void releasePad(int pad) { padOff[(size_t)pad].store(true); }
    void playBuild()         { buildOn.store(true); }
    void stopAll()           { stopRequested.store(true); }

    // Puts one of the built-in sounds on a pad (one undo step).
    void loadSound(int pad, int sound);
    // The sound a pad was last loaded with, and whether it has been changed since.
    int soundOn(int pad) const;
    bool soundEdited(int pad) const;
    juce::String padName(int pad) const;

    // The knobs as the engine wants them. Safe on any thread.
    mage::omen::Settings readSettings() const;
    // The tempo in use: the host's, or the TEMPO control when there isn't one.
    mage::omen::Transport currentTransport() const;
    bool hasHostTempo() const { return hostTempo.load(); }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState state;
    mage::PresetManager presets;
    mage::MidiLearn midiLearn;

    std::atomic<float> outputPeak { 0.0f };
    struct PadView { std::atomic<float> progress { -1.0f }, level { 0.0f }; std::atomic<bool> held { false }; };
    std::array<PadView, mage::omen::numPads> padView;
    std::atomic<float> buildProgress { -1.0f };

private:
    struct PadParams
    {
        std::atomic<float> *type, *length, *tune, *variation, *drive, *filter, *space, *width, *level, *sound,
                           *sub, *subLength, *arpSynth, *arpPattern, *arpChord, *arpRate;
        std::array<std::atomic<float>*, mage::omen::numMacros> macro;
    };
    std::array<PadParams, mage::omen::numPads> padParams;
    std::atomic<float> *keyParam, *tempoParam, *sizeParam, *toneParam, *outputParam, *buildParam;
    std::array<std::atomic<float>*, mage::omen::numHits> hitParams;

    mage::omen::Engine engine;
    std::array<std::atomic<bool>, mage::omen::numPads> padOn {}, padOff {};
    std::atomic<bool> buildOn { false }, stopRequested { false }, hostTempo { false };
    std::atomic<double> bpm { 120.0 }, beatsPerBar { 4.0 };
    bool wasPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OmenAudioProcessor)
};
