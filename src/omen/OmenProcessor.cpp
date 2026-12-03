#include "omen/OmenProcessor.h"
#include "omen/OmenEditor.h"

using namespace mage::omen;

namespace mage::omen
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto choice = [&](const String& id, const String& name, const StringArray& options, int def)
    { layout.add(std::make_unique<AudioParameterChoice>(ParameterID { id, 1 }, name, options, def)); };
    const auto ranged = [&](const String& id, const String& name, NormalisableRange<float> range, float def,
                            std::function<String(float, int)> text)
    {
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, range, def,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction(std::move(text))));
    };
    const auto percent = [](float v, int) { return String(roundToInt(v * 100.0f)) + " %"; };
    const auto db = [](float v, int) { return (v > 0.05f ? "+" : "") + String(v, 1) + " dB"; };
    const auto hz = [](float v, int) { return v >= 19900.0f ? String("OFF") : v >= 1000.0f ? String(v / 1000.0f, 1) + " kHz" : String(roundToInt(v)) + " Hz"; };
    NormalisableRange<float> filterRange(80.0f, 20000.0f);
    filterRange.setSkewForCentre(1800.0f);

    NormalisableRange<float> subRange(0.2f, 8.0f);
    subRange.setSkewForCentre(1.5f);
    const auto amount = [](float v, int) { return v < 0.005f ? String("OFF") : String(roundToInt(v * 100.0f)) + " %"; };
    const auto seconds = [](float v, int) { return String(v, v < 1.0f ? 2 : 1) + " s"; };
    StringArray chordNames;
    for (const auto& c : chords)
        chordNames.add(c.name);

    for (int p = 0; p < numPads; ++p)
    {
        const auto& first = sounds()[(size_t)soundIndex(kits()[0].pads[(size_t)p])].settings;
        const String n = "Pad " + String(p + 1) + " ";
        choice(padID(p, "Type"), n + "Type", { "Riser", "Drop", "Impact", "Atmos", "Arp", "Swallow", "Braam", "Machine" }, (int)first.type);
        choice(padID(p, "Length"), n + "Length", { "1 Beat", "2 Beats", "1 Bar", "2 Bars", "4 Bars", "8 Bars" }, first.length);
        layout.add(std::make_unique<AudioParameterInt>(ParameterID { padID(p, "Tune"), 1 }, n + "Tune", -24, 24, first.tune,
            AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return (v > 0 ? "+" : "") + String(v); })));
        layout.add(std::make_unique<AudioParameterInt>(ParameterID { padID(p, "Variation"), 1 }, n + "Variation", 1, 99, first.variation));
        for (int m = 0; m < numMacros; ++m)
            ranged(macroID(p, m), n + "Shape " + String(m + 1), { 0.0f, 1.0f }, first.macro[(size_t)m], percent);
        ranged(padID(p, "Drive"), n + "Drive", { 0.0f, 1.0f }, first.drive, percent);
        ranged(padID(p, "Filter"), n + "Filter", filterRange, first.filterHz, hz);
        ranged(padID(p, "Space"), n + "Space", { 0.0f, 1.0f }, first.space, percent);
        ranged(padID(p, "Width"), n + "Width", { 0.0f, 2.0f }, first.width, percent);
        ranged(padID(p, "Level"), n + "Level", { -36.0f, 12.0f }, first.levelDb, db);
        // Drops and impacts.
        ranged(padID(p, "Sub"), n + "Sub", { 0.0f, 1.0f }, first.sub, amount);
        ranged(padID(p, "SubLength"), n + "Sub Length", subRange, first.subSeconds, seconds);
        // Arps.
        choice(padID(p, "ArpSynth"), n + "Arp Synth", { "Saws", "Pulse", "Glass", "Acid" }, first.arpSynth);
        choice(padID(p, "ArpPattern"), n + "Arp Pattern", { "Up", "Down", "Up & Down", "Skip", "Pedal", "Random" }, first.arpPattern);
        choice(padID(p, "ArpChord"), n + "Arp Chord", chordNames, first.arpChord);
        choice(padID(p, "ArpRate"), n + "Arp Rate", { "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }, first.arpRate);
        // Where its name comes from: CONJURE or a saved sound (see OmenConjure.h), or 0 for a built-in sound.
        layout.add(std::make_unique<AudioParameterInt>(ParameterID { padID(p, "Conjured"), 1 }, n + "Conjured", 0, maxSoundNumber, 0,
            AudioParameterIntAttributes().withAutomatable(false)));
        // Which built-in sound this pad started from (for its name only).
        layout.add(std::make_unique<AudioParameterInt>(ParameterID { padID(p, "Sound"), 1 }, n + "Sound", 0, (int)sounds().size() - 1,
            soundIndex(kits()[0].pads[(size_t)p]), AudioParameterIntAttributes().withAutomatable(false)));
    }

    choice("key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 4);
    layout.add(std::make_unique<AudioParameterInt>(ParameterID { "tempo", 1 }, "Tempo (no host)", 40, 260, 120,
        AudioParameterIntAttributes().withAutomatable(false)));
    StringArray padNumbers, hitOptions { "Off" };
    for (int p = 0; p < numPads; ++p)
    {
        padNumbers.add("Pad " + String(p + 1));
        hitOptions.add("Pad " + String(p + 1));
    }
    choice("buildPad", "Build Pad", padNumbers, kits()[0].buildPad);
    for (int h = 0; h < numHits; ++h)
        choice(hitID(h), "Hit " + String(h + 1), hitOptions, kits()[0].hitPads[(size_t)h] + 1);
    ranged("spaceSize", "Space Size", { 0.0f, 1.0f }, kits()[0].spaceSize, percent);
    ranged("spaceTone", "Space Tone", { 0.0f, 1.0f }, kits()[0].spaceTone, percent);
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { "conjure", 1 }, "Conjure Strength", StringArray { "Subtle", "Bold", "Wild" }, 1,
        AudioParameterChoiceAttributes().withAutomatable(false)));
    ranged("output", "Output", { -36.0f, 12.0f }, 0.0f, db);
    // Off, or how a sound always was, unless a session or kit says otherwise: older ones don't have these.
    for (int p = 0; p < numPads; ++p)
        choice(padID(p, "Shape"), "Pad " + String(p + 1) + " Shape", { "Rise", "Hit", "Hold", "Die" }, 0);
    choice("silence", "Silence", { "Off", "1/4 Beat", "1/2 Beat", "1 Beat", "2 Beats" }, 0);
    choice("stutter", "Stutter", { "Off", "1 Beat", "1 Bar", "2 Bars" }, 0);
    choice("tapeLength", "Tape Death", { "1 Beat", "2 Beats", "1 Bar", "2 Bars" }, 2);
    choice("tapeBuild", "Tape Death in Build", { "Off", "Into Hit", "On Hit" }, 0);
    for (int p = 0; p < numPads; ++p)
    {
        const String n = "Pad " + String(p + 1) + " ";
        const auto& first = sounds()[(size_t)soundIndex(kits()[0].pads[(size_t)p])].settings;
        ranged(padID(p, "Ring"), n + "Ring Mod", { 0.0f, 1.0f }, first.ring, percent);
        ranged(padID(p, "RingTone"), n + "Ring Tone", { 0.0f, 1.0f }, first.ringTone,
               [hz](float v, int d) { return hz(20.0f * std::pow(150.0f, v), d); });
        ranged(padID(p, "Reson"), n + "Resonator", { 0.0f, 1.0f }, first.reson, percent);
        layout.add(std::make_unique<AudioParameterInt>(ParameterID { padID(p, "ResonTune"), 1 }, n + "Resonator Tune", -24, 24, first.resonTune,
            AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return (v > 0 ? "+" : "") + String(v); })));
        ranged(padID(p, "Shift"), n + "Frequency Shift", { -1.0f, 1.0f }, first.shift,
               [](float v, int) { const int f = roundToInt(1200.0f * v * std::abs(v)); return f == 0 ? String("OFF") : (f > 0 ? "+" : "") + String(f) + " Hz"; });
        ranged(padID(p, "Crush"), n + "Crush", { 0.0f, 1.0f }, first.crush, percent);
        ranged(padID(p, "Wobble"), n + "Wobble", { 0.0f, 1.0f }, first.wobble, percent);
        choice(padID(p, "WobbleRate"), n + "Wobble Rate", { "1 Bar", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/32" }, first.wobbleRate);
        choice(padID(p, "WobbleTarget"), n + "Wobble Target", { "Pitch", "Filter", "Volume" }, (int)first.wobbleTarget);
    }
    ranged("chaos", "Chaos", { 0.0f, 1.0f }, 0.0f, percent);
    ranged("doom", "Doom", { 0.0f, 1.0f }, 0.0f, percent);
    return layout;
}

