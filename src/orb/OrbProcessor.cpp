#include "orb/OrbProcessor.h"
#include "orb/OrbEditor.h"

namespace
{
    // Band gains for 100, 200, 400, 800, 1.6k, 3.2k and 6.4k, then level.
    mage::PresetManager::Factory curve(const juce::String& name, std::array<float, mage::orb::numBands> db, float level = 0.0f)
    {
        mage::PresetManager::Factory f { name, {} };
        for (int b = 0; b < mage::orb::numBands; ++b)
            f.values.push_back({ mage::orb::bandID(b), db[(size_t)b] });
        f.values.push_back({ mage::orb::levelID(), level });
        return f;
    }

    std::vector<mage::PresetManager::Factory> orbPresets()
    {
        return {
            curve("Flat", { 0, 0, 0, 0, 0, 0, 0 }),
            curve("Mid Focus", { -3, -1, 2, 5, 3, 0, -2 }, 1.0f),
            curve("Solo Lift", { -2, 0, 3, 6, 4, 1, -1 }, 4.0f),
            curve("Scooped", { 3, 1, -2, -6, -3, 2, 3 }, 1.5f),
            curve("Tight Low End", { -8, -3, 0, 1, 0, 0, 0 }),
            curve("Tame the Fizz", { 0, 0, 0, 0, 0, -4, -9 }),
            curve("Glass Clean", { -2, -2, -1, 0, 1, 3, 4 }),
            curve("Doom Weight", { 4, 3, 0, -2, -1, -3, -6 }, -1.0f),
        };
    }
}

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
      presets(state, undoManager, orbPresets(), "Orb Presets"),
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
