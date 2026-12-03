#include "PluginProcessor.h"
#include "PluginEditor.h"

using mage::dsp::dbToGain;

namespace
{
    // Amp-style 0..10 knob mapped to +/- range in dB around noon.
    float knobDb(float value, float range = 12.0f) { return (value - 5.0f) * (range / 5.0f); }
}

struct MageAudioProcessor::Params
{
    explicit Params(juce::AudioProcessorValueTreeState& s)
    {
        auto get = [&s](const char* id) { auto* v = s.getRawParameterValue(id); jassert(v != nullptr); return v; };
        gain = get("gain"); master = get("master"); bass = get("bass"); mid = get("mid");
        treble = get("treble"); presence = get("presence"); depth = get("depth");
        transpose = get("transpose");
        gate = get("gate"); gateDecay = get("gateDecay"); gateEnabled = get("gateEnabled"); gatePost = get("gatePost");
        octaveMix = get("octaveMix"); octaveTone = get("octaveTone"); octaveLevel = get("octaveLevel");
        octaveEnabled = get("octaveEnabled");
        drive = get("drive"); driveEnabled = get("driveEnabled"); driveTone = get("driveTone");
        driveLevel = get("driveLevel"); driveBoost = get("driveBoost");
        delayTime = get("delayTime"); delayEnabled = get("delayEnabled"); delayFeedback = get("delayFeedback");
        delayMix = get("delayMix"); delaySync = get("delaySync"); delayDivision = get("delayDivision");
        reverbDecay = get("reverbDecay"); reverbEnabled = get("reverbEnabled"); reverbSize = get("reverbSize");
        reverbTone = get("reverbTone"); reverbMix = get("reverbMix");
        lowCut = get("lowCut"); highCut = get("highCut"); output = get("output");
        ampChannel = get("ampChannel");
        shimmerEnabled = get("shimmerEnabled"); shimmerMix = get("shimmerMix"); shimmerDecay = get("shimmerDecay");
        shimmerAmount = get("shimmerAmount"); shimmerTone = get("shimmerTone"); shimmerFifth = get("shimmerFifth");
        compEnabled = get("compEnabled"); compSustain = get("compSustain"); compLevel = get("compLevel");
        compParallel = get("compParallel");
        phaserEnabled = get("phaserEnabled"); phaserRate = get("phaserRate"); phaserDepth = get("phaserDepth");
        phaserFeedback = get("phaserFeedback"); phaserMix = get("phaserMix"); phaserStages = get("phaserStages");
        chorusEnabled = get("chorusEnabled"); chorusRate = get("chorusRate"); chorusDepth = get("chorusDepth");
        chorusTone = get("chorusTone"); chorusMix = get("chorusMix"); chorusVibrato = get("chorusVibrato");
        spellEnabled = get("spellEnabled"); spellType = get("spellType"); spellCast = get("spellCast");
        spellGlitchDensity = get("spellGlitchDensity"); spellGlitchSlice = get("spellGlitchSlice"); spellGlitchMix = get("spellGlitchMix"); spellGlitchJump = get("spellGlitchJump");
        spellPitchShift = get("spellPitchShift"); spellPitchGlide = get("spellPitchGlide"); spellPitchMix = get("spellPitchMix"); spellPitchDetune = get("spellPitchDetune");
        spellSwellAttack = get("spellSwellAttack"); spellSwellBloom = get("spellSwellBloom"); spellSwellMix = get("spellSwellMix"); spellSwellSize = get("spellSwellSize");
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int n = 0; n < mage::numSlots; ++n)
                slot[ch][n] = get(mage::slotParamID(ch, n).toRawUTF8());
            ampPos[ch] = get(mage::ampPosParamID(ch).toRawUTF8());
        }
        for (int c = 0; c < mage::cab::numSlots; ++c)
        {
            auto& k = cab[c];
            k.on = get(mage::cab::paramID(c, "On").toRawUTF8());
            k.level = get(mage::cab::paramID(c, "Level").toRawUTF8());
            k.pan = get(mage::cab::paramID(c, "Pan").toRawUTF8());
            k.delay = get(mage::cab::paramID(c, "Delay").toRawUTF8());
            k.invert = get(mage::cab::paramID(c, "Invert").toRawUTF8());
            k.micX = get(mage::cab::paramID(c, "MicX").toRawUTF8());
            k.micDist = get(mage::cab::paramID(c, "MicDist").toRawUTF8());
        }
        enabled = { octaveEnabled, driveEnabled, shimmerEnabled, phaserEnabled, chorusEnabled,
                    delayEnabled, reverbEnabled, spellEnabled };
    }
    std::atomic<float>* transpose = nullptr;
    std::atomic<float>* gain, *master, *bass, *mid, *treble, *presence, *depth,
        *gate, *gateDecay, *gateEnabled, *gatePost,
        *octaveMix, *octaveTone, *octaveLevel, *octaveEnabled,
        *drive, *driveEnabled, *driveTone, *driveLevel, *driveBoost,
        *delayTime, *delayEnabled, *delayFeedback, *delayMix, *delaySync, *delayDivision,
        *reverbDecay, *reverbEnabled, *reverbSize, *reverbTone, *reverbMix,
        *lowCut, *highCut, *output,
        *ampChannel,
        *shimmerEnabled, *shimmerMix, *shimmerDecay, *shimmerAmount, *shimmerTone, *shimmerFifth,
        *compEnabled, *compSustain, *compLevel, *compParallel,
        *phaserEnabled, *phaserRate, *phaserDepth, *phaserFeedback, *phaserMix, *phaserStages,
        *chorusEnabled, *chorusRate, *chorusDepth, *chorusTone, *chorusMix, *chorusVibrato,
        *spellEnabled, *spellType, *spellCast, *spellGlitchDensity, *spellGlitchSlice, *spellGlitchMix,
        *spellPitchShift, *spellPitchGlide, *spellPitchMix, *spellSwellAttack, *spellSwellBloom, *spellSwellMix, *spellGlitchJump, *spellPitchDetune, *spellSwellSize;
    std::atomic<float>* slot[2][mage::numSlots] {};
    std::atomic<float>* ampPos[2] {};
    std::array<std::atomic<float>*, mage::numPedals> enabled {};   // indexed by mage::Pedal
    struct CabSlot { std::atomic<float>* on, *level, *pan, *delay, *invert, *micX, *micDist; };
    CabSlot cab[mage::cab::numSlots] {};
};

const juce::StringArray& MageAudioProcessor::delayDivisionNames()
{
    static const juce::StringArray names { "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2" };
    return names;
}

const juce::StringArray& MageAudioProcessor::channelNames()
{
    static const juce::StringArray names { "Arcane", "Fae" };
    return names;
}

static double delayDivisionBeats(int index)
{
    static const double beats[] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };
    return beats[juce::jlimit(0, 7, index)];
}

MageAudioProcessor::MageAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, &undoManager, "MAGE", createLayout()),
      presets(state, undoManager)
{
    p = std::make_unique<Params>(state);
    presets.excludeFromPresets("transpose");
    for (auto* id : { "tunerTuning", "tunerA4", "tunerMute" })   // tuner settings belong to you, not the tone
        presets.excludeFromPresets(id);
    // The Cab Room is part of your rig: factory presets leave it alone, user presets
    // save it (IR files included), and older user presets without it don't touch it.
    presets.setExtraState({ mage::cab::paramPrefix(), "CabRoom",
        [this] { return cabSourcesToTree().createXml(); },
        [this](const juce::XmlElement& xml) { cabSourcesFromTree(juce::ValueTree::fromXml(xml)); },
        [this] { return cabSourcesSnapshot(); } });
    midiLearn.loadDefault();
}

