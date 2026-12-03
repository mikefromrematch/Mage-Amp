#include "familiar/FamiliarProcessor.h"
#include "familiar/FamiliarEditor.h"
#include "familiar/FamiliarPresets.h"

using namespace mage::familiar;

namespace
{
    const char* const layerIDs[] = { "sub", "growl", "strings", "haunt" };

    juce::String percent(float v, int) { return juce::String(juce::roundToInt(v * 100.0f)) + "%"; }
    juce::String ms(float v, int)      { return v < 999.5f ? juce::String(juce::roundToInt(v)) + " ms" : juce::String(v / 1000.0f, 1) + " s"; }
    juce::String dbText(float v, int)  { return v <= -47.9f ? juce::String("OFF") : (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB"; }
    juce::String wakeText(float v, int) { return juce::String(juce::roundToInt(v)) + " dB"; }
    float gainOf(float db)             { return db <= -47.9f ? 0.0f : juce::Decibels::decibelsToGain(db); }

    juce::StringArray lowestNames()
    {
        juce::StringArray names;
        for (int i = 0; i < FamiliarAudioProcessor::numLowest; ++i)
        {
            const int n = FamiliarAudioProcessor::highestLowest - i;
            auto name = juce::MidiMessage::getMidiNoteName(n, true, true, 4);
            if (n == 40) name << "  (standard)";
            if (n == 38) name << "  (drop D)";
            if (n == 36) name << "  (drop C)";
            if (n == 35) name << "  (drop B, 7-string)";
            if (n == 33) name << "  (drop A)";
            if (n == 30) name << "  (8-string)";
            if (n == 28) name << "  (drop E, bass)";
            if (n == 26) name << "  (drop D bass)";
            if (n == 23) name << "  (5-string bass)";
            names.add(name);
        }
        return names;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout FamiliarAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto ranged = [&](const String& id, const String& name, NormalisableRange<float> range, float def, String (*text)(float, int))
    {
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, range, def,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction(text)));
    };
    const auto skewed = [](float lo, float hi, float centre) { NormalisableRange<float> r(lo, hi); r.setSkewForCentre(centre); return r; };

    const char* const names[] = { "Sub", "Growl", "Strings", "Haunt" };
    const char* const tones[] = { "Weight", "Bite", "Swell", "Metal" };
    const float levels[] = { 0.75f, 0.70f, 0.50f, 0.40f }, tone[] = { 0.35f, 0.55f, 0.40f, 0.60f };
    const int pitches[] = { 1, 2, 4, 4 };
    for (int i = 0; i < numLayers; ++i)
    {
        const String id(layerIDs[i]), name(names[i]);
        layout.add(std::make_unique<AudioParameterBool>(ParameterID { id + "On", 1 }, name + " On", i < 2));
        ranged(id + "Level", name + " Level", { 0.0f, 1.0f }, levels[i], percent);
        ranged(id + "Tone", name + " " + tones[i], { 0.0f, 1.0f }, tone[i], percent);
        layout.add(std::make_unique<AudioParameterChoice>(ParameterID { id + "Pitch", 1 }, name + " Pitch",
            StringArray { "2 oct down", "Octave down", "Same note", "Fifth up", "Octave up", "Oct + fifth", "2 oct up" }, pitches[i]));
    }
    ranged("leash", "Leash", { 0.0f, 1.0f }, 0.8f, percent);
    ranged("hunger", "Hunger", { 0.0f, 1.0f }, 0.6f, percent);
    ranged("glide", "Glide", skewed(0.0f, 600.0f, 80.0f), 3.0f, ms);
    ranged("linger", "Linger", skewed(15.0f, 5000.0f, 400.0f), 70.0f, ms);
    ranged("drive", "Drive", { 0.0f, 1.0f }, 0.35f, percent);
    ranged("wake", "Wake", { -70.0f, -25.0f }, -50.0f, wakeText);
    ranged("guitar", "Guitar", { -48.0f, 6.0f }, 0.0f, dbText);
    ranged("familiar", "Familiar", { -48.0f, 6.0f }, -7.5f, dbText);
    // Changing either of these interrupts the sound for a moment, so hosts don't offer them for automation.
    const auto fixed = AudioParameterChoiceAttributes().withAutomatable(false);
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { "follow", 1 }, "Follow", StringArray { "Live", "Mix" }, 0, fixed));
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { "lowest", 1 }, "Lowest String", lowestNames(), highestLowest - 33, fixed));
    return layout;
}

FamiliarAudioProcessor::FamiliarAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain", juce::AudioChannelSet::mono(), false)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, &undoManager, "MAGEFamiliar", createLayout()),
      presets(state, undoManager, factoryPresets(), "Familiar Presets"),
      midiLearn(*this, "FamiliarMidiMap.xml")
{
    // These belong to the guitar and the song, not to the sound.
    for (auto* id : { "lowest", "follow", "guitar", "wake" }) presets.excludeFromPresets(id);
    const auto raw = [this](const juce::String& id) { return state.getRawParameterValue(id); };
    for (int i = 0; i < numLayers; ++i)
    {
        const juce::String id(layerIDs[i]);
        layerParams[(size_t)i] = { raw(id + "On"), raw(id + "Level"), raw(id + "Tone"), raw(id + "Pitch") };
    }
    leash = raw("leash"); hunger = raw("hunger"); glide = raw("glide"); linger = raw("linger"); drive = raw("drive"); wake = raw("wake");
    guitar = raw("guitar"); familiar = raw("familiar"); follow = raw("follow"); lowest = raw("lowest");
    state.addParameterListener("follow", this);
    state.addParameterListener("lowest", this);
    midiLearn.loadDefault();
}

