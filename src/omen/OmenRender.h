#pragma once
#include <JuceHeader.h>
#include "omen/OmenSounds.h"

// Renders a sound offline with the same engine the plugin plays, for the waveform
// view and for WAV export.
namespace mage::omen
{
struct Take
{
    juce::AudioBuffer<float> audio;
    double sampleRate = 48000.0;
    double peakSeconds = 0.0;    // where LENGTH is up: the top of a riser, the hit of a build
};

constexpr int buildTake = -1;    // "pad" number for a whole Build and hit

// `cancelled` is checked now and then so a stale preview can stop early.
inline Take renderTake(const Settings& settings, const Transport& transport, int pad, double sampleRate,
                       const std::function<bool()>& cancelled = {})
{
    Take take;
    take.sampleRate = sampleRate;
    const int source = pad == buildTake ? settings.buildPad : pad;
    const double seconds = lengthInBeats(settings.pads[(size_t)source].length, transport.beatsPerBar) * 60.0 / transport.bpm;
    take.peakSeconds = seconds;

    Engine engine;
    constexpr int block = 512;
    engine.prepare(sampleRate, block);
    if (pad == buildTake)
        engine.startBuild(1.0, settings, transport);
    else
        engine.trigger(pad, 1.0, settings, transport, true);   // an atmosphere plays for LENGTH

    // Long enough for the build, its longest hit and the reverb after that.
    double longest = seconds;
    if (pad == buildTake)
        for (int h : settings.hitPads)
            if (h >= 0)
                longest = juce::jmax(longest, seconds + lengthInBeats(settings.pads[(size_t)h].length, transport.beatsPerBar) * 60.0 / transport.bpm);
    const int limit = (int)((longest + 30.0) * sampleRate);
    auto& out = take.audio;
    out.setSize(2, limit);
    int at = 0;
    while (at < limit)
    {
        if (cancelled && cancelled())
            return {};
        const int n = juce::jmin(block, limit - at);
        engine.render(out.getWritePointer(0, at), out.getWritePointer(1, at), n, settings, transport);
        at += n;
        if (engine.isSilent())
            break;
    }

    // Trim the end once it's below -84 dB, with a short fade.
    int last = at;
    while (last > 1 && std::abs(out.getSample(0, last - 1)) < 6.0e-5f && std::abs(out.getSample(1, last - 1)) < 6.0e-5f)
        --last;
    last = juce::jmin(at, last + (int)(0.02 * sampleRate));
    out.setSize(2, juce::jmax(1, last), true);
    const int fade = juce::jmin(last, (int)(0.02 * sampleRate));
    out.applyGainRamp(last - fade, fade, 1.0f, 0.0f);
    return take;
}

inline bool writeWav(const Take& take, const juce::File& file)
{
    if (take.audio.getNumSamples() == 0 || !file.getParentDirectory().createDirectory())
        return false;
    juce::TemporaryFile temp(file);
    {
        auto stream = temp.getFile().createOutputStream();
        if (stream == nullptr)
            return false;
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(), take.sampleRate, 2, 24, {}, 0));
        if (writer == nullptr)
            return false;
        stream.release();
        if (!writer->writeFromAudioSampleBuffer(take.audio, 0, take.audio.getNumSamples()))
            return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}

inline juce::File renderFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MAGE").getChildFile("Omen Renders");
}
} // namespace mage::omen
