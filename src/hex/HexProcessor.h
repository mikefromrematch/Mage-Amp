#pragma once
#include <JuceHeader.h>
#include "hex/HexDSP.h"
#include "MidiLearn.h"
#include "PresetManager.h"

// MAGE Hex: six effects, each played by its own step pattern, locked to the song.
class HexAudioProcessor final : public juce::AudioProcessor
{
public:
    HexAudioProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAGE Hex"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    // Parameter names: "chop", "maw", ... and then "On", "Amount", "Slide", "Tone", "Steps", "Speed" or "Step1" to "Step16".
    static const std::array<const char*, mage::hex::numLanes> laneIDs;

    // New patterns for every curse that's on, as one step to undo. Message thread.
    void curse();
    mage::hex::Settings readSettings() const;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState state;
    mage::PresetManager presets;
    mage::MidiLearn midiLearn;

    // For the window.
    std::atomic<double> patternBeat { 0.0 }, shownBpm { 120.0 }, shownBeatsPerBar { 4.0 };
    std::atomic<bool> hostTempo { false }, running { false };      // running: the song is playing, or there's sound coming in
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

private:
    void process(juce::AudioBuffer<float>&, const mage::hex::Settings&);
    void moveOn(double beats);

    mage::hex::Engine engine;
    mage::hex::Transport transport;
    double rate = 48000.0;
    juce::int64 quiet = 0;                                          // samples since something last came in

    struct LaneParams
    {
        std::atomic<float> *on, *amount, *slide, *tone, *length, *speed;
        std::array<std::atomic<float>*, mage::hex::maxSteps> steps;
    };
    std::array<LaneParams, mage::hex::numLanes> laneParams;
    std::atomic<float> *lock, *echoTime, *mix, *output, *tempo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HexAudioProcessor)
};
