#include "orb/OrbProcessor.h"
#include "orb/OrbEditor.h"
#include "orb/OrbPresets.h"

juce::AudioProcessorValueTreeState::ParameterLayout OrbAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    mage::orb::addParameters(layout, false, true);
    return layout;
}

OrbAudioProcessor::OrbAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, &undoManager, "MAGEOrb", createLayout()),
      presets(state, undoManager, mage::orb::factoryPresets(), mage::orb::presetFolderName()),
      midiLearn(*this, "OrbMidiMap.xml")
{
    midiLearn.loadDefault();
}

bool OrbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return in.size() <= out.size();
}

void OrbAudioProcessor::prepareToPlay(double sampleRate, int)
{
    eq.prepare(sampleRate, 2);
    tap.setSampleRate(sampleRate);
}

void OrbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midiLearn.process(midi);
    midi.clear();

    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, n);
    const int chans = juce::jmin(2, numOut, buffer.getNumChannels());
    if (chans == 0 || n == 0)
        return;

    eq.set(mage::orb::readSettings(state), true);
    eq.process(buffer.getArrayOfWritePointers(), chans, n);
    tap.push(buffer.getReadPointer(0), chans > 1 ? buffer.getReadPointer(1) : nullptr, n);

    float peak = 0.0f;
    for (int ch = 0; ch < chans; ++ch)
        peak = juce::jmax(peak, buffer.getMagnitude(ch, 0, n));
    outputPeak.store(juce::jmax(peak, outputPeak.load() * 0.9f));
}

void OrbAudioProcessor::getStateInformation(juce::MemoryBlock& data)
{
    auto tree = state.copyState();
    tree.removeChild(tree.getChildWithName(mage::MidiLearn::treeType), nullptr);
    tree.appendChild(midiLearn.toValueTree(), nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary(*xml, data);
}

void OrbAudioProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (!tree.hasType(state.state.getType()))
            return;
        if (const auto map = tree.getChildWithName(mage::MidiLearn::treeType); map.isValid())
        {
            midiLearn.fromValueTree(map);
            tree.removeChild(map, nullptr);
        }
        state.replaceState(tree);
    }
}

juce::AudioProcessorEditor* OrbAudioProcessor::createEditor() { return new OrbEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OrbAudioProcessor(); }