juce::AudioProcessorValueTreeState::ParameterLayout MageAudioProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    using Bool = juce::AudioParameterBool;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto knobText  = [](float v, int) { return juce::String(v, 1); };
    const auto dbText    = [](float v, int) { return juce::String(v, 0) + " dB"; };
    const auto msText    = [](float v, int) { return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + " s" : juce::String(juce::roundToInt(v)) + " ms"; };
    const auto hzText    = [](float v, int) { return v >= 1000.0f ? juce::String(v / 1000.0f, 1) + " kHz" : juce::String(juce::roundToInt(v)) + " Hz"; };
    const auto pctText   = [](float v, int) { return juce::String(juce::roundToInt(v * 100.0f)) + "%"; };

    auto knob = [&](const char* id, const char* name, float initial)
    {
        layout.add(std::make_unique<Float>(juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), initial, Attr().withStringFromValueFunction(knobText)));
    };
    auto ranged = [&](const char* id, const char* name, float lo, float hi, float centre, float initial,
                      std::function<juce::String(float, int)> text, const char* label)
    {
        juce::NormalisableRange<float> range(lo, hi);
        if (centre > lo && centre < hi)
            range.setSkewForCentre(centre);
        layout.add(std::make_unique<Float>(juce::ParameterID { id, 1 }, name, range, initial,
            Attr().withStringFromValueFunction(std::move(text)).withLabel(label)));
    };
    auto toggle = [&](const char* id, const char* name, bool initial)
    {
        layout.add(std::make_unique<Bool>(juce::ParameterID { id, 1 }, name, initial));
    };

    // Transpose: shifts the guitar before everything else, like retuning it.
    // Left out of presets on purpose (see the constructor), so changing presets
    // mid-song never changes your tuning.
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "transpose", 1 }, "Transpose", -12, 12, 0,
        juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int)
        {
            return v == 0 ? juce::String("0 st") : (v > 0 ? "+" : "") + juce::String(v) + " st";
        })));

    // Amplifier
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "ampChannel", 1 },
        "Amp Channel", channelNames(), 0));
    knob("gain", "Gain", 5.8f);
    knob("bass", "Bass", 5.0f);
    knob("mid", "Middle", 5.0f);
    knob("treble", "Treble", 5.0f);
    knob("presence", "Presence", 5.0f);
    knob("depth", "Depth", 5.0f);
    knob("master", "Master", 5.0f);

    // Noise gate
    ranged("gate", "Gate Threshold", -90.0f, 0.0f, 0.0f, -55.0f, dbText, "dB");
    ranged("gateDecay", "Gate Release", 5.0f, 500.0f, 80.0f, 90.0f, msText, "ms");
    toggle("gateEnabled", "Gate Enabled", true);
    toggle("gatePost", "Gate Post Amp", false);

    // Octave
    ranged("octaveMix", "Octave Mix", 0.0f, 1.0f, 0.0f, 0.0f, pctText, "");
    knob("octaveTone", "Octave Tone", 5.0f);
    knob("octaveLevel", "Octave Level", 5.0f);
    toggle("octaveEnabled", "Octave Enabled", false);

    // Drive
    knob("drive", "Drive", 0.0f);
    toggle("driveEnabled", "Drive Enabled", false);
    knob("driveTone", "Drive Tone", 5.0f);
    knob("driveLevel", "Drive Level", 5.0f);
    toggle("driveBoost", "Drive Boost", false);

    // Delay
    ranged("delayTime", "Delay Time", 40.0f, 1200.0f, 350.0f, 350.0f, msText, "ms");
    toggle("delayEnabled", "Delay Enabled", false);
    ranged("delayFeedback", "Delay Feedback", 0.0f, 0.90f, 0.0f, 0.25f, pctText, "");
    ranged("delayMix", "Delay Mix", 0.0f, 1.0f, 0.0f, 0.0f, pctText, "");
    toggle("delaySync", "Delay Sync", false);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "delayDivision", 1 },
        "Delay Division", delayDivisionNames(), 5));

    // Reverb
    ranged("reverbDecay", "Reverb Decay", 0.1f, 0.98f, 0.0f, 0.55f, pctText, "");
    toggle("reverbEnabled", "Reverb Enabled", false);
    ranged("reverbSize", "Reverb Size", 0.0f, 1.0f, 0.0f, 0.55f, pctText, "");
    ranged("reverbTone", "Reverb Tone", 0.0f, 1.0f, 0.0f, 0.65f, pctText, "");
    ranged("reverbMix", "Reverb Mix", 0.0f, 1.0f, 0.0f, 0.0f, pctText, "");

    // Shimmer (Fae channel, replaces the octave)
    toggle("shimmerEnabled", "Shimmer Enabled", false);
    ranged("shimmerMix", "Shimmer Mix", 0.0f, 1.0f, 0.0f, 0.4f, pctText, "");
    ranged("shimmerDecay", "Shimmer Decay", 0.0f, 1.0f, 0.0f, 0.65f, pctText, "");
    ranged("shimmerAmount", "Shimmer Amount", 0.0f, 1.0f, 0.0f, 0.55f, pctText, "");
    ranged("shimmerTone", "Shimmer Tone", 0.0f, 1.0f, 0.0f, 0.6f, pctText, "");
    toggle("shimmerFifth", "Shimmer Fifth", false);


    // Compressor (front of the chain)
    toggle("compEnabled", "Compressor Enabled", false);
    knob("compSustain", "Compressor Sustain", 5.0f);
    knob("compLevel", "Compressor Level", 5.0f);
    toggle("compParallel", "Compressor Parallel", false);

    const auto rateText = [](float v, int) { return juce::String(v, v < 1.0f ? 2 : 1) + " Hz"; };
    // Phaser
    toggle("phaserEnabled", "Phaser Enabled", false);
    ranged("phaserRate", "Phaser Rate", 0.05f, 8.0f, 0.8f, 0.6f, rateText, "Hz");
    ranged("phaserDepth", "Phaser Depth", 0.0f, 1.0f, 0.0f, 0.7f, pctText, "");
    ranged("phaserFeedback", "Phaser Feedback", 0.0f, 0.85f, 0.0f, 0.4f, pctText, "");
    ranged("phaserMix", "Phaser Mix", 0.0f, 1.0f, 0.0f, 0.5f, pctText, "");
    toggle("phaserStages", "Phaser 8-Stage", false);

    // Chorus / vibrato
    toggle("chorusEnabled", "Chorus Enabled", false);
    ranged("chorusRate", "Chorus Rate", 0.05f, 10.0f, 1.0f, 0.9f, rateText, "Hz");
    ranged("chorusDepth", "Chorus Depth", 0.0f, 1.0f, 0.0f, 0.5f, pctText, "");
    ranged("chorusTone", "Chorus Tone", 0.0f, 1.0f, 0.0f, 0.6f, pctText, "");
    ranged("chorusMix", "Chorus Mix", 0.0f, 1.0f, 0.0f, 0.5f, pctText, "");
    toggle("chorusVibrato", "Chorus Vibrato", false);

    // Spell pedal: one MAGE Spell engine at a time (Glitch, Pitch or Swell).
    toggle("spellEnabled", "Spell Enabled", false);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "spellType", 1 },
        "Spell Type", juce::StringArray { "Glitch", "Pitch", "Swell" }, 0));
    toggle("spellCast", "Spell Cast", false);
    ranged("spellGlitchDensity", "Spell Glitch Density", 0.0f, 1.0f, 0.0f, 0.55f, pctText, "");
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "spellGlitchSlice", 1 },
        "Spell Glitch Slice", juce::StringArray { "1/32", "1/16", "1/8", "1/4", "1/2" }, 1));
    ranged("spellGlitchMix", "Spell Glitch Mix", 0.0f, 1.0f, 0.0f, 0.6f, pctText, "");
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "spellPitchShift", 1 },
        "Spell Pitch Shift", -12, 12, 12, juce::AudioParameterIntAttributes().withStringFromValueFunction(
            [](int v, int) { return (v > 0 ? "+" : "") + juce::String(v) + " st"; })));
    ranged("spellPitchGlide", "Spell Pitch Glide", 5.0f, 1000.0f, 120.0f, 120.0f, msText, "ms");
    ranged("spellPitchMix", "Spell Pitch Mix", 0.0f, 1.0f, 0.0f, 0.5f, pctText, "");
    ranged("spellSwellAttack", "Spell Swell Attack", 20.0f, 2000.0f, 400.0f, 450.0f, msText, "ms");
    ranged("spellSwellBloom", "Spell Swell Bloom", 0.0f, 1.0f, 0.0f, 0.6f, pctText, "");
    ranged("spellSwellMix", "Spell Swell Mix", 0.0f, 1.0f, 0.0f, 0.7f, pctText, "");
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "spellGlitchJump", 1 },
        "Spell Glitch Jump", -12, 12, 12, juce::AudioParameterIntAttributes().withStringFromValueFunction(
            [](int v, int) { return (v > 0 ? "+" : "") + juce::String(v) + " st"; })));
    ranged("spellPitchDetune", "Spell Pitch Detune", 0.0f, 50.0f, 0.0f, 7.0f,
           [](float v, int) { return juce::String(juce::roundToInt(v)) + " ct"; }, "ct");
    ranged("spellSwellSize", "Spell Swell Size", 0.0f, 1.0f, 0.0f, 0.7f, pctText, "");

    // Pedalboards: four slots per channel plus the amp's place among them.
    for (int ch = 0; ch < 2; ++ch)
    {
        const juce::String chName = ch == 0 ? "Arcane" : "Fae";
        for (int s = 0; s < mage::numSlots; ++s)
            layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { mage::slotParamID(ch, s), 1 },
                chName + " Slot " + juce::String(s + 1), mage::pedalNames(), mage::defaultBoard[ch][s],
                juce::AudioParameterChoiceAttributes().withAutomatable(false)));
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { mage::ampPosParamID(ch), 1 },
            chName + " Amp Position", 0, mage::numSlots, mage::defaultAmpPos[ch],
            juce::AudioParameterIntAttributes().withAutomatable(false)));
    }

    // Cabinet and output
    ranged("lowCut", "Low Cut", 20.0f, 500.0f, 90.0f, 70.0f, hzText, "Hz");
    ranged("highCut", "High Cut", 3000.0f, 20000.0f, 8000.0f, 12000.0f, hzText, "Hz");

    // Tuner overlay settings (not automatable; left out of presets).
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "tunerTuning", 1 }, "Tuner Tuning",
        mage::attuner::tuningLabels(), 0, juce::AudioParameterChoiceAttributes().withAutomatable(false)));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "tunerA4", 1 }, "Tuner Reference A4", 415, 466, 440,
        juce::AudioParameterIntAttributes().withAutomatable(false)
            .withStringFromValueFunction([](int v, int) { return juce::String(v) + " Hz"; })));
    layout.add(std::make_unique<Bool>(juce::ParameterID { "tunerMute", 1 }, "Tuner Mute", true));

    // The Orb: 7-band graphic EQ, off by default, in front of the amp unless set to Post.
    mage::orb::addParameters(layout, true, false);

    // Cab Room: three cabinet slots. Only A is on by default; B and C start at other mic
    // spots so switching one on gives a different colour straight away.
    const auto panText = [](float v, int)
    {
        const int pct = juce::roundToInt(std::abs(v) * 100.0f);
        return pct == 0 ? juce::String("C") : (v < 0.0f ? "L" : "R") + juce::String(pct);
    };
    const auto levelText = [](float v, int) { return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB"; };
    const auto fineMsText = [](float v, int) { return juce::String(v, 2) + " ms"; };
    const auto placeText = [](float v, int) { return mage::cab::micPlaceName(v); };
    const auto distText = [](float v, int) { return juce::String(mage::cab::micInches(v), 1) + " in"; };
    const float micXDefault[] = { mage::cab::refMicX, 0.8f, mage::cab::refMicX };
    const float micDistDefault[] = { mage::cab::refMicDist, mage::cab::refMicDist, 0.6f };
    for (int c = 0; c < mage::cab::numSlots; ++c)
    {
        const auto id = [c](const char* n) { return juce::ParameterID { mage::cab::paramID(c, n), 1 }; };
        const auto name = "Cab " + juce::String::charToString((juce::juce_wchar)('A' + c)) + " ";
        layout.add(std::make_unique<Bool>(id("On"), name + "On", c == 0));
        layout.add(std::make_unique<Float>(id("Level"), name + "Level", juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f),
            0.0f, Attr().withStringFromValueFunction(levelText).withLabel("dB")));
        layout.add(std::make_unique<Float>(id("Pan"), name + "Pan", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f),
            0.0f, Attr().withStringFromValueFunction(panText)));
        layout.add(std::make_unique<Float>(id("Delay"), name + "Delay",
            juce::NormalisableRange<float>(0.0f, mage::cab::maxUserDelayMs, 0.01f), 0.0f,
            Attr().withStringFromValueFunction(fineMsText).withLabel("ms")));
        layout.add(std::make_unique<Bool>(id("Invert"), name + "Polarity Invert", false));
        layout.add(std::make_unique<Float>(id("MicX"), name + "Mic Position", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
            micXDefault[c], Attr().withStringFromValueFunction(placeText)));
        layout.add(std::make_unique<Float>(id("MicDist"), name + "Mic Distance", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
            micDistDefault[c], Attr().withStringFromValueFunction(distText)));
    }
    knob("output", "Output", 7.0f);
    return layout;
}