static std::vector<std::pair<juce::String, float>> valuesFor(int p, const PadSettings& s)
{
    std::vector<std::pair<juce::String, float>> v {
        { padID(p, "Type"), (float)s.type }, { padID(p, "Length"), (float)s.length }, { padID(p, "Tune"), (float)s.tune },
        { padID(p, "Variation"), (float)s.variation }, { padID(p, "Drive"), s.drive }, { padID(p, "Filter"), s.filterHz },
        { padID(p, "Space"), s.space }, { padID(p, "Width"), s.width }, { padID(p, "Level"), s.levelDb },
        { padID(p, "Sub"), s.sub }, { padID(p, "SubLength"), s.subSeconds }, { padID(p, "ArpSynth"), (float)s.arpSynth },
        { padID(p, "ArpPattern"), (float)s.arpPattern }, { padID(p, "ArpChord"), (float)s.arpChord },
        { padID(p, "ArpRate"), (float)s.arpRate }, { padID(p, "Shape"), (float)s.shape },
        { padID(p, "Ring"), s.ring }, { padID(p, "RingTone"), s.ringTone }, { padID(p, "Reson"), s.reson },
        { padID(p, "ResonTune"), (float)s.resonTune }, { padID(p, "Shift"), s.shift }, { padID(p, "Crush"), s.crush },
        { padID(p, "Wobble"), s.wobble }, { padID(p, "WobbleRate"), (float)s.wobbleRate }, { padID(p, "WobbleTarget"), (float)s.wobbleTarget } };
    for (int m = 0; m < numMacros; ++m)
        v.push_back({ macroID(p, m), s.macro[(size_t)m] });
    return v;
}

