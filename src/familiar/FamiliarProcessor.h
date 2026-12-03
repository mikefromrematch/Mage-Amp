#pragma once
#include <JuceHeader.h>
#include "familiar/FamiliarDSP.h"
#include "MidiLearn.h"
#include "PresetManager.h"

// MAGE Familiar: a synth that follows the guitar, one note or power chord at a time.
// It listens to the track it's on, or to the sidechain if something is plugged into it.
class FamiliarAudioProcessor final : public juce::AudioProcessor,
                                     private juce::AudioProcessorValueTreeState::Listener,
                                     private juce::AsyncUpdater
{
public:
    FamiliarAudioProcessor();
    ~FamiliarAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAGE Familiar"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    // The LOWEST STRING choices run from E2 down to B0 (saved by number).
    static constexpr int highestLowest = 40, numLowest = 18;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState state;
    mage::PresetManager presets;
    mage::MidiLearn midiLearn;

    // For the window.
    std::atomic<int> heardNote { -1 }, picks { 0 };
    std::atomic<bool> heardChord { false }, usingSidechain { false };
    std::atomic<float> energy { 0.0f }, inputPeak { 0.0f }, outputPeak { 0.0f };

private:
    void parameterChanged(const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;                      // tuning and latency
    void updateLatency();
    int lowestNote() const;
    mage::familiar::Settings readSettings() const;

    // Never null. Replaced as a whole when the tuning changes, since getting one ready takes a while.
    std::unique_ptr<mage::familiar::Engine> engine { std::make_unique<mage::familiar::Engine>() };
    std::vector<float> listen;
    double rate = 0.0;
    int preparedLowest = 0;
    juce::int64 sidechainHold = 0;                          // samples left before an empty sidechain is ignored

    struct LayerParams { std::atomic<float> *on, *level, *tone, *pitch; };
    std::array<LayerParams, mage::familiar::numLayers> layerParams;
    std::atomic<float> *leash, *hunger, *glide, *linger, *drive, *wake, *guitar, *familiar, *follow, *lowest;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FamiliarAudioProcessor)
};