// How hard the Arcane GAIN knob drives the preamp. Up to 3 it's one for one; from there it
// climbs slowly so rhythm settings stay tight, then picks up again towards 10.
static float arcaneDrive(float knob)
{
    const float top = juce::jmax(0.0f, knob - 6.0f);
    return knob <= 3.0f ? knob : 3.0f + 0.44f * (knob - 3.0f) + 0.05f * top * top;
}

static float arcaneMakeupDb(float knob)
{
    return 4.0f * juce::jlimit(0.0f, 1.0f, (knob - 3.0f) / 2.5f) - 1.2f * juce::jmax(0.0f, knob - 7.2f);
}

void MageAudioProcessor::prepareToPlay(double newSampleRate, int samplesPerBlock)
{
    sampleRate = newSampleRate;
    maxBlock = juce::jmax(1, samplesPerBlock);
    const double osRate = sampleRate * (1 << oversamplingOrder);

    mono.setSize(1, maxBlock, false, true, true);
    gateGains.setSize(1, maxBlock, false, true, true);

    oversampler.initProcessing(static_cast<size_t>(maxBlock));
    oversampler.reset();
    setLatencySamples(juce::roundToInt(oversampler.getLatencyInSamples()));

    transposer.prepare(sampleRate);
    transposeWet.reset(sampleRate, 0.02);
    transposeWet.setCurrentAndTargetValue(juce::roundToInt(p->transpose->load()) != 0 ? 1.0f : 0.0f);
    transposeActive = false;
    gate.prepare(sampleRate);
    octave.prepare(sampleRate);
    drive.prepare(osRate);
    preamp.prepare(osRate);
    for (auto* b : { &bass, &middle, &treble, &presence, &depth, &powerHP, &thump, &voiceScoop, &voiceAir, &voiceSub,
                     &presencePre, &depthPre })
        b->prepare(osRate);
    powerHP.setHighPass(65.0f, 0.7f);
    // Arcane's speaker voicing, on top of the shared cab: a broad low-end thump,
    // a gentle upper-mid scoop and a little more bite up top. Thump and air ease
    // off as the gain rises (see updateFilters) so heavy settings stay tight.
    voiceScoop.setPeak(630.0f, 1.0f, -5.0f);
    voiceSub.setHighPass(60.0f, 0.7f);   // keeps sub rumble out of the thump
    powerDC.prepare(osRate);
    cleanPreamp.prepare(osRate);
    cleanPresence.prepare(osRate);
    cleanDepth.prepare(osRate);
    cleanPowerDC.prepare(osRate);
    shimmer.prepare(sampleRate);
    phaser.prepare(sampleRate);
    chorus.prepare(sampleRate);
    compressor.prepare(sampleRate);
    spellGlitch.prepare(sampleRate);
    spellPitch.prepare(sampleRate);
    spellSwell.prepare(sampleRate);
    spellDry.setSize(2, maxBlock, false, true, true);
    spellCastS.reset(sampleRate, 0.06);
    spellCastS.setCurrentAndTargetValue(0.0f);
    lastSpellType = -1;
    driveOversampler.initProcessing(static_cast<size_t>(maxBlock));
    driveOversampler.reset();
    scratch.setSize(3, maxBlock, false, true, true);
    for (auto& s : pedalOn) { s.reset(sampleRate, 0.03); s.setCurrentAndTargetValue(0.0f); }
    placement.fill(0);
    pedalWasOn.fill(false);
    compOnS.reset(sampleRate, 0.03);
    compOnS.setCurrentAndTargetValue(p->compEnabled->load() > 0.5f ? 1.0f : 0.0f);
    for (auto* b : { &lowCut1, &lowCut2, &highCut1, &highCut2, &lowCutR1, &lowCutR2, &highCutR1, &highCutR2 })
        b->prepare(sampleRate);

    orbPre.prepare(sampleRate, 1);
    orbPost.prepare(sampleRate, 2);
    orbTap.setSampleRate(sampleRate);
    tunerTap.prepare(sampleRate);
    tunerGain.reset(sampleRate, 0.02);
    tunerGain.setCurrentAndTargetValue(1.0f);
    cabRoom.prepare(sampleRate, maxBlock);
    cabOut.setSize(2, maxBlock, false, true, true);
    {
        const juce::ScopedLock lock(cabLock);
        for (int c = 0; c < mage::cab::numSlots; ++c)
        {
            const auto& src = cabSources[(size_t)c];
            if (src.ir.getNumSamples() > 0)
                cabRoom.loadIR(c, juce::AudioBuffer<float>(src.ir), src.irRate);
            else
                cabRoom.useBuiltIn(c);
        }
    }

    const juce::dsp::ProcessSpec stereoSpec { sampleRate, static_cast<juce::uint32>(maxBlock), 2 };
    delay.setMaximumDelayInSamples(static_cast<int>(sampleRate * 2.6));
    delay.prepare(stereoSpec);
    delay.reset();
    for (auto& d : delayDamp) { d.setCutoff(sampleRate, 4500.0f); d.reset(); }
    reverb.prepare(stereoSpec);
    reverb.reset();

    // Smoothers
    for (auto* s : { &stage1Gain, &stage2Gain, &stage3Gain, &powerDrive, &arcaneMakeup, &cleanGain, &cleanPower, &cleanMakeup })
        s->reset(osRate, 0.04);
    channelMix.reset(osRate, 0.06);
    for (auto* s : { &outputGain, &octaveMixS, &delayMixS, &delayFeedbackS })
        s->reset(sampleRate, 0.03);
    shimmerMixS.reset(sampleRate, 0.08);
    delaySamplesS.reset(sampleRate, 0.25);

    stage1Gain.setCurrentAndTargetValue(1.0f);
    stage2Gain.setCurrentAndTargetValue(1.0f);
    stage3Gain.setCurrentAndTargetValue(1.0f);
    powerDrive.setCurrentAndTargetValue(1.0f);
    arcaneMakeup.setCurrentAndTargetValue(1.0f);
    cleanGain.setCurrentAndTargetValue(1.0f);
    cleanPower.setCurrentAndTargetValue(1.0f);
    cleanMakeup.setCurrentAndTargetValue(1.0f);
    channelMix.setCurrentAndTargetValue(p->ampChannel->load() > 0.5f ? 1.0f : 0.0f);
    shimmerMixS.setCurrentAndTargetValue(0.0f);
    outputGain.setCurrentAndTargetValue(dbToGain(knobDb(p->output->load(), 12.0f) - 10.0f));
    octaveMixS.setCurrentAndTargetValue(0.0f);
    delayMixS.setCurrentAndTargetValue(0.0f);
    delayFeedbackS.setCurrentAndTargetValue(p->delayFeedback->load());
    delaySamplesS.setCurrentAndTargetValue(static_cast<float>(sampleRate * p->delayTime->load() * 0.001));

    updateFilters(true);
}