FamiliarAudioProcessor::~FamiliarAudioProcessor()
{
    state.removeParameterListener("follow", this);
    state.removeParameterListener("lowest", this);
    cancelPendingUpdate();
}

bool FamiliarAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto simple = [](const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    if (!simple(in) || !simple(out) || in.size() > out.size())
        return false;
    const auto side = layouts.getChannelSet(true, 1);
    return side.isDisabled() || simple(side);
}

int FamiliarAudioProcessor::lowestNote() const
{
    return highestLowest - juce::jlimit(0, numLowest - 1, juce::roundToInt(lowest->load()));
}

void FamiliarAudioProcessor::updateLatency()
{
    if (rate > 0.0)
        setLatencySamples(follow->load() > 0.5f ? Engine::latencyFor(rate) : 0);
}

void FamiliarAudioProcessor::prepareToPlay(double newSampleRate, int samplesPerBlock)
{
    rate = newSampleRate;
    preparedLowest = lowestNote();
    engine->prepare(rate, preparedLowest);
    listen.assign((size_t)juce::jmax(1, samplesPerBlock), 0.0f);
    sidechainHold = 0;
    updateLatency();
}

void FamiliarAudioProcessor::handleAsyncUpdate()
{
    updateLatency();
    if (rate > 0.0 && lowestNote() != preparedLowest)
    {
        preparedLowest = lowestNote();
        auto next = std::make_unique<Engine>();
        next->prepare(rate, preparedLowest);
        const juce::ScopedLock hold(getCallbackLock());
        std::swap(engine, next);
    }
}

Settings FamiliarAudioProcessor::readSettings() const
{
    Settings s;
    for (size_t i = 0; i < numLayers; ++i)
    {
        const auto& p = layerParams[i];
        s.layers[i] = { p.on->load() > 0.5f, p.level->load(), p.tone->load(), juce::jlimit(0, numIntervals - 1, juce::roundToInt(p.pitch->load())) };
    }
    s.leash = leash->load();
    s.hunger = hunger->load();
    s.glideMs = glide->load();
    s.lingerMs = linger->load();
    s.drive = drive->load();
    s.wakeDb = wake->load();
    s.guitar = gainOf(guitar->load());
    s.familiar = gainOf(familiar->load());
    s.mix = follow->load() > 0.5f;
    return s;
}

void FamiliarAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midiLearn.process(midi);
    midi.clear();

    const int n = buffer.getNumSamples();
    auto main = getBusBuffer(buffer, true, 0);
    auto out = getBusBuffer(buffer, false, 0);
    const int ins = main.getNumChannels(), outs = out.getNumChannels();
    if (n == 0 || ins == 0 || outs == 0)
        return;
    const auto settings = readSettings();

    juce::AudioBuffer<float> side;
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled())
        side = getBusBuffer(buffer, true, 1);
    // Many hosts switch the sidechain on with nothing plugged into it, so it only counts once there's sound in it.
    if (side.getNumChannels() > 0 && side.getMagnitude(0, n) > 1.0e-5f)
        sidechainHold = (juce::int64)(10.0 * rate);
    else
        sidechainHold = juce::jmax((juce::int64)0, sidechainHold - n);
    const bool sidechained = side.getNumChannels() > 0 && sidechainHold > 0;
    usingSidechain.store(sidechained);
    const auto& heard = sidechained ? side : main;

    // Hosts may send more than they said they would.
    const int most = (int)listen.size();
    float in = 0.0f;
    for (int start = 0; start < n; start += most)
    {
        const int m = juce::jmin(most, n - start);
        const float* a = heard.getReadPointer(0, start);
        const float* b = heard.getNumChannels() > 1 ? heard.getReadPointer(1, start) : nullptr;
        for (int i = 0; i < m; ++i)
        {
            listen[(size_t)i] = b != nullptr ? 0.5f * (a[i] + b[i]) : a[i];
            in = juce::jmax(in, std::abs(listen[(size_t)i]));
        }
        if (ins == 1 && outs > 1)
            out.copyFrom(1, start, out, 0, start, m);
        engine->process(listen.data(), out.getWritePointer(0, start), outs > 1 ? out.getWritePointer(1, start) : nullptr, m, settings);
    }

    heardNote.store(engine->heardNote());
    heardChord.store(engine->heardChord());
    picks.store(engine->picks());
    energy.store((float)engine->energy());
    inputPeak.store(juce::jmax(in, inputPeak.load() * 0.9f));
    outputPeak.store(juce::jmax(out.getMagnitude(0, n), outputPeak.load() * 0.9f));
}

void FamiliarAudioProcessor::getStateInformation(juce::MemoryBlock& data)
{
    auto tree = state.copyState();
    tree.removeChild(tree.getChildWithName(mage::MidiLearn::treeType), nullptr);
    tree.appendChild(midiLearn.toValueTree(), nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary(*xml, data);
}

void FamiliarAudioProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (!tree.hasType(state.state.getType()))
            return;
        const auto map = tree.getChildWithName(mage::MidiLearn::treeType);
        if (map.isValid())
        {
            midiLearn.fromValueTree(map);
            tree.removeChild(map, nullptr);
        }
        state.replaceState(tree);
    }
}

juce::AudioProcessorEditor* FamiliarAudioProcessor::createEditor() { return new FamiliarEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FamiliarAudioProcessor(); }
