#pragma once
#include <JuceHeader.h>
#include "TunerEngine.h"

// MAGE Attuner: guitar/bass tuner. In a DAW it passes the signal through (or mutes it,
// like a tuner pedal); the standalone app never outputs sound, it only listens.
class AttunerAudioProcessor final : public juce::AudioProcessor
{
public:
    AttunerAudioProcessor();
    ~AttunerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAGE Attuner"; }
    bool acceptsMidi() const override { return false; }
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
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    juce::AudioProcessorValueTreeState state;
    mage::attuner::InputTap tap;
    mage::attuner::Engine engine;   // message thread only

private:
    std::atomic<float>* mute = nullptr;
    juce::AudioBuffer<float> mono;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AttunerAudioProcessor)
};