void MageAudioProcessor::updateFilters(bool force)
{
    auto changed = [force](float& last, float now) { if (force || std::abs(last - now) > 1.0e-4f) { last = now; return true; } return false; };

    if (changed(lastBass, p->bass->load()))         bass.setLowShelf(110.0f, 0.7f, knobDb(lastBass));
    if (changed(lastMid, p->mid->load()))           middle.setPeak(700.0f, 0.7f, knobDb(lastMid));
    if (changed(lastTreble, p->treble->load()))     treble.setHighShelf(3200.0f, 0.7f, knobDb(lastTreble));
    // Arcane PRESENCE goes into the power-stage saturation, so a boost there adds grit
    // rather than just treble. On top of that it bites harder as MASTER goes up: past
    // master 4 an extra share (up to +60% at 10) is added after the saturation.
    // At low master it measures as before; at noon nothing changes at any master.
    const bool presenceMoved = changed(lastPresence, p->presence->load());
    const bool masterMoved = changed(lastPresenceMaster, p->master->load());
    if (presenceMoved || masterMoved)
    {
        const float db = knobDb(lastPresence, 9.0f);
        const float bite = 0.6f * juce::jlimit(0.0f, 1.0f, (lastPresenceMaster - 4.0f) / 6.0f);
        presencePre.setHighShelf(3800.0f, 0.6f, db);
        presence.setHighShelf(3800.0f, 0.6f, bite * db);
    }
    if (presenceMoved)
        cleanPresence.setHighShelf(4500.0f, 0.6f, knobDb(lastPresence, 8.0f));
    if (changed(lastVoiceGain, p->gain->load()))
    {
        const float over = juce::jmax(0.0f, arcaneDrive(lastVoiceGain) - 5.8f);
        thump.setPeak(80.0f, 0.5f, 13.0f - 1.2f * over);
        voiceAir.setHighShelf(5000.0f, 0.7f, 7.5f - 1.8f * over);
    }
    if (changed(lastDepth, p->depth->load()))
    {
        // Arcane DEPTH is driven into the power stage harder than it's heard (130%, with
        // the extra 30% taken back out afterwards): clean it measures as before, cranked
        // a depth boost gets squeezed so the low end tightens up.
        depthPre.setPeak(100.0f, 0.8f, 1.3f * knobDb(lastDepth, 9.0f));
        depth.setPeak(100.0f, 0.8f, -0.3f * knobDb(lastDepth, 9.0f));
        cleanDepth.setPeak(100.0f, 0.8f, knobDb(lastDepth, 7.0f));
    }
    {
        const bool a = changed(lastCleanBass, p->bass->load());
        const bool b = changed(lastCleanMid, p->mid->load());
        const bool c = changed(lastCleanTreble, p->treble->load());
        if (a || b || c)
            cleanPreamp.setTone(lastCleanBass, lastCleanMid, lastCleanTreble);
    }
    if (changed(lastLowCut, p->lowCut->load()))
    {
        lowCut1.setHighPass(lastLowCut, 0.54f);
        lowCut2.setHighPass(lastLowCut, 1.31f);   // 4th-order Butterworth pair
        lowCutR1.setHighPass(lastLowCut, 0.54f);
        lowCutR2.setHighPass(lastLowCut, 1.31f);
    }
    if (changed(lastHighCut, p->highCut->load()))
    {
        highCut1.setLowPass(lastHighCut, 0.54f);
        highCut2.setLowPass(lastHighCut, 1.31f);
        highCutR1.setLowPass(lastHighCut, 0.54f);
        highCutR2.setLowPass(lastHighCut, 1.31f);
    }
    if (changed(lastDriveTone, p->driveTone->load())) drive.setTone(lastDriveTone);
    if (changed(lastOctTone, p->octaveTone->load()))  octave.setTone(lastOctTone);
}

void MageAudioProcessor::releaseResources()
{
    delay.reset();
    reverb.reset();
    oversampler.reset();
}

bool MageAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    return outOk && inOk;
}

void MageAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    // MIDI-learned controls update their parameters first so they take effect this block.
    midiLearn.process(midi);
    midi.clear();
    const int n = buffer.getNumSamples();
    const int numOut = getTotalNumOutputChannels();
    if (n == 0 || buffer.getNumChannels() == 0)
        return;

    if (n > maxBlock) // defensive: hosts should never exceed the prepared size
    {
        buffer.clear();
        return;
    }

    // ---- Guitar is mono: process input channel 1, fan out at the end. ----
    auto* m = mono.getWritePointer(0);
    juce::FloatVectorOperations::copy(m, buffer.getReadPointer(0), n);
    tunerTap.push(m, n);   // the tuner hears the guitar as it comes in
    inputPeak.store(juce::jmax(inputPeak.load(), juce::FloatVectorOperations::findMaximum(m, n),
                               -juce::FloatVectorOperations::findMinimum(m, n)));

    const auto& P = *p;
    updateFilters(false);

    // ---- Transpose (first in the chain, so the gate follows the shifted signal) ----
    {
        const int semis = juce::roundToInt(P.transpose->load());
        transposeWet.setTargetValue(semis != 0 ? 1.0f : 0.0f);
        if (semis != 0)
            transposer.setSemitones(static_cast<float>(semis));   // keep the last shift while fading out
        if (semis != 0 || transposeWet.isSmoothing())
        {
            if (!transposeActive)
            {
                transposer.engage();
                transposeActive = true;
            }
            for (int i = 0; i < n; ++i)
            {
                const float shifted = transposer.process(m[i]);
                m[i] += (shifted - m[i]) * transposeWet.getNextValue();
            }
        }
        else
        {
            transposeActive = false;
            for (int i = 0; i < n; ++i)
                transposer.feed(m[i]);
        }
    }

    const bool fae = P.ampChannel->load() > 0.5f;
    const int board = fae ? 1 : 0;
    const bool gateOn = P.gateEnabled->load() > 0.5f;
    const bool gatePost = P.gatePost->load() > 0.5f;

    // ---- Pedalboard: which pedals run before and after the amp, in board order ----
    int order[2][mage::numSlots] {};
    int count[2] { 0, 0 };
    {
        const int ampPos = juce::jlimit(0, mage::numSlots, juce::roundToInt(P.ampPos[board]->load()));
        std::array<int, mage::numPedals> now {};
        for (int s = 0; s < mage::numSlots; ++s)
        {
            const int type = juce::jlimit(0, mage::numPedals - 1, juce::roundToInt(P.slot[board][s]->load()));
            if (now[(size_t)type] != 0)
                continue;   // duplicate (only possible via host automation): first one wins
            const int section = s < ampPos ? 1 : 2;
            now[(size_t)type] = section;
            order[section - 1][count[section - 1]++] = type;
        }
        for (int t = 0; t < mage::numPedals; ++t)
        {
            if (now[(size_t)t] != placement[(size_t)t])
            {
                // Added, removed, or moved across the amp: start from a clean state.
                resetPedalState(t);
                pedalOn[(size_t)t].setCurrentAndTargetValue(0.0f);
                pedalWasOn[(size_t)t] = false;
            }
            placement[(size_t)t] = now[(size_t)t];
        }
    }

    // ---- Noise gate (detector on the dry input) ----
    auto* gg = gateGains.getWritePointer(0);
    if (gateOn)
    {
        gate.setParameters(P.gate->load(), P.gateDecay->load());
        for (int i = 0; i < n; ++i)
            gg[i] = gate.process(m[i]);
        if (!gatePost)
            juce::FloatVectorOperations::multiply(m, gg, n);
    }
    gateIsOpen.store(!gateOn || gate.isOpen());

    // ---- Compressor (front of the chain, after the gate) ----
    const bool compOn = P.compEnabled->load() > 0.5f;
    compOnS.setTargetValue(compOn ? 1.0f : 0.0f);
    if (compOn || compOnS.isSmoothing())
    {
        compressor.setParameters(P.compSustain->load(), P.compLevel->load(), P.compParallel->load() > 0.5f);
        for (int i = 0; i < n; ++i)
        {
            const float y = compressor.process(m[i]);
            m[i] += (y - m[i]) * compOnS.getNextValue();
        }
    }

    // ---- Pedals before the amp (mono) ----
    for (int k = 0; k < count[0]; ++k)
        runPedal(order[0][k], m, nullptr, n);

    // ---- The Orb, Pre: right in front of the amp, like an EQ pedal ----
    const auto orbSettings = mage::orb::readSettings(state);
    const bool orbIsPost = state.getRawParameterValue(mage::orb::placeID())->load() > 0.5f;
    orbPre.set(orbSettings, !orbIsPost);
    orbPost.set(orbSettings, orbIsPost);
    {
        float* orbChans[] = { m };
        orbPre.process(orbChans, 1, n);
    }
    if (!orbIsPost)
        orbTap.push(m, nullptr, n);

    // ---- Oversampled amp: preamp -> tone stack -> power amp ----
    const float gainKnob = P.gain->load();
    // Arcane: see arcaneDrive(). Every stage clips a little instead of everything at once,
    // so pick attack and the gaps between chugs survive at rhythm settings.
    const float driveKnob = arcaneDrive(gainKnob);
    const float hot = juce::jmax(0.0f, driveKnob - 5.0f);
    stage1Gain.setTargetValue(dbToGain(4.0f + driveKnob * 2.6f + hot * 1.2f));
    stage2Gain.setTargetValue(dbToGain(-4.0f + driveKnob * 2.2f + hot * 1.0f));
    stage3Gain.setTargetValue(dbToGain(-14.0f + driveKnob * 1.8f));
    // Less clipping is quieter; this gives most of that back without running out of headroom.
    arcaneMakeup.setTargetValue(dbToGain(arcaneMakeupDb(gainKnob)));
    powerDrive.setTargetValue(dbToGain(-10.0f + P.master->load() * 1.6f));
    cleanGain.setTargetValue(dbToGain(-7.0f + gainKnob * 1.7f));
    cleanPower.setTargetValue(dbToGain(-5.0f + P.master->load() * 1.0f));
    // Level-match the clean channel: give back part of the gain/master boost so the
    // knobs mostly change character, not loudness.
    cleanMakeup.setTargetValue(dbToGain(4.5f - 0.6f * (gainKnob * 1.7f - 7.0f) - 0.5f * (P.master->load() - 5.0f)));
    channelMix.setTargetValue(fae ? 1.0f : 0.0f);

    float* chans[] = { m };
    juce::dsp::AudioBlock<float> monoBlock(chans, 1, static_cast<size_t>(n));
    auto up = oversampler.processSamplesUp(monoBlock);
    float* u = up.getChannelPointer(0);
    const int nu = static_cast<int>(up.getNumSamples());
    for (int i = 0; i < nu; ++i)
    {
        const float in = u[i];
        const float cm = channelMix.getNextValue();   // 0 = Arcane, 1 = Fae (crossfades on switch)
        float arcane = 0.0f, clean = 0.0f;
        if (cm < 1.0f)
        {
            float x = preamp.process(in, stage1Gain.getNextValue(), stage2Gain.getNextValue(), stage3Gain.getNextValue());
            x = bass.process(x);
            x = middle.process(x);
            x = treble.process(x);
            // Power amp: master pushes the output stage into saturation. Presence and
            // depth work through it (see updateFilters), so they react to MASTER.
            x = presencePre.process(depthPre.process(powerHP.process(x)));
            x = mage::dsp::tubeClip(x * powerDrive.getNextValue() * 1.3f, 0.03f);
            x = powerDC.process(x);
            x = presence.process(x);
            x = depth.process(x);
            x = voiceAir.process(voiceScoop.process(thump.process(voiceSub.process(x))));
            arcane = x * 0.66f * arcaneMakeup.getNextValue();
        }
        if (cm > 0.0f)
        {
            // Fae clean: headroom-rich power stage that only blooms when the master is up.
            float x = cleanPreamp.process(in, cleanGain.getNextValue());
            x = mage::dsp::tubeClip(x * cleanPower.getNextValue(), 0.04f);
            x = cleanPowerDC.process(x);
            x = cleanPresence.process(x);
            x = cleanDepth.process(x);
            clean = x * 1.25f * cleanMakeup.getNextValue();
        }
        u[i] = arcane + (clean - arcane) * cm;
    }
    oversampler.processSamplesDown(monoBlock);

    if (gateOn && gatePost)
        juce::FloatVectorOperations::multiply(m, gg, n);

    // ---- Cabinet: the Cab Room turns the mono amp into a stereo pair ----
    {
        std::array<mage::cab::CabRoom::SlotParams, mage::cab::numSlots> cabParams;
        for (int c = 0; c < mage::cab::numSlots; ++c)
        {
            const auto& k = P.cab[c];
            auto& cp = cabParams[(size_t)c];
            cp.on = k.on->load() > 0.5f;
            cp.invert = k.invert->load() > 0.5f;
            cp.levelDb = k.level->load();
            cp.pan = k.pan->load();
            cp.delayMs = k.delay->load();
            cp.micX = k.micX->load();
            cp.micDist = k.micDist->load();
        }
        cabRoom.setSlots(cabParams, cabSolo.load());
    }
    auto* cabL = cabOut.getWritePointer(0);
    auto* cabR = cabOut.getWritePointer(1);
    cabRoom.process(m, cabL, cabR, n);
    for (int i = 0; i < n; ++i)
    {
        cabL[i] = highCut2.process(highCut1.process(lowCut2.process(lowCut1.process(cabL[i]))));
        cabR[i] = highCutR2.process(highCutR1.process(lowCutR2.process(lowCutR1.process(cabR[i]))));
    }

    // ---- The Orb, Post: after the cab, like a mixing EQ (stereo) ----
    {
        float* orbChans[] = { cabL, cabR };
        orbPost.process(orbChans, 2, n);
    }
    if (orbIsPost)
        orbTap.push(cabL, cabR, n);

    // ---- Out to the bus (a mono output gets both sides) ----
    const int outCh = juce::jmin(2, numOut, buffer.getNumChannels());
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);
    if (outCh == 1)
    {
        buffer.addFrom(0, 0, cabOut, 0, 0, n, 0.5f);
        buffer.addFrom(0, 0, cabOut, 1, 0, n, 0.5f);
    }
    else if (outCh == 2)
    {
        buffer.copyFrom(0, 0, cabOut, 0, 0, n);
        buffer.copyFrom(1, 0, cabOut, 1, 0, n);
    }

    // ---- Pedals after the amp (stereo) ----
    if (outCh > 0)
        for (int k = 0; k < count[1]; ++k)
            runPedal(order[1][k], buffer.getWritePointer(0), outCh > 1 ? buffer.getWritePointer(1) : nullptr, n);

    // ---- Output level ----
    outputGain.setTargetValue(dbToGain(knobDb(P.output->load(), 12.0f) - 10.0f));
    if (outputGain.isSmoothing())
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = outputGain.getNextValue();
            for (int ch = 0; ch < outCh; ++ch)
                buffer.getWritePointer(ch)[i] *= g;
        }
    }
    else
    {
        for (int ch = 0; ch < outCh; ++ch)
            buffer.applyGain(ch, 0, n, outputGain.getTargetValue());
    }

    // ---- Tuner mute: silent while the tuner is open, if its MUTE AMP switch is on ----
    const bool tunerMutes = tunerOpen.load() && state.getRawParameterValue("tunerMute")->load() > 0.5f;
    tunerGain.setTargetValue(tunerMutes ? 0.0f : 1.0f);
    if (tunerGain.isSmoothing() || tunerMutes)
        for (int i = 0; i < n; ++i)
        {
            const float g = tunerGain.getNextValue();
            for (int ch = 0; ch < outCh; ++ch)
                buffer.getWritePointer(ch)[i] *= g;
        }

    float peak = 0.0f;
    for (int ch = 0; ch < outCh; ++ch)
        peak = juce::jmax(peak, buffer.getMagnitude(ch, 0, n));
    outputPeak.store(juce::jmax(outputPeak.load(), peak));
}

