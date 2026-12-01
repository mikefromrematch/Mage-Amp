#pragma once
#include <JuceHeader.h>
#include "orb/OrbDSP.h"
#include "MidiLearn.h"
#include "PresetManager.h"

// MAGE Orb: the amp's 7-band graphic EQ as its own plugin (stereo).
class OrbAudioProcessor final : public juce::AudioProcessor
{
public:
    OrbAudioProcessor();
    ~OrbAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAGE Orb"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState state;
    mage::PresetManager presets;
    mage::MidiLearn midiLearn;
    mage::orb::SpectrumTap tap;
    std::atomic<float> outputPeak { 0.0f };

private:
    mage::orb::Equaliser eq;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OrbAudioProcessor)
};
