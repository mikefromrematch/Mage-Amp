#pragma once
#include <JuceHeader.h>
#include "dsp/AmpDSP.h"
#include "dsp/SpellDSP.h"
#include "dsp/CabRoom.h"
#include "orb/OrbDSP.h"
#include "attuner/TunerEngine.h"
#include "PresetManager.h"
#include "MidiLearn.h"
#include "Pedals.h"

class MageAudioProcessor final : public juce::AudioProcessor
{
public:
    MageAudioProcessor();
    ~MageAudioProcessor() override = default;

    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MAGE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray& delayDivisionNames();
    static const juce::StringArray& channelNames();   // { "Arcane", "Fae" }

    // Declared before `state` so it exists when the tree is built.
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState state;
    mage::PresetManager presets;
    mage::MidiLearn midiLearn { *this };   // CC -> parameter map (right-click a control to learn)

    // Cab Room: three cabinet slots (A, B, C), each an IR file or the built-in cab.
    // Message thread only, except where noted.
    static constexpr int numCabSlots = mage::cab::numSlots;
    bool loadCabIR(int slot, const juce::File& file);
    void useBuiltInCab(int slot);
    bool stepCabIR(int slot, int delta);              // next / previous IR in the same folder
    bool cabUsesIR(int slot) const;
    bool isCabIRMissing(int slot) const;              // a saved IR file that can't be found
    juce::String getCabIRName(int slot) const;        // empty for the built-in cab
    juce::File getCabIRFile(int slot) const;
    bool autoAlignCab();                              // lines the audible slots up (delay + polarity)
    void setCabSolo(int slot, bool solo);             // listening aid, not saved
    bool isCabSoloed(int slot) const { return ((cabSolo.load() >> slot) & 1) != 0; }
    std::atomic<int> cabSourceVersion { 0 };          // bumps whenever a slot's file changes

    // The Orb (graphic EQ), before the amp or after the cab. The tap feeds its display.
    mage::orb::SpectrumTap orbTap;

    // The tuner overlay: it listens to the raw guitar (before transpose and everything
    // else). The engine runs on the message thread; tunerOpen is set by the editor.
    mage::attuner::InputTap tunerTap;
    mage::attuner::Engine tunerEngine;
    std::atomic<bool> tunerOpen { false };

    // Metering, read by the editor's timer.
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    std::atomic<bool> gateIsOpen { false };

private:
    struct Params; // cached raw parameter pointers
    std::unique_ptr<Params> p;

    void updateFilters(bool force);
    // Pedalboard: run one pedal in place (R == nullptr means mono), with a short
    // crossfade when it's switched on or off.
    void runPedal(int type, float* L, float* R, int n);
    void processPedal(mage::Pedal, float* L, float* R, int n);
    void processSpellPedal(float* L, float* R, int n);
    void resetPedalState(int type);

    using Biquad = mage::dsp::Biquad;
    static constexpr int oversamplingOrder = 2; // 2^2 = 4x

    double sampleRate = 44100.0;
    int maxBlock = 512;

    juce::dsp::Oversampling<float> oversampler { 1, oversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    juce::AudioBuffer<float> mono, gateGains;

    mage::dsp::Transposer transposer;               // input transpose (before the gate)
    juce::SmoothedValue<float> transposeWet;
    bool transposeActive = false;
    mage::dsp::NoiseGate gate;
    mage::dsp::OctavePedal octave;
    mage::dsp::DrivePedal drive;
    mage::dsp::Preamp preamp;
    Biquad bass, middle, treble, presence, depth;   // run at oversampled rate
    // Arcane's presence and depth work through the power stage (see updateFilters):
    // these halves go in before the power-stage saturation, presence/depth after it.
    Biquad presencePre, depthPre;
    Biquad powerHP, thump, voiceScoop, voiceAir, voiceSub;                          // keep lows out of the power stage, add them back after
    mage::dsp::DCBlocker powerDC;
    mage::dsp::CleanPreamp cleanPreamp;             // Fae channel (oversampled)
    Biquad cleanPresence, cleanDepth;
    mage::dsp::DCBlocker cleanPowerDC;
    mage::dsp::ShimmerReverb shimmer;
    mage::dsp::Phaser phaser;
    mage::dsp::ChorusVibrato chorus;
    mage::dsp::Compressor compressor;               // front of the chain
    mage::spell::Glitch spellGlitch;                // Spell pedal engines (base rate)
    mage::spell::Pitch spellPitch;
    mage::spell::Swell spellSwell;
    juce::AudioBuffer<float> spellDry;
    juce::SmoothedValue<float> spellCastS;
    int lastSpellType = -1;
    // The drive pedal can sit anywhere on the board, so it has its own 4x oversampling.
    juce::dsp::Oversampling<float> driveOversampler { 1, oversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    juce::AudioBuffer<float> scratch;               // dry L, dry R, mono mid
    std::array<juce::SmoothedValue<float>, mage::numPedals> pedalOn;
    std::array<int, mage::numPedals> placement {};  // 0 = off the board, 1 = before the amp, 2 = after
    std::array<bool, mage::numPedals> pedalWasOn {};
    juce::SmoothedValue<float> compOnS;
    mage::orb::Equaliser orbPre, orbPost;
    juce::SmoothedValue<float> tunerGain;            // mutes the amp while tuning (if TUNER MUTE)            // only one is heard at a time (orbPlace)
    mage::cab::CabRoom cabRoom;
    std::atomic<int> cabSolo { 0 };                  // bit per slot
    juce::AudioBuffer<float> cabOut;                 // the Cab Room's stereo output
    Biquad lowCut1, lowCut2, highCut1, highCut2;     // base rate, left (and mono)
    Biquad lowCutR1, lowCutR2, highCutR1, highCutR2; // right

    // What each cab slot holds. The IR is kept so it can be handed to the convolution
    // again when the sample rate changes; `analysis` is a 48 kHz copy for auto-align.
    struct CabSource
    {
        juce::String path, name;
        bool missing = false;
        juce::AudioBuffer<float> ir;
        double irRate = 0.0;
        std::vector<float> analysis;
    };
    std::array<CabSource, mage::cab::numSlots> cabSources;
    juce::CriticalSection cabLock;
    void clearCabSource(int slot);
    juce::ValueTree cabSourcesToTree() const;
    void cabSourcesFromTree(const juce::ValueTree&);
    juce::String cabSourcesSnapshot() const;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay { 96000 };
    mage::dsp::OnePole delayDamp[2];
    juce::dsp::Reverb reverb;

    juce::SmoothedValue<float> stage1Gain, stage2Gain, stage3Gain, powerDrive, arcaneMakeup;      // oversampled rate
    juce::SmoothedValue<float> channelMix, cleanGain, cleanPower, cleanMakeup;      // oversampled rate
    juce::SmoothedValue<float> shimmerMixS;                // base rate
    juce::SmoothedValue<float> outputGain, octaveMixS, delayMixS, delayFeedbackS, delaySamplesS; // base rate

    // Last values used to compute filter coefficients (avoid recomputing every block).
    float lastBass = -1, lastMid = -1, lastTreble = -1, lastPresence = -1, lastDepth = -1,
          lastLowCut = -1, lastHighCut = -1, lastDriveTone = -1, lastOctTone = -1,
          lastCleanBass = -1, lastCleanMid = -1, lastCleanTreble = -1, lastVoiceGain = -1.0f,
          lastPresenceMaster = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MageAudioProcessor)
};