// ---------------------------------------------------------------------------
// Pedalboard
void MageAudioProcessor::resetPedalState(int type)
{
    switch (static_cast<mage::Pedal>(type))
    {
        case mage::Pedal::octave:  octave.reset(); octaveMixS.setCurrentAndTargetValue(p->octaveMix->load()); break;
        case mage::Pedal::drive:   drive.reset(); driveOversampler.reset(); break;
        case mage::Pedal::shimmer: shimmer.reset(); shimmerMixS.setCurrentAndTargetValue(p->shimmerMix->load()); break;
        case mage::Pedal::phaser:  phaser.reset(); break;
        case mage::Pedal::chorus:  chorus.reset(); break;
        case mage::Pedal::delay:
            delay.reset();
            for (auto& d : delayDamp) d.reset();
            delayMixS.setCurrentAndTargetValue(p->delayMix->load());
            delayFeedbackS.setCurrentAndTargetValue(p->delayFeedback->load());
            break;
        case mage::Pedal::reverb:  reverb.reset(); break;
        case mage::Pedal::spell:
            spellGlitch.reset(); spellPitch.reset(); spellSwell.reset();
            spellCastS.setCurrentAndTargetValue(p->spellCast->load() > 0.5f ? 1.0f : 0.0f);
            break;
    }
}

void MageAudioProcessor::runPedal(int type, float* L, float* R, int n)
{
    const auto pedal = static_cast<mage::Pedal>(type);
    const bool on = p->enabled[(size_t)type]->load() > 0.5f;
    auto& fade = pedalOn[(size_t)type];
    fade.setTargetValue(on ? 1.0f : 0.0f);
    if (!on && !fade.isSmoothing())
    {
        pedalWasOn[(size_t)type] = false;
        return;
    }
    if (on && !pedalWasOn[(size_t)type])
        resetPedalState(type);   // no stale tails from the last time it was on
    pedalWasOn[(size_t)type] = on;

    const bool crossfade = fade.isSmoothing() || fade.getCurrentValue() < 1.0f;
    float* dryL = scratch.getWritePointer(0);
    float* dryR = scratch.getWritePointer(1);
    if (crossfade)
    {
        juce::FloatVectorOperations::copy(dryL, L, n);
        if (R != nullptr)
            juce::FloatVectorOperations::copy(dryR, R, n);
    }

    processPedal(pedal, L, R, n);

    if (crossfade)
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = fade.getNextValue();
            L[i] = dryL[i] + (L[i] - dryL[i]) * g;
            if (R != nullptr)
                R[i] = dryR[i] + (R[i] - dryR[i]) * g;
        }
    }
}

void MageAudioProcessor::processPedal(mage::Pedal pedal, float* L, float* R, int n)
{
    const auto& P = *p;
    switch (pedal)
    {
        case mage::Pedal::octave:
        {
            octaveMixS.setTargetValue(P.octaveMix->load());
            const float level = dbToGain(knobDb(P.octaveLevel->load(), 10.0f));
            for (int i = 0; i < n; ++i)
            {
                const float mix = octaveMixS.getNextValue();
                const float in = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
                const float o = octave.process(in) * mix * level;
                L[i] = L[i] * (1.0f - mix) + o;
                if (R != nullptr)
                    R[i] = R[i] * (1.0f - mix) + o;
            }
            break;
        }
        case mage::Pedal::drive:
        {
            const float amount = P.drive->load() * 0.1f;
            const float level = dbToGain(knobDb(P.driveLevel->load(), 10.0f));
            const bool boost = P.driveBoost->load() > 0.5f;
            float* x = L;
            if (R != nullptr)
            {
                x = scratch.getWritePointer(2);
                for (int i = 0; i < n; ++i)
                    x[i] = 0.5f * (L[i] + R[i]);
            }
            float* chans[] = { x };
            juce::dsp::AudioBlock<float> block(chans, 1, static_cast<size_t>(n));
            auto up = driveOversampler.processSamplesUp(block);
            float* u = up.getChannelPointer(0);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                u[i] = drive.process(u[i], amount, level, boost);
            driveOversampler.processSamplesDown(block);
            if (R != nullptr)
            {
                juce::FloatVectorOperations::copy(L, x, n);
                juce::FloatVectorOperations::copy(R, x, n);
            }
            break;
        }
        case mage::Pedal::shimmer:
        {
            shimmer.setParameters(P.shimmerDecay->load(), P.shimmerAmount->load(), P.shimmerTone->load(),
                                  P.shimmerFifth->load() > 0.5f);
            shimmerMixS.setTargetValue(P.shimmerMix->load());
            for (int i = 0; i < n; ++i)
            {
                const float in = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
                float wl = 0.0f, wr = 0.0f;
                shimmer.process(in, wl, wr);
                const float mix = shimmerMixS.getNextValue();
                const float dry = 1.0f - 0.3f * mix;
                if (R != nullptr)
                {
                    L[i] = L[i] * dry + wl * mix * 0.9f;
                    R[i] = R[i] * dry + wr * mix * 0.9f;
                }
                else
                {
                    L[i] = L[i] * dry + (wl + wr) * 0.5f * mix * 0.9f;
                }
            }
            break;
        }
        case mage::Pedal::phaser:
            phaser.setParameters(P.phaserRate->load(), P.phaserDepth->load(), P.phaserFeedback->load(),
                                 P.phaserMix->load(), P.phaserStages->load() > 0.5f);
            for (int i = 0; i < n; ++i)
                phaser.process(L[i], R != nullptr ? R + i : nullptr);
            break;
        case mage::Pedal::chorus:
            chorus.setParameters(P.chorusRate->load(), P.chorusDepth->load(), P.chorusTone->load(),
                                 P.chorusMix->load(), P.chorusVibrato->load() > 0.5f);
            for (int i = 0; i < n; ++i)
                chorus.process(L[i], R != nullptr ? R + i : nullptr);
            break;
        case mage::Pedal::delay:
        {
            double targetSamples = sampleRate * P.delayTime->load() * 0.001;
            if (P.delaySync->load() > 0.5f)
                if (auto* head = getPlayHead())
                    if (auto pos = head->getPosition())
                        if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 20.0)
                            targetSamples = sampleRate * 60.0 / *bpm * delayDivisionBeats(juce::roundToInt(P.delayDivision->load()));
            const float maxD = static_cast<float>(delay.getMaximumDelayInSamples() - 2);
            const float stereoOffset = R != nullptr ? static_cast<float>(sampleRate * 0.009) : 0.0f;
            delaySamplesS.setTargetValue(juce::jlimit(1.0f, maxD - stereoOffset, static_cast<float>(targetSamples)));
            delayMixS.setTargetValue(P.delayMix->load());
            delayFeedbackS.setTargetValue(P.delayFeedback->load());
            float* chs[] = { L, R };
            const int numCh = R != nullptr ? 2 : 1;
            for (int i = 0; i < n; ++i)
            {
                const float d = delaySamplesS.getNextValue();
                const float mix = delayMixS.getNextValue();
                const float fb = delayFeedbackS.getNextValue();
                for (int ch = 0; ch < numCh; ++ch)
                {
                    float* s = chs[ch];
                    const float wet = delayDamp[ch].process(delay.popSample(ch, d + (ch == 1 ? stereoOffset : 0.0f)));
                    delay.pushSample(ch, s[i] + wet * fb);
                    s[i] = s[i] * (1.0f - 0.4f * mix) + wet * mix;
                }
            }
            break;
        }
        case mage::Pedal::reverb:
        {
            juce::dsp::Reverb::Parameters rp;
            const float mix = P.reverbMix->load();
            rp.roomSize = juce::jlimit(0.0f, 1.0f, 0.3f + 0.69f * (P.reverbSize->load() * 0.6f + P.reverbDecay->load() * 0.4f));
            rp.damping = 1.0f - P.reverbTone->load();
            rp.wetLevel = mix * 0.6f;
            rp.dryLevel = (1.0f - mix * 0.3f) * 0.5f;   // juce::Reverb doubles the dry path internally
            rp.width = 1.0f;
            reverb.setParameters(rp);
            float* chs[] = { L, R };
            juce::dsp::AudioBlock<float> block(chs, R != nullptr ? 2u : 1u, static_cast<size_t>(n));
            juce::dsp::ProcessContextReplacing<float> ctx(block);
            reverb.process(ctx);
            break;
        }
        case mage::Pedal::spell:
            processSpellPedal(L, R, n);
            break;
    }
}

