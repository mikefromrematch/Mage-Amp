#include "AttunerProcessor.h"
#include "AttunerEditor.h"

AttunerAudioProcessor::AttunerAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::mono(), true)
                         .withOutput("Output", juce::AudioChannelSet::mono(), true)),
      state(*this, nullptr, "MAGEAttuner", createLayout())
{
    mute = state.getRawParameterValue("mute");
}

juce::AudioProcessorValueTreeState::ParameterLayout AttunerAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { "tuning", 1 }, "Tuning",
                                                      mage::attuner::tuningLabels(), 0,
                                                      AudioParameterChoiceAttributes().withAutomatable(false)));
    layout.add(std::make_unique<AudioParameterInt>(ParameterID { "a4", 1 }, "Reference A4", 415, 466, 440,
                                                   AudioParameterIntAttributes()
                                                       .withAutomatable(false)
                                                       .withStringFromValueFunction([](int v, int) { return String(v) + " Hz"; })));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID { "mute", 1 }, "Mute", false));
    return layout;
}

bool AttunerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return out == in;
}

void AttunerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    tap.prepare(sampleRate);
    mono.setSize(1, juce::jmax(1, samplesPerBlock));
}

void AttunerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ins = getTotalNumInputChannels();
    for (int ch = ins; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear(ch, 0, n);

    if (ins > 0)
    {
        if (ins == 1)
            tap.push(buffer.getReadPointer(0), n);
        else
        {
            if (mono.getNumSamples() < n)
                mono.setSize(1, n, false, false, true);
            mono.copyFrom(0, 0, buffer, 0, 0, n);
            for (int ch = 1; ch < ins; ++ch)
                mono.addFrom(0, 0, buffer, ch, 0, n);
            mono.applyGain(0, 0, n, 1.0f / (float)ins);
            tap.push(mono.getReadPointer(0), n);
        }
    }

    // The standalone app is a listening tool: never send the guitar to the speakers.
    if (isStandalone() || mute->load() > 0.5f)
        buffer.clear();
}

juce::AudioProcessorEditor* AttunerAudioProcessor::createEditor()
{
    return new AttunerEditor(*this);
}

void AttunerAudioProcessor::getStateInformation(juce::MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary(*xml, data);
}

void AttunerAudioProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (tree.hasType(state.state.getType()))
            state.replaceState(tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AttunerAudioProcessor();
}