static std::vector<std::pair<juce::String, float>> valuesFor(int p, int sound)
{
    auto v = valuesFor(p, sounds()[(size_t)sound].settings);
    v.push_back({ padID(p, "Sound"), (float)sound });
    v.push_back({ padID(p, "Conjured"), 0.0f });
    return v;
}

std::vector<PresetManager::Factory> factoryKits()
{
    std::vector<PresetManager::Factory> out;
    for (const auto& kit : kits())
    {
        PresetManager::Factory f { kit.name, {} };
        for (int p = 0; p < numPads; ++p)
            for (auto& v : valuesFor(p, soundIndex(kit.pads[(size_t)p])))
                f.values.push_back(v);
        f.values.push_back({ "spaceSize", kit.spaceSize });
        f.values.push_back({ "spaceTone", kit.spaceTone });
        f.values.push_back({ "buildPad", (float)kit.buildPad });
        for (int h = 0; h < numHits; ++h)
            f.values.push_back({ hitID(h), (float)(kit.hitPads[(size_t)h] + 1) });
        f.values.push_back({ "silence", (float)kit.silence });
        f.values.push_back({ "stutter", (float)kit.stutter });
        f.values.push_back({ "tapeBuild", (float)kit.tapeBuild });
        out.push_back(std::move(f));
    }
    return out;
}
} // namespace mage::omen

static juce::Identifier clipProperty(int pad) { return "clip" + juce::String(pad + 1); }
static juce::Identifier ownNameProperty(int number) { return "soundName" + juce::String(number); }