// The Spell pedal: a compact MAGE Spell. CAST does something different per spell:
// Glitch fires every step, Pitch turns the harmony into a fully wet whammy, Swell blooms.
void MageAudioProcessor::processSpellPedal(float* L, float* R, int n)
{
    const auto& P = *p;
    const int type = juce::jlimit(0, 2, juce::roundToInt(P.spellType->load()));
    const bool cast = P.spellCast->load() > 0.5f;
    if (type != lastSpellType)
    {
        if (type == 0) spellGlitch.reset();
        if (type == 1) spellPitch.reset();
        if (type == 2) spellSwell.reset();
        lastSpellType = type;
    }
    if (type == 0)
    {
        double bpm = 120.0, ppq = -1.0;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                    if (auto q = pos->getPpqPosition()) ppq = *q;
            }
        static constexpr float slices[] = { 0.125f, 0.25f, 0.5f, 1.0f, 2.0f };
        mage::spell::Glitch::Params gp;
        gp.mode = mage::spell::Glitch::scatter;
        gp.sliceBeats = slices[juce::jlimit(0, 4, juce::roundToInt(P.spellGlitchSlice->load()))];
        gp.density = P.spellGlitchDensity->load();
        gp.jumpSemis = P.spellGlitchJump->load();
        gp.mix = cast ? juce::jmax(0.85f, P.spellGlitchMix->load()) : P.spellGlitchMix->load();
        gp.cast = cast;
        spellGlitch.setTransport(bpm, ppq);
        spellGlitch.process(L, R, n, gp);
    }
    else if (type == 1)
    {
        // Run the shifter as a pure wet voice, then blend: harmony (dry + voice)
        // crossfading into whammy (voice only) as CAST engages.
        float* dl = spellDry.getWritePointer(0);
        float* dr = spellDry.getWritePointer(1);
        juce::FloatVectorOperations::copy(dl, L, n);
        if (R != nullptr) juce::FloatVectorOperations::copy(dr, R, n);
        mage::spell::Pitch::Params pp;
        pp.mode = mage::spell::Pitch::harmony;
        pp.shiftSemis = P.spellPitchShift->load();
        pp.whammy = 1.0f;
        pp.glideMs = P.spellPitchGlide->load();
        pp.detuneCents = P.spellPitchDetune->load();
        pp.mix = 1.0f;
        spellPitch.process(L, R, n, pp);
        const float mix = P.spellPitchMix->load();
        spellCastS.setTargetValue(cast ? 1.0f : 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const float c = spellCastS.getNextValue();
            const float dryG = 1.0f - c, wetG = mix * (1.0f - c) + c;
            L[i] = dl[i] * dryG + (L[i] - dl[i]) * wetG;
            if (R != nullptr) R[i] = dr[i] * dryG + (R[i] - dr[i]) * wetG;
        }
    }
    else
    {
        mage::spell::Swell::Params sp;
        sp.mode = cast ? mage::spell::Swell::bloom : mage::spell::Swell::swell;
        sp.attackMs = P.spellSwellAttack->load();
        sp.bloom = P.spellSwellBloom->load();
        sp.size = P.spellSwellSize->load();
        sp.mix = P.spellSwellMix->load();
        spellSwell.process(L, R, n, sp);
        // The reverb tail builds on dense amp tones; keep the pedal's level close to bypass.
        spellCastS.setTargetValue(cast ? 1.0f : 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const float g = 0.8f - 0.2f * spellCastS.getNextValue();
            L[i] *= g;
            if (R != nullptr) R[i] *= g;
        }
    }
}

void MageAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    auto tree = state.copyState();
    tree.removeProperty("cabinetIRPath", nullptr);   // pre-Cab Room sessions
    tree.removeChild(tree.getChildWithName(mage::MidiLearn::treeType), nullptr);
    tree.appendChild(midiLearn.toValueTree(), nullptr);
    tree.removeChild(tree.getChildWithName("CabRoom"), nullptr);
    tree.appendChild(cabSourcesToTree(), nullptr);
    juce::MemoryOutputStream stream(destination, false);
    tree.writeToStream(stream);
}

void MageAudioProcessor::setStateInformation(const void* data, int size)
{
    auto tree = juce::ValueTree::readFromData(data, static_cast<size_t>(size));
    if (!tree.isValid() || !tree.hasType(state.state.getType()))
        return;

    // The MIDI map travels with the session but lives outside the parameter tree.
    // Older sessions without one keep the user's default map.
    if (auto map = tree.getChildWithName(mage::MidiLearn::treeType); map.isValid())
    {
        midiLearn.fromValueTree(map);
        tree.removeChild(map, nullptr);
    }

    // Cab slot files. Sessions from before the Cab Room had one IR, which becomes slot A.
    auto cabTree = tree.getChildWithName("CabRoom");
    if (cabTree.isValid())
        tree.removeChild(cabTree, nullptr);
    else
    {
        cabTree = juce::ValueTree("CabRoom");
        juce::ValueTree slotA("Slot");
        slotA.setProperty("index", 0, nullptr);
        slotA.setProperty("path", tree.getProperty("cabinetIRPath").toString(), nullptr);
        cabTree.appendChild(slotA, nullptr);
    }
    tree.removeProperty("cabinetIRPath", nullptr);

    state.replaceState(tree);
    undoManager.clearUndoHistory();
    cabSourcesFromTree(cabTree);
}

// ---------------------------------------------------------------------------
// Cab Room slots
static bool isIRFile(const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff";
}

