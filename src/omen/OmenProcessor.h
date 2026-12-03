#pragma once
#include <JuceHeader.h>
#include "omen/OmenClips.h"
#include "omen/OmenProphecy.h"
#include "MidiLearn.h"
#include "PresetManager.h"

namespace mage::omen
{
// Parameter IDs. Each pad has its own set: "p1Type", "p1Macro3", ...
inline juce::String padID(int pad, const char* what) { return "p" + juce::String(pad + 1) + what; }
inline juce::String macroID(int pad, int m)          { return padID(pad, "Macro") + juce::String(m + 1); }
inline juce::String hitID(int h)                     { return "hit" + juce::String(h + 1); }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
std::vector<PresetManager::Factory> factoryKits();

// Pads play from C1 (MIDI note 36) up; the note after the last pad is Build and hit,
// and the one after that is Tape death.
constexpr int firstNote = 36, buildNote = firstNote + numPads, tapeNote = buildNote + 1;
inline juce::String noteName(int note) { return juce::MidiMessage::getMidiNoteName(note, true, true, 3); }
} // namespace mage::omen

// MAGE Omen: cinematic FX instrument (risers, drops, impacts, atmospheres, arps, braams,
// machines and the user's own audio).
class OmenAudioProcessor final : public juce::AudioProcessor, private juce::ValueTree::Listener
{
public:
    OmenAudioProcessor();
    ~OmenAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAGE Omen"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // From the window (message thread).
    void playPad(int pad)    { padOn[(size_t)pad].store(true); }
    void auditionPad(int pad) { padAudition[(size_t)pad].store(true); }   // an atmosphere lets go after its LENGTH
    void releasePad(int pad) { padOff[(size_t)pad].store(true); }
    void playBuild()         { buildOn.store(true); }
    void playTapeDeath()     { tapeOn.store(true); }
    void stopAll()           { stopRequested.store(true); }

    // Puts one of the built-in sounds on a pad (one undo step).
    void loadSound(int pad, int sound);
    // The user's own sounds: XML files in ~/Documents/MAGE/Omen Sounds, sorted by type and name.
    struct OwnSound
    {
        juce::String name;
        mage::omen::Type type;
        std::vector<std::pair<juce::String, float>> values;     // by parameter, without the "p1" part
        juce::String clip, clipName;                            // swallowed sounds: the audio that goes with it
    };
    const std::vector<OwnSound>& ownSounds() const { return own; }
    void rescanOwnSounds();
    const OwnSound* findOwnSound(const juce::String& name) const;       // ignores upper and lower case
    const OwnSound* ownSoundOn(int pad) const;                          // null if the pad has something else, or it was deleted
    void loadOwnSound(int pad, const juce::String& name);               // one undo step
    bool saveOwnSound(int pad, const juce::String& name);               // replaces one with the same name
    bool deleteOwnSound(const juce::String& name);                      // pads using it keep their sound
    static juce::String cleanSoundName(const juce::String&);            // as it will be saved; empty if it can't be used
    static juce::File ownSoundFolder();
    // CONJURE: a new version of the pad's sound (one undo step), then plays it.
    void conjurePad(int pad);
    mage::omen::Strength conjureStrength() const;
    // Which controls CONJURE leaves alone (see mage::omen::Lock). Kept with the session, not in kits.
    juce::uint32 locksFor(int pad) const;
    void setLocked(int pad, int which, bool);
    // PROPHECY: a new build, hit, drop and tail that belong together (one undo step), then plays them.
    void prophesy();
    juce::uint32 keptParts() const;                                     // a bit for each mage::omen::Role to leave alone
    void setPartKept(int role, bool);
    // SWALLOW: puts the user's own audio on a pad (one undo step). Returns what went wrong, or nothing.
    juce::String swallowFile(int pad, const juce::File&);
    juce::String clipName(int pad) const;                               // empty if there's no audio on it
    // The sound a pad was last loaded with, and whether it has been changed since.
    int soundOn(int pad) const;
    bool soundEdited(int pad) const;
    juce::String padName(int pad) const;

    // The knobs as the engine wants them. Safe on any thread.
    mage::omen::Settings readSettings() const;
    // The tempo in use: the host's, or the TEMPO control when there isn't one.
    mage::omen::Transport currentTransport() const;
    bool hasHostTempo() const { return hostTempo.load(); }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState state;
    mage::PresetManager presets;
    mage::MidiLearn midiLearn;

    std::atomic<float> outputPeak { 0.0f };
    struct PadView { std::atomic<float> progress { -1.0f }, level { 0.0f }; std::atomic<bool> held { false }, latched { false }; };
    std::array<PadView, mage::omen::numPads> padView;
    std::atomic<float> buildProgress { -1.0f };
    std::atomic<bool> tapeDying { false };

private:
    int soundNumber(int pad) const;
    juce::String ownNameFor(int number) const;
    // `clip`, if it's not null, goes on `clipPad` in the same undo step.
    void setPad(const juce::String& action, const std::vector<std::pair<juce::String, float>>& values,
                int clipPad = -1, const mage::omen::StoredClip* clip = nullptr);
    // Which clip a pad has is kept as a property of the state, so undo and sessions cover it.
    const mage::omen::StoredClip* storedClip(int pad) const;
    void syncClips();
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected(juce::ValueTree&) override { syncClips(); }

    struct PadParams
    {
        std::atomic<float> *type, *length, *tune, *variation, *drive, *filter, *space, *width, *level, *sound,
                           *sub, *subLength, *arpSynth, *arpPattern, *arpChord, *arpRate, *conjured, *shape,
                           *ring, *ringTone, *reson, *resonTune, *shift, *crush, *wobble, *wobbleRate, *wobbleTarget;
        std::array<std::atomic<float>*, mage::omen::numMacros> macro;
    };
    std::array<PadParams, mage::omen::numPads> padParams;
    std::atomic<float> *keyParam, *tempoParam, *sizeParam, *toneParam, *outputParam, *buildParam, *strengthParam, *silenceParam, *stutterParam, *tapeParam, *tapeBuildParam,
                       *chaosParam, *doomParam;
    std::array<std::atomic<float>*, mage::omen::numHits> hitParams;

    mage::omen::Engine engine;
    std::array<std::atomic<bool>, mage::omen::numPads> padOn {}, padOff {}, padAudition {};
    std::atomic<bool> buildOn { false }, tapeOn { false }, stopRequested { false }, hostTempo { false };
    std::atomic<double> bpm { 120.0 }, beatsPerBar { 4.0 };
    bool wasPlaying = false;
    mage::omen::Random conjureRandom;
    std::vector<OwnSound> own;
    mutable mage::omen::ClipLibrary library;
    std::array<std::atomic<const mage::omen::Clip*>, mage::omen::numPads> padClip {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OmenAudioProcessor)
};
