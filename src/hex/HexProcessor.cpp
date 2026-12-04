#include "hex/HexProcessor.h"
#include "hex/HexEditor.h"
#include "hex/HexPresets.h"

using namespace mage::hex;

const std::array<const char*, numLanes> HexAudioProcessor::laneIDs { "chop", "maw", "rust", "metal", "shatter", "echo" };

namespace
{
    juce::String percent(float v, int) { return juce::String(juce::roundToInt(v * 100.0f)) + "%"; }
    juce::String dbText(float v, int)  { return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB"; }
    juce::String plain(int v, int)     { return juce::String(v); }

    std::vector<std::pair<juce::String, float>> valuesOf(const Settings& s)
    {
        std::vector<std::pair<juce::String, float>> v;
        for (size_t k = 0; k < numLanes; ++k)
        {
            const juce::String id(HexAudioProcessor::laneIDs[k]);
            const auto& l = s.lanes[k];
            v.push_back({ id + "On", l.on ? 1.0f : 0.0f });
            v.push_back({ id + "Amount", l.amount });
            v.push_back({ id + "Slide", l.slide });
            v.push_back({ id + "Tone", l.tone });
            v.push_back({ id + "Steps", (float)l.length });
            v.push_back({ id + "Speed", (float)l.speed });
            for (size_t i = 0; i < maxSteps; ++i)
                v.push_back({ id + "Step" + juce::String((int)i + 1), l.steps[i] });
        }
        v.push_back({ "lock", (float)s.lock });
        v.push_back({ "echoTime", (float)s.echoTime });
        return v;
    }

    std::vector<mage::PresetManager::Factory> factoryPresets()
    {
        std::vector<mage::PresetManager::Factory> all;
        for (const auto& p : patches()) all.push_back({ p.name, valuesOf(p.settings) });
        return all;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout HexAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& first = patches().front().settings;
    const auto ranged = [](const String& id, const String& name, NormalisableRange<float> range, float def, String (*text)(float, int), bool automatable = true)
    {
        return std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, range, def,
                                                     AudioParameterFloatAttributes().withStringFromValueFunction(text).withAutomatable(automatable));
    };
    const char* const names[] = { "Chop", "Maw", "Rust", "Metal", "Shatter", "Echo" };
    const char* const tones[] = { "Hold", "Bite", "Bright", "Pitch", "Grit", "Repeats" };
    for (size_t k = 0; k < numLanes; ++k)
    {
        const String id(laneIDs[k]), name(names[k]);
        const auto& l = first.lanes[k];
        layout.add(std::make_unique<AudioParameterBool>(ParameterID { id + "On", 1 }, name + " On", l.on));
        layout.add(ranged(id + "Amount", name + " Amount", { 0.0f, 1.0f }, l.amount, percent));
        layout.add(ranged(id + "Slide", name + " Slide", { 0.0f, 1.0f }, l.slide, percent));
        layout.add(ranged(id + "Tone", name + " " + tones[k], { 0.0f, 1.0f }, l.tone, percent));
        layout.add(std::make_unique<AudioParameterInt>(ParameterID { id + "Steps", 1 }, name + " Steps", 1, maxSteps, l.length,
                                                       AudioParameterIntAttributes().withStringFromValueFunction(plain)));
        layout.add(std::make_unique<AudioParameterChoice>(ParameterID { id + "Speed", 1 }, name + " Speed",
            StringArray { "1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32" }, l.speed));
        // 96 of these would bury everything else in a host's automation list.
        for (int i = 0; i < maxSteps; ++i)
            layout.add(ranged(id + "Step" + String(i + 1), name + " Step " + String(i + 1), { 0.0f, 1.0f }, l.steps[(size_t)i], percent, false));
    }
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { "lock", 1 }, "Lock Back Together",
        StringArray { "Every bar", "Every 2 bars", "Every 4 bars", "Every 8 bars", "Never" }, first.lock));
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { "echoTime", 1 }, "Echo Time",
        StringArray { "1/16", "1/8 triplet", "1/8", "1/8 dotted", "1/4" }, first.echoTime));
    layout.add(ranged("mix", "Mix", { 0.0f, 1.0f }, 1.0f, percent));
    layout.add(ranged("output", "Output", { -18.0f, 12.0f }, 0.0f, dbText));
    // Only used when the host doesn't give a tempo, as in the app.
    layout.add(std::make_unique<AudioParameterInt>(ParameterID { "tempo", 1 }, "Tempo", 40, 260, 120,
                                                   AudioParameterIntAttributes().withStringFromValueFunction(plain).withAutomatable(false)));
    return layout;
}