OmenAudioProcessor::OmenAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, &undoManager, "MAGEOmen", createLayout()),
      presets(state, undoManager, factoryKits(), "Omen Kits"),
      midiLearn(*this, "OmenMidiMap.xml")
{
    // The song's key and tempo stay put when you switch kits.
    presets.excludeFromPresets("key");
    presets.excludeFromPresets("tempo");
    presets.excludeFromPresets("conjure");
    // The doom pad is something you play, so it's kept with the session and not in kits.
    presets.excludeFromPresets("chaos");
    presets.excludeFromPresets("doom");
    // Kits bring along the names of the user's own sounds in them, and the audio they swallowed.
    presets.setExtraState({ {}, "SoundNames",
        [this]() -> std::unique_ptr<juce::XmlElement>
        {
            auto xml = std::make_unique<juce::XmlElement>("SoundNames");
            for (int p = 0; p < numPads; ++p)
                if (const auto name = ownNameFor(soundNumber(p)); name.isNotEmpty())
                {
                    auto* e = xml->createNewChildElement("Sound");
                    e->setAttribute("number", soundNumber(p));
                    e->setAttribute("name", name);
                }
            for (int p = 0; p < numPads; ++p)
                if (const auto* clip = storedClip(p); clip != nullptr && readSettings().pads[(size_t)p].type == Type::swallow)
                {
                    ClipLibrary::keepInFolder(*clip);
                    auto* e = xml->createNewChildElement("Clip");
                    e->setAttribute("pad", p + 1);
                    e->setAttribute("id", clip->id);
                    e->setAttribute("name", clip->name);
                }
            return xml;
        },
        [this](const juce::XmlElement& xml)
        {
            for (auto* e : xml.getChildWithTagNameIterator("Sound"))
                state.state.setProperty(ownNameProperty(e->getIntAttribute("number")), e->getStringAttribute("name"), nullptr);
            for (auto* e : xml.getChildWithTagNameIterator("Clip"))
                if (const int p = e->getIntAttribute("pad") - 1; juce::isPositiveAndBelow(p, numPads))
                    if (const auto* clip = library.find(e->getStringAttribute("id"), e->getStringAttribute("name")))
                        state.state.setProperty(clipProperty(p), clip->id, &undoManager);
        },
        [this]
        {
            juce::String s;
            for (int p = 0; p < numPads; ++p)
                if (const auto* clip = padClip[(size_t)p].load(); clip != nullptr && juce::roundToInt(padParams[(size_t)p].type->load()) == (int)Type::swallow)
                    s << p << '=' << state.state.getProperty(clipProperty(p)).toString() << ';';
            return s;
        } });
    rescanOwnSounds();
    conjureRandom.seed((uint32_t)juce::Random::getSystemRandom().nextInt());

    const auto raw = [this](const juce::String& id) { auto* p = state.getRawParameterValue(id); jassert(p != nullptr); return p; };
    for (int p = 0; p < numPads; ++p)
    {
        auto& d = padParams[(size_t)p];
        d.type = raw(padID(p, "Type"));           d.length = raw(padID(p, "Length"));
        d.tune = raw(padID(p, "Tune"));           d.variation = raw(padID(p, "Variation"));
        d.drive = raw(padID(p, "Drive"));         d.filter = raw(padID(p, "Filter"));
        d.space = raw(padID(p, "Space"));         d.width = raw(padID(p, "Width"));
        d.level = raw(padID(p, "Level"));         d.sound = raw(padID(p, "Sound"));
        d.sub = raw(padID(p, "Sub"));             d.subLength = raw(padID(p, "SubLength"));
        d.arpSynth = raw(padID(p, "ArpSynth"));   d.arpPattern = raw(padID(p, "ArpPattern"));
        d.arpChord = raw(padID(p, "ArpChord"));   d.arpRate = raw(padID(p, "ArpRate"));
        d.conjured = raw(padID(p, "Conjured"));   d.shape = raw(padID(p, "Shape"));
        d.ring = raw(padID(p, "Ring"));           d.ringTone = raw(padID(p, "RingTone"));
        d.reson = raw(padID(p, "Reson"));         d.resonTune = raw(padID(p, "ResonTune"));
        d.shift = raw(padID(p, "Shift"));         d.crush = raw(padID(p, "Crush"));
        d.wobble = raw(padID(p, "Wobble"));       d.wobbleRate = raw(padID(p, "WobbleRate"));
        d.wobbleTarget = raw(padID(p, "WobbleTarget"));
        for (int m = 0; m < numMacros; ++m)
            d.macro[(size_t)m] = raw(macroID(p, m));
    }
    keyParam = raw("key");          tempoParam = raw("tempo");
    sizeParam = raw("spaceSize");   toneParam = raw("spaceTone");
    outputParam = raw("output");    buildParam = raw("buildPad");
    strengthParam = raw("conjure"); tapeParam = raw("tapeLength"); tapeBuildParam = raw("tapeBuild");
    silenceParam = raw("silence");  stutterParam = raw("stutter");
    chaosParam = raw("chaos");      doomParam = raw("doom");
    for (int h = 0; h < numHits; ++h)
        hitParams[(size_t)h] = raw(hitID(h));
    midiLearn.loadDefault();
    state.state.addListener(this);
}

OmenAudioProcessor::~OmenAudioProcessor() { state.state.removeListener(this); }

bool OmenAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void OmenAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock);
    wasPlaying = false;
}

Settings OmenAudioProcessor::readSettings() const
{
    Settings s;
    const auto i = [](const std::atomic<float>* p) { return juce::roundToInt(p->load(std::memory_order_relaxed)); };
    const auto f = [](const std::atomic<float>* p) { return p->load(std::memory_order_relaxed); };
    for (int p = 0; p < numPads; ++p)
    {
        const auto& from = padParams[(size_t)p];
        auto& to = s.pads[(size_t)p];
        to.type = (Type)i(from.type);
        to.length = i(from.length);
        to.tune = i(from.tune);
        to.variation = i(from.variation);
        for (size_t m = 0; m < numMacros; ++m)
            to.macro[m] = f(from.macro[m]);
        to.drive = f(from.drive);
        to.filterHz = f(from.filter);
        to.space = f(from.space);
        to.width = f(from.width);
        to.levelDb = f(from.level);
        to.sub = f(from.sub);
        to.subSeconds = f(from.subLength);
        to.arpSynth = i(from.arpSynth);
        to.arpPattern = i(from.arpPattern);
        to.arpChord = i(from.arpChord);
        to.arpRate = i(from.arpRate);
        to.shape = (Shape)i(from.shape);
        to.ring = f(from.ring);
        to.ringTone = f(from.ringTone);
        to.reson = f(from.reson);
        to.resonTune = i(from.resonTune);
        to.shift = f(from.shift);
        to.crush = f(from.crush);
        to.wobble = f(from.wobble);
        to.wobbleRate = i(from.wobbleRate);
        to.wobbleTarget = (WobbleTarget)i(from.wobbleTarget);
        to.clip = padClip[(size_t)p].load(std::memory_order_acquire);
    }
    s.key = i(keyParam);
    s.spaceSize = f(sizeParam);
    s.spaceTone = f(toneParam);
    s.outputDb = f(outputParam);
    s.buildPad = i(buildParam);
    for (size_t h = 0; h < numHits; ++h)
        s.hitPads[h] = i(hitParams[h]) - 1;
    s.silence = i(silenceParam);
    s.stutter = i(stutterParam);
    s.tapeLength = i(tapeParam);
    s.tapeBuild = (TapeBuild)i(tapeBuildParam);
    s.chaos = f(chaosParam);
    s.doom = f(doomParam);
    return s;
}