bool MageAudioProcessor::loadCabIR(int slot, const juce::File& file)
{
    if (!juce::isPositiveAndBelow(slot, mage::cab::numSlots) || !file.existsAsFile() || !isIRFile(file))
        return false;

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->numChannels < 1 || reader->lengthInSamples < 8 || reader->sampleRate <= 0.0)
        return false;

    // Only the first channel is used (the amp is mono until the Cab Room). Anything past
    // two seconds is room tail, not cabinet.
    const int length = (int)juce::jmin<juce::int64>(reader->lengthInSamples, (juce::int64)(reader->sampleRate * 2.0));
    juce::AudioBuffer<float> raw(1, length);
    reader->read(&raw, 0, length, 0, true, false);
    const float peak = raw.getMagnitude(0, 0, length);
    if (peak <= 0.0f)
        return false;

    // Keep the file's own timing: IR packs often offset distant mics on purpose, and
    // blending (and auto-align) depends on it. Only a long silent lead-in (over 10 ms,
    // below -80 dB of the peak) is cut back, since it would just add latency.
    const auto* r = raw.getReadPointer(0);
    int silent = 0;
    while (silent < length - 8 && std::abs(r[silent]) < peak * 1.0e-4f)
        ++silent;
    const int keep = (int)(reader->sampleRate * 0.010);
    const int start = juce::jmax(0, silent - keep);
    juce::AudioBuffer<float> ir(1, length - start);
    ir.copyFrom(0, 0, raw, 0, start, length - start);

    // 48 kHz copy of the first ~85 ms for auto-align.
    constexpr double analysisRate = 48000.0;
    const double speed = reader->sampleRate / analysisRate;
    const int analysisLength = juce::jmin(4096, (int)((length - start) / speed) - 4);
    std::vector<float> analysis((size_t)juce::jmax(0, analysisLength), 0.0f);
    if (analysisLength > 0)
    {
        juce::LagrangeInterpolator interp;
        interp.process(speed, ir.getReadPointer(0), analysis.data(), analysisLength);
    }

    {
        const juce::ScopedLock lock(cabLock);
        auto& src = cabSources[(size_t)slot];
        src.path = file.getFullPathName();
        src.name = file.getFileNameWithoutExtension();
        src.missing = false;
        src.ir.makeCopyOf(ir);
        src.irRate = reader->sampleRate;
        src.analysis = std::move(analysis);
    }
    cabRoom.loadIR(slot, std::move(ir), reader->sampleRate);
    ++cabSourceVersion;
    return true;
}

void MageAudioProcessor::clearCabSource(int slot)
{
    const juce::ScopedLock lock(cabLock);
    auto& src = cabSources[(size_t)slot];
    src.path.clear();
    src.name.clear();
    src.missing = false;
    src.ir.setSize(0, 0);
    src.irRate = 0.0;
    src.analysis.clear();
}

void MageAudioProcessor::useBuiltInCab(int slot)
{
    if (!juce::isPositiveAndBelow(slot, mage::cab::numSlots))
        return;
    // Only flip the flag on the audio side: the slot falls back to the built-in voicing.
    cabRoom.useBuiltIn(slot);
    clearCabSource(slot);
    ++cabSourceVersion;
}

bool MageAudioProcessor::stepCabIR(int slot, int delta)
{
    const auto current = getCabIRFile(slot);
    const auto folder = current.getParentDirectory();
    if (current == juce::File() || !folder.isDirectory())
        return false;
    juce::Array<juce::File> files;
    for (const auto& f : folder.findChildFiles(juce::File::findFiles, false))
        if (isIRFile(f) && !f.getFileName().startsWith("."))
            files.add(f);
    if (files.isEmpty())
        return false;
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
              { return a.getFileName().compareNatural(b.getFileName()) < 0; });
    int index = files.indexOf(current);
    index = index < 0 ? (delta > 0 ? 0 : files.size() - 1) : (index + delta + files.size()) % files.size();
    return loadCabIR(slot, files[index]);
}

bool MageAudioProcessor::cabUsesIR(int slot) const
{
    const juce::ScopedLock lock(cabLock);
    return cabSources[(size_t)slot].ir.getNumSamples() > 0;
}

bool MageAudioProcessor::isCabIRMissing(int slot) const
{
    const juce::ScopedLock lock(cabLock);
    return cabSources[(size_t)slot].missing;
}

juce::String MageAudioProcessor::getCabIRName(int slot) const
{
    const juce::ScopedLock lock(cabLock);
    return cabSources[(size_t)slot].name;
}

juce::File MageAudioProcessor::getCabIRFile(int slot) const
{
    const juce::ScopedLock lock(cabLock);
    const auto& path = cabSources[(size_t)slot].path;
    return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
}

void MageAudioProcessor::setCabSolo(int slot, bool solo)
{
    const int bit = 1 << slot;
    int mask = cabSolo.load();
    cabSolo.store(solo ? (mask | bit) : (mask & ~bit));
}

juce::ValueTree MageAudioProcessor::cabSourcesToTree() const
{
    const juce::ScopedLock lock(cabLock);
    juce::ValueTree tree("CabRoom");
    for (int c = 0; c < mage::cab::numSlots; ++c)
    {
        juce::ValueTree slot("Slot");
        slot.setProperty("index", c, nullptr);
        slot.setProperty("path", cabSources[(size_t)c].path, nullptr);
        tree.appendChild(slot, nullptr);
    }
    return tree;
}

void MageAudioProcessor::cabSourcesFromTree(const juce::ValueTree& tree)
{
    for (int c = 0; c < mage::cab::numSlots; ++c)
    {
        juce::String path;
        for (const auto& slot : tree)
            if ((int)slot.getProperty("index", -1) == c)
                path = slot.getProperty("path").toString();

        if (path.isEmpty() || !juce::File::isAbsolutePath(path))
        {
            useBuiltInCab(c);
            continue;
        }
        const juce::File file(path);
        if (file == getCabIRFile(c) && cabUsesIR(c))
            continue;   // already loaded
        if (!loadCabIR(c, file))
        {
            // Keep the path so the session still points at it (e.g. a drive that isn't
            // plugged in); the slot plays the built-in cab meanwhile.
            cabRoom.useBuiltIn(c);
            const juce::ScopedLock lock(cabLock);
            auto& src = cabSources[(size_t)c];
            src.path = path;
            src.name = file.getFileNameWithoutExtension();
            src.missing = true;
            src.ir.setSize(0, 0);
            src.analysis.clear();
            ++cabSourceVersion;
        }
    }
}

juce::String MageAudioProcessor::cabSourcesSnapshot() const
{
    const juce::ScopedLock lock(cabLock);
    juce::String s;
    for (const auto& src : cabSources)
        s << src.path << '|';
    return s;
}

bool MageAudioProcessor::autoAlignCab()
{
    constexpr double rate = 48000.0;
    constexpr int length = 4096;
    const int maxLag = juce::roundToInt(mage::cab::maxUserDelayMs * 0.001 * rate);
    const int solo = cabSolo.load();

    std::vector<int> slots;
    std::vector<std::vector<float>> responses;
    for (int c = 0; c < mage::cab::numSlots; ++c)
    {
        const auto& k = p->cab[c];
        const bool audible = solo != 0 ? ((solo >> c) & 1) != 0 : k.on->load() > 0.5f;
        if (!audible)
            continue;
        mage::cab::CabRoom::SlotParams sp;
        sp.micX = k.micX->load();
        sp.micDist = k.micDist->load();
        std::vector<float> ir;
        {
            const juce::ScopedLock lock(cabLock);
            ir = cabSources[(size_t)c].analysis;
        }
        slots.push_back(c);
        responses.push_back(mage::cab::CabRoom::responseOf(ir, sp, rate, length));
    }
    if (slots.size() < 2)
        return false;

    // Delay each slot so they all line up with the first, and flip any that come out
    // upside down. Delays can't be negative, so shift everything up to the latest one.
    std::vector<int> shift(slots.size(), 0);
    std::vector<bool> flip(slots.size(), false);
    for (size_t j = 1; j < slots.size(); ++j)
    {
        const auto [lag, inverted] = mage::cab::CabRoom::bestAlignment(responses[0], responses[j], rate, maxLag);
        shift[j] = -lag;
        flip[j] = inverted;
    }
    const int lowest = *std::min_element(shift.begin(), shift.end());

    const auto set = [this](const juce::String& id, float value)
    {
        if (auto* param = state.getParameter(id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1(value));
            param->endChangeGesture();
        }
    };
    undoManager.beginNewTransaction("Auto-align cab");
    for (size_t j = 0; j < slots.size(); ++j)
    {
        const float ms = (float)((shift[j] - lowest) / rate * 1000.0);
        set(mage::cab::paramID(slots[j], "Delay"), juce::jlimit(0.0f, mage::cab::maxUserDelayMs, ms));
        set(mage::cab::paramID(slots[j], "Invert"), flip[j] ? 1.0f : 0.0f);
    }
    undoManager.beginNewTransaction();
    return true;
}

juce::AudioProcessorEditor* MageAudioProcessor::createEditor()
{
    return new MageAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MageAudioProcessor();
}