HexAudioProcessor::HexAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, &undoManager, "MAGEHex", createLayout()),
      presets(state, undoManager, factoryPresets(), "Hex Presets"),
      midiLearn(*this, "HexMidiMap.xml")
{
    // These belong to the song, not to the sound.
    for (auto* id : { "mix", "output", "tempo" }) presets.excludeFromPresets(id);
    const auto raw = [this](const juce::String& id) { return state.getRawParameterValue(id); };
    for (size_t k = 0; k < numLanes; ++k)
    {
        const juce::String id(laneIDs[k]);
        auto& p = laneParams[k];
        p.on = raw(id + "On"); p.amount = raw(id + "Amount"); p.slide = raw(id + "Slide");
        p.tone = raw(id + "Tone"); p.length = raw(id + "Steps"); p.speed = raw(id + "Speed");
        for (size_t i = 0; i < maxSteps; ++i) p.steps[i] = raw(id + "Step" + juce::String((int)i + 1));
    }
    lock = raw("lock"); echoTime = raw("echoTime"); mix = raw("mix"); output = raw("output"); tempo = raw("tempo");
    midiLearn.loadDefault();
}

bool HexAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto simple = [](const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    return simple(in) && simple(out) && in.size() <= out.size();
}

void HexAudioProcessor::prepareToPlay(double newSampleRate, int)
{
    rate = newSampleRate;
    engine.prepare(rate);
    transport = {};
    quiet = (juce::int64)(3.0 * rate);
    setLatencySamples(Engine::latency);
}

Settings HexAudioProcessor::readSettings() const
{
    const auto whole = [](const std::atomic<float>* p, int lo, int hi) { return juce::jlimit(lo, hi, juce::roundToInt(p->load())); };
    Settings s;
    for (size_t k = 0; k < numLanes; ++k)
    {
        const auto& p = laneParams[k];
        auto& l = s.lanes[k];
        l.on = p.on->load() > 0.5f;
        l.length = whole(p.length, 1, maxSteps);
        l.speed = whole(p.speed, 0, numSpeeds - 1);
        l.amount = p.amount->load();
        l.slide = p.slide->load();
        l.tone = p.tone->load();
        for (size_t i = 0; i < maxSteps; ++i) l.steps[i] = p.steps[i]->load();
    }
    s.lock = whole(lock, 0, numLocks - 1);
    s.echoTime = whole(echoTime, 0, numEchoTimes - 1);
    s.mix = mix->load();
    s.output = juce::Decibels::decibelsToGain(output->load());
    return s;
}

void HexAudioProcessor::moveOn(double beats)
{
    transport.beat += beats;
    const double bars = std::floor((transport.beat - transport.barStart) / transport.beatsPerBar + 1.0e-9);
    transport.barStart += bars * transport.beatsPerBar;
}

void HexAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    midiLearn.process(midi);
    midi.clear();
    process(buffer, readSettings());
}

void HexAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    midi.clear();
    process(buffer, {});            // everything off: the input, as late as the host expects it
}