Transport OmenAudioProcessor::currentTransport() const
{
    Transport t;
    t.bpm = hostTempo.load() ? bpm.load() : (double)tempoParam->load();
    t.beatsPerBar = beatsPerBar.load();
    return t;
}

void OmenAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midiLearn.process(midi);

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
    {
        buffer.clear();
        return;
    }

    bool playing = false, gotTempo = false;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            playing = position->getIsPlaying();
            if (const auto tempo = position->getBpm(); tempo.hasValue() && *tempo > 10.0)
            {
                bpm.store(*tempo);
                gotTempo = true;
            }
            if (const auto sig = position->getTimeSignature(); sig.hasValue() && sig->numerator > 0 && sig->denominator > 0)
                beatsPerBar.store(sig->numerator * 4.0 / sig->denominator);
        }
    hostTempo.store(gotTempo && wrapperType != wrapperType_Standalone);

    const auto settings = readSettings();
    const auto transport = currentTransport();

    // Stopping the song stops what's playing (the reverb rings out).
    if (wasPlaying && !playing)
        engine.stop(0.12, false);
    wasPlaying = playing;

    if (stopRequested.exchange(false))
        engine.stop(0.08, true);
    for (int p = 0; p < numPads; ++p)
    {
        if (padOn[(size_t)p].exchange(false))
            engine.trigger(p, 1.0, settings, transport);
        if (padAudition[(size_t)p].exchange(false))
            engine.trigger(p, 1.0, settings, transport, true);
        if (padOff[(size_t)p].exchange(false))
            engine.release(p);
    }
    if (buildOn.exchange(false))
        engine.startBuild(1.0, settings, transport);
    if (tapeOn.exchange(false))
        engine.startTapeDeath(settings, transport);

    auto* L = buffer.getWritePointer(0);
    auto* R = buffer.getWritePointer(1);
    int done = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit(done, n, meta.samplePosition);
        if (at > done)
        {
            engine.render(L + done, R + done, at - done, settings, transport);
            done = at;
        }
        const auto msg = meta.getMessage();
        if (msg.isNoteOn())
        {
            const int note = msg.getNoteNumber();
            if (note == buildNote)
                engine.startBuild(msg.getFloatVelocity(), settings, transport);
            else if (note == tapeNote)
                engine.startTapeDeath(settings, transport);
            else
                engine.trigger(note - firstNote, msg.getFloatVelocity(), settings, transport);
        }
        else if (msg.isNoteOff())
            engine.release(msg.getNoteNumber() - firstNote);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            engine.stop(0.08, msg.isAllSoundOff());
    }
    if (done < n)
        engine.render(L + done, R + done, n - done, settings, transport);
    midi.clear();
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);

    for (int p = 0; p < numPads; ++p)
    {
        auto& v = padView[(size_t)p];
        v.progress.store((float)engine.padProgress(p));
        v.level.store((float)engine.padLevel(p));
        v.held.store(engine.padHeld(p));
        v.latched.store(engine.padLatched(p));
    }
    buildProgress.store((float)engine.buildProgress());
    tapeDying.store(engine.isDying());
    outputPeak.store(juce::jmax(buffer.getMagnitude(0, n), outputPeak.load() * 0.9f));
}

// ---------------------------------------------------------------------------
void OmenAudioProcessor::loadSound(int pad, int sound)
{
    if (!juce::isPositiveAndBelow(pad, numPads) || !juce::isPositiveAndBelow(sound, (int)sounds().size()))
        return;
    setPad("Load sound", valuesFor(pad, sound));
}

void OmenAudioProcessor::setPad(const juce::String& action, const std::vector<std::pair<juce::String, float>>& values,
                                int clipPad, const StoredClip* clip)
{
    // Parameter changes normally reach the undo history a moment later. copyState() sends
    // them now, so this step holds these changes and nothing else.
    state.copyState();
    undoManager.beginNewTransaction(action);
    for (const auto& [id, value] : values)
        if (auto* p = state.getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(value));
            p->endChangeGesture();
        }
    if (clip != nullptr)
        state.state.setProperty(clipProperty(clipPad), clip->id, &undoManager);
    state.copyState();
    undoManager.beginNewTransaction();
}