void HexAudioProcessor::process(juce::AudioBuffer<float>& buffer, const Settings& settings)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels();
    if (n == 0 || ins == 0 || outs == 0 || buffer.getNumChannels() < outs)
        return;

    bool playing = false, gotTempo = false;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            if (const auto t = position->getBpm(); t.hasValue() && *t > 10.0)
            {
                transport.bpm = *t;
                gotTempo = true;
            }
            if (const auto sig = position->getTimeSignature(); sig.hasValue() && sig->numerator > 0 && sig->denominator > 0)
                transport.beatsPerBar = sig->numerator * 4.0 / sig->denominator;
            // While the song plays the patterns follow it exactly. When it stops they run on by themselves.
            if (const auto beat = position->getPpqPosition(); position->getIsPlaying() && beat.hasValue() && std::isfinite(*beat)
                                                              && wrapperType != wrapperType_Standalone)
            {
                playing = true;
                transport.beat = *beat;
                const auto bar = position->getPpqPositionOfLastBarStart();
                transport.barStart = bar.hasValue() && *bar <= *beat && *beat - *bar < transport.beatsPerBar * 1.001
                                         ? *bar : std::floor(*beat / transport.beatsPerBar + 1.0e-9) * transport.beatsPerBar;
            }
        }
    gotTempo = gotTempo && wrapperType != wrapperType_Standalone;
    if (!gotTempo) transport.bpm = juce::jmax(20.0, (double)tempo->load());
    hostTempo.store(gotTempo);
    const double perSample = transport.bpm / (60.0 * rate);

    // With no song playing, the first note after a silence starts the patterns from the top.
    int first = n;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (int c = 0; c < ins; ++c) x = juce::jmax(x, std::abs(buffer.getSample(c, i)));
        peak = juce::jmax(peak, x);
        if (x <= 0.004f) { ++quiet; continue; }
        if (quiet > (juce::int64)(2.0 * rate) && first == n) first = i;
        quiet = 0;
    }
    if (ins == 1 && outs > 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, n);

    const auto run = [&](int from, int count)
    {
        if (count <= 0) return;
        engine.process(buffer.getWritePointer(0, from), outs > 1 ? buffer.getWritePointer(1, from) : nullptr, count, settings, transport);
        moveOn(count * perSample);
    };
    if (!playing && first < n)
    {
        run(0, first);
        transport.beat = transport.barStart = 0.0;
        run(first, n - first);
    }
    else
        run(0, n);

    running.store(playing || quiet < (juce::int64)(2.0 * rate));
    patternBeat.store(mage::hex::patternBeat(transport, settings.lock));
    shownBpm.store(transport.bpm);
    shownBeatsPerBar.store(transport.beatsPerBar);
    inputPeak.store(juce::jmax(peak, inputPeak.load() * 0.9f));
    outputPeak.store(juce::jmax(buffer.getMagnitude(0, n), outputPeak.load() * 0.9f));
}

void HexAudioProcessor::curse()
{
    juce::Random r;
    auto s = readSettings();
    if (std::none_of(s.lanes.begin(), s.lanes.end(), [](const LaneSettings& l) { return l.on; }))
        s.lanes[chop].on = s.lanes[maw].on = true;
    for (size_t k = 0; k < numLanes; ++k)
    {
        auto& l = s.lanes[k];
        if (!l.on) continue;
        constexpr int lengths[] = { 3, 5, 6, 7, 8, 9, 11, 13 }, speeds[] = { 1, 3, 3, 3, 2, 4 };
        l.length = lengths[r.nextInt(8)];
        l.speed = speeds[r.nextInt(6)];
        for (auto& v : l.steps)
            v = k == chop ? (r.nextFloat() < 0.62f ? (r.nextFloat() < 0.75f ? 1.0f : 0.6f) : 0.0f)
              : k == maw  ? 0.3f + 0.7f * r.nextFloat()
                          : r.nextFloat() < 0.3f ? 0.5f + 0.5f * r.nextFloat() : 0.0f;
        if (k == chop) l.steps[0] = 1.0f;
        if (k > maw && std::none_of(l.steps.begin(), l.steps.begin() + l.length, [](float v) { return v > 0.0f; }))
            l.steps[(size_t)r.nextInt(l.length)] = 0.9f;
    }
    state.copyState();                                  // anything still on its way belongs to the step before
    undoManager.beginNewTransaction("Curse it");
    for (const auto& [id, value] : valuesOf(s))
        if (auto* p = state.getParameter(id); p != nullptr && std::abs(p->convertTo0to1(value) - p->getValue()) > 1.0e-6f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(value));
            p->endChangeGesture();
        }
    state.copyState();
    undoManager.beginNewTransaction();
}

void HexAudioProcessor::getStateInformation(juce::MemoryBlock& data)
{
    auto tree = state.copyState();
    tree.removeChild(tree.getChildWithName(mage::MidiLearn::treeType), nullptr);
    tree.appendChild(midiLearn.toValueTree(), nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary(*xml, data);
}

void HexAudioProcessor::setStateInformation(const void* data, int size)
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

juce::AudioProcessorEditor* HexAudioProcessor::createEditor() { return new HexEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HexAudioProcessor(); }