// ---------------------------------------------------------------------------
// The user's own sounds. A pad remembers one by its number; the session (or kit) keeps
// the name that goes with it, so it's still right if the file is deleted.
static const juce::String ownSoundExtension { ".omensound" };

juce::File OmenAudioProcessor::ownSoundFolder()
{
    return mage::PresetManager::getUserPresetFolder().getParentDirectory().getChildFile("Omen Sounds");
}

juce::String OmenAudioProcessor::cleanSoundName(const juce::String& raw)
{
    const auto name = juce::File::createLegalFileName(raw.trim()).trim();
    for (const auto& s : sounds())
        if (name.equalsIgnoreCase(s.name))
            return {};
    return name;
}

void OmenAudioProcessor::rescanOwnSounds()
{
    own.clear();
    for (const auto& file : ownSoundFolder().findChildFiles(juce::File::findFiles, false, "*" + ownSoundExtension))
    {
        const auto xml = juce::XmlDocument::parse(file);
        if (xml == nullptr || !xml->hasTagName("MAGEOmenSound"))
            continue;
        OwnSound s { file.getFileNameWithoutExtension(), Type::riser, {}, xml->getStringAttribute("clip"), xml->getStringAttribute("clipName") };
        for (const auto& [id, standard] : valuesFor(0, PadSettings {}))
        {
            const auto what = id.substring(2);
            auto* e = xml->getChildByAttribute("id", what);
            const auto value = e != nullptr ? (float)e->getDoubleAttribute("value", standard) : standard;
            s.values.push_back({ what, std::isfinite(value) ? value : standard });
            if (what == "Type")
                s.type = (Type)juce::jlimit(0, numTypes - 1, juce::roundToInt(s.values.back().second));
        }
        own.push_back(std::move(s));
    }
    std::sort(own.begin(), own.end(), [](const OwnSound& a, const OwnSound& b)
              { return a.type != b.type ? a.type < b.type : a.name.compareNatural(b.name) < 0; });
}

const OmenAudioProcessor::OwnSound* OmenAudioProcessor::findOwnSound(const juce::String& name) const
{
    for (const auto& s : own)
        if (s.name.equalsIgnoreCase(name))
            return &s;
    return nullptr;
}

int OmenAudioProcessor::soundNumber(int pad) const { return juce::roundToInt(padParams[(size_t)pad].conjured->load()); }

juce::String OmenAudioProcessor::ownNameFor(int number) const
{
    return isOwnNumber(number) ? state.state.getProperty(ownNameProperty(number)).toString() : juce::String();
}

const OmenAudioProcessor::OwnSound* OmenAudioProcessor::ownSoundOn(int pad) const
{
    const int number = soundNumber(pad);
    const auto type = (Type)juce::roundToInt(padParams[(size_t)pad].type->load());
    if (const auto name = ownNameFor(number); name.isNotEmpty() && numberFits(number, type))
        if (const auto* s = findOwnSound(name); s != nullptr && s->type == type)
            return s;
    return nullptr;
}

static int numberFor(const juce::String& name, Type t) { return ownNumber(t, (uint32_t)name.toLowerCase().hashCode()); }

void OmenAudioProcessor::loadOwnSound(int pad, const juce::String& name)
{
    const auto* s = findOwnSound(name);
    if (s == nullptr)
        return;
    const int number = numberFor(s->name, s->type);
    state.state.setProperty(ownNameProperty(number), s->name, nullptr);
    std::vector<std::pair<juce::String, float>> values;
    for (const auto& [what, value] : s->values)
        values.push_back({ "p" + juce::String(pad + 1) + what, value });
    values.push_back({ padID(pad, "Conjured"), (float)number });
    setPad("Load sound", values, pad, s->type == Type::swallow ? library.find(s->clip, s->clipName) : nullptr);
}

bool OmenAudioProcessor::saveOwnSound(int pad, const juce::String& rawName)
{
    auto name = cleanSoundName(rawName);
    if (name.isEmpty())
        return false;
    rescanOwnSounds();
    if (const auto* s = findOwnSound(name))
        name = s->name;

    const auto settings = readSettings().pads[(size_t)pad];
    juce::XmlElement xml("MAGEOmenSound");
    xml.setAttribute("version", 1);
    for (const auto& [id, value] : valuesFor(0, settings))
    {
        auto* e = xml.createNewChildElement("Param");
        e->setAttribute("id", id.substring(2));
        e->setAttribute("value", value);
    }
    if (const auto* clip = storedClip(pad); clip != nullptr && settings.type == Type::swallow)
    {
        if (!ClipLibrary::keepInFolder(*clip))
            return false;
        xml.setAttribute("clip", clip->id);
        xml.setAttribute("clipName", clip->name);
    }
    if (!ownSoundFolder().createDirectory() || !xml.writeTo(ownSoundFolder().getChildFile(name + ownSoundExtension)))
        return false;
    rescanOwnSounds();

    const int number = numberFor(name, settings.type);
    state.state.setProperty(ownNameProperty(number), name, nullptr);
    if (number != soundNumber(pad))
        setPad("Name sound", { { padID(pad, "Conjured"), (float)number } });
    return true;
}

bool OmenAudioProcessor::deleteOwnSound(const juce::String& name)
{
    const auto* s = findOwnSound(name);
    const bool ok = s != nullptr && ownSoundFolder().getChildFile(s->name + ownSoundExtension).deleteFile();
    rescanOwnSounds();
    return ok;
}

Strength OmenAudioProcessor::conjureStrength() const { return (Strength)juce::roundToInt(strengthParam->load()); }

static juce::Identifier lockProperty(int pad) { return "locks" + juce::String(pad + 1); }

juce::uint32 OmenAudioProcessor::locksFor(int pad) const
{
    return (juce::uint32)(int)state.state.getProperty(lockProperty(pad), 0);
}

void OmenAudioProcessor::setLocked(int pad, int which, bool locked)
{
    const juce::uint32 bit = 1u << which, now = locksFor(pad);
    state.state.setProperty(lockProperty(pad), (int)(locked ? now | bit : now & ~bit), nullptr);
}

void OmenAudioProcessor::conjurePad(int pad)
{
    auto settings = readSettings();
    auto& mine = settings.pads[(size_t)pad];
    const auto locks = locksFor(pad);
    mine = conjure(mine, conjureStrength(), locks, conjureRandom);
    const bool silent = mine.type == Type::swallow && mine.clip == nullptr;
    if (!isLocked(locks, lockLevel) && !silent)
        mine.levelDb = matchedLevel(settings, pad, currentTransport());

    auto values = valuesFor(pad, mine);
    values.push_back({ padID(pad, "Conjured"), (float)conjuredNumber(mine.type, conjureRandom) });
    setPad("Conjure", values);

    // An atmosphere that's being held carries on with the new sound.
    if (holdsOn(mine) && padView[(size_t)pad].latched.load())
        playPad(pad);
    else
        auditionPad(pad);
}

juce::uint32 OmenAudioProcessor::keptParts() const { return (juce::uint32)(int)state.state.getProperty("keptParts", 0); }

void OmenAudioProcessor::setPartKept(int role, bool kept)
{
    const juce::uint32 bit = 1u << role, now = keptParts();
    state.state.setProperty("keptParts", (int)(kept ? now | bit : now & ~bit), nullptr);
}

void OmenAudioProcessor::prophesy()
{
    if (keptParts() == (1u << numRoles) - 1u)               // nothing is allowed to change
    {
        playBuild();
        return;
    }
    std::array<juce::uint32, numPads> locks {};
    for (int p = 0; p < numPads; ++p)
        locks[(size_t)p] = locksFor(p);
    const auto now = readSettings();
    auto roll = mage::omen::prophesy(now, conjureStrength(), keptParts(), locks, conjureRandom);
    auto& s = roll.settings;

    std::vector<std::pair<juce::String, float>> values;
    const int family = anyWord(conjureRandom);              // they share a first name
    for (const int pad : roll.pads)
    {
        if (pad < 0)
            continue;
        auto& mine = s.pads[(size_t)pad];
        const auto& was = now.pads[(size_t)pad];
        const bool sameKind = mine.type == was.type && (!hasShape(mine.type) || mine.shape == was.shape);
        if (!(sameKind && isLocked(locks[(size_t)pad], lockLevel)))
            mine.levelDb = matchedLevel(s, pad, currentTransport());
        for (auto& v : valuesFor(pad, mine))
            values.push_back(v);
        values.push_back({ padID(pad, "Conjured"), (float)conjuredNumber(mine.type, family, anyWord(conjureRandom)) });
    }
    values.push_back({ "buildPad", (float)s.buildPad });
    for (int h = 0; h < numHits; ++h)
        values.push_back({ hitID(h), (float)(s.hitPads[(size_t)h] + 1) });
    values.push_back({ "spaceSize", s.spaceSize });
    values.push_back({ "spaceTone", s.spaceTone });
    setPad("Prophecy", values);
    playBuild();
}

// ---------------------------------------------------------------------------
const StoredClip* OmenAudioProcessor::storedClip(int pad) const
{
    return library.find(state.state.getProperty(clipProperty(pad)).toString());
}

void OmenAudioProcessor::syncClips()
{
    for (int p = 0; p < numPads; ++p)
    {
        const auto* clip = storedClip(p);
        padClip[(size_t)p].store(clip != nullptr ? &clip->audio : nullptr, std::memory_order_release);
    }
}

void OmenAudioProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree == state.state && property.toString().startsWith("clip"))
        syncClips();
}

juce::String OmenAudioProcessor::clipName(int pad) const
{
    const auto* clip = storedClip(pad);
    return clip == nullptr ? juce::String() : clip->name.isEmpty() ? juce::String("Audio") : clip->name;
}

juce::String OmenAudioProcessor::swallowFile(int pad, const juce::File& file)
{
    juce::String problem;
    const auto* clip = library.import(file, problem);
    if (clip == nullptr)
        return problem;

    auto settings = readSettings();
    auto& mine = settings.pads[(size_t)pad];
    const auto was = mine;
    std::vector<std::pair<juce::String, float>> values;
    if (was.type != Type::swallow)
    {
        // Start with a treatment that does the same job as the sound it replaces.
        const int sound = soundIndex(risesToPeak(was) ? "Devour" : holdsOn(was) ? "Frozen Moment" : "Spit Out");
        mine = sounds()[(size_t)sound].settings;
        if (was.type != Type::impact)
            mine.length = was.length;
        values.push_back({ padID(pad, "Sound"), (float)sound });
        values.push_back({ padID(pad, "Conjured"), 0.0f });
    }
    mine.clip = &clip->audio;
    if (was.type != Type::swallow || !isLocked(locksFor(pad), lockLevel))
        mine.levelDb = matchedLevel(settings, pad, currentTransport());
    for (auto& v : valuesFor(pad, mine))
        values.push_back(v);
    setPad("Swallow", values, pad, clip);
    auditionPad(pad);
    return {};
}

int OmenAudioProcessor::soundOn(int pad) const
{
    return juce::jlimit(0, (int)sounds().size() - 1, juce::roundToInt(padParams[(size_t)pad].sound->load()));
}

bool OmenAudioProcessor::soundEdited(int pad) const
{
    // A swallowed sound's level is set to suit its audio, and its length to suit the song.
    const bool swallowed = juce::roundToInt(padParams[(size_t)pad].type->load()) == (int)Type::swallow;
    for (const auto& [id, value] : valuesFor(pad, soundOn(pad)))
        if (swallowed && (id == padID(pad, "Level") || id == padID(pad, "Length")))
            continue;
        else if (auto* p = state.getParameter(id); p != nullptr && std::abs(p->getValue() - p->convertTo0to1(value)) > 0.002f)
            return true;
    return false;
}

juce::String OmenAudioProcessor::padName(int pad) const
{
    // Once the type is changed it isn't that sound any more.
    const auto& s = sounds()[(size_t)soundOn(pad)];
    const auto type = (Type)juce::roundToInt(padParams[(size_t)pad].type->load());
    if (const int n = soundNumber(pad); numberFits(n, type))
    {
        if (!isOwnNumber(n))
            return conjuredName(n);
        if (const auto name = ownNameFor(n); name.isNotEmpty())
        {
            bool edited = false;
            if (const auto* saved = ownSoundOn(pad))
                for (const auto& [what, value] : saved->values)
                    if (auto* p = state.getParameter("p" + juce::String(pad + 1) + what))
                        edited = edited || std::abs(p->getValue() - p->convertTo0to1(value)) > 0.002f;
            if (const auto* saved = ownSoundOn(pad); saved != nullptr && saved->clip.isNotEmpty())
                edited = edited || saved->clip != state.state.getProperty(clipProperty(pad)).toString();
            return name + (edited ? " *" : "");
        }
    }
    if (type != s.settings.type)
        return juce::String("New ") + typeName(type);
    return s.name + juce::String(soundEdited(pad) ? " *" : "");
}

void OmenAudioProcessor::getStateInformation(juce::MemoryBlock& data)
{
    auto tree = state.copyState();
    tree.removeChild(tree.getChildWithName(mage::MidiLearn::treeType), nullptr);
    tree.appendChild(midiLearn.toValueTree(), nullptr);
    // The audio on the pads travels with the session.
    juce::ValueTree clips("Clips");
    juce::StringArray done;
    for (int p = 0; p < numPads; ++p)
        if (const auto* clip = storedClip(p); clip != nullptr && done.addIfNotAlreadyThere(clip->id))
            clips.appendChild({ "Clip", { { "name", clip->name }, { "data", clip->base64 } } }, nullptr);
    if (clips.getNumChildren() > 0)
        tree.appendChild(clips, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary(*xml, data);
}

void OmenAudioProcessor::setStateInformation(const void* data, int size)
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
        if (const auto clips = tree.getChildWithName("Clips"); clips.isValid())
        {
            for (const auto& c : clips)
                library.addFromBase64(c.getProperty("name").toString(), c.getProperty("data").toString());
            tree.removeChild(clips, nullptr);
        }
        state.replaceState(tree);
        syncClips();
    }
}

juce::AudioProcessorEditor* OmenAudioProcessor::createEditor() { return new OmenEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OmenAudioProcessor(); }
