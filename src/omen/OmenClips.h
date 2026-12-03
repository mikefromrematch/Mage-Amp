#pragma once
#include <JuceHeader.h>
#include "omen/OmenDSP.h"

// The user's own audio, for swallowed sounds.
//
// A clip is kept as FLAC and known by a hash of those bytes. Sessions carry the FLAC
// itself, so they open anywhere. Saved sounds and kits hold only the hash, and the audio
// goes into ~/Documents/MAGE/Omen Samples.
namespace mage::omen
{
struct StoredClip
{
    juce::String id, name;
    Clip audio;
    juce::MemoryBlock flac;
    juce::String base64;         // the same bytes, ready for the session
};

class ClipLibrary
{
public:
    static constexpr double maxSeconds = 12.0;
    ClipLibrary() { formats.registerBasicFormats(); }

    // Reads the first 12 seconds of a file, trims the silence and evens the level.
    // Returns null, with the reason in `problem`, if that can't be done.
    const StoredClip* import(const juce::File& file, juce::String& problem)
    {
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0 || reader->sampleRate < 8000.0)
        {
            problem = "Omen can't read \"" + file.getFileName() + "\". Try a WAV, AIFF, FLAC or MP3.";
            return nullptr;
        }
        // Long silences at the start don't count towards the 12 seconds.
        const double rate = reader->sampleRate;
        const int most = (int)(maxSeconds * rate), look = (int)juce::jmin<juce::int64>(reader->lengthInSamples, (juce::int64)(120.0 * rate));
        juce::AudioBuffer<float> all(2, look);
        if (!reader->read(&all, 0, look, 0, true, true))
        {
            problem = "\"" + file.getFileName() + "\" couldn't be read to the end.";
            return nullptr;
        }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < look; ++i)
                if (!std::isfinite(all.getSample(c, i))) all.setSample(c, i, 0.0f);
        const float quiet = juce::jmax(1.0e-4f, all.getMagnitude(0, look) * 0.004f);      // -48 dB
        const auto heard = [&](int i) { return std::abs(all.getSample(0, i)) > quiet || std::abs(all.getSample(1, i)) > quiet; };
        int first = 0;
        while (first < look && !heard(first)) ++first;
        if (first >= look)
        {
            problem = "\"" + file.getFileName() + "\" is silent.";
            return nullptr;
        }
        first = juce::jmax(0, first - (int)(0.001 * rate));
        int last = juce::jmin(look, first + most);
        const bool cut = last < look;
        while (last > first + 1 && !heard(last - 1)) --last;
        last = juce::jmin(look, first + most, last + (int)(0.005 * rate));
        int n = last - first;
        juce::AudioBuffer<float> out(2, juce::jmax(n, (int)(0.02 * rate)));
        out.clear();
        for (int c = 0; c < 2; ++c) out.copyFrom(c, 0, all, c, first, n);
        const int fadeIn = juce::jmin(n, (int)(0.0005 * rate)), fadeOut = juce::jmin(n, (int)((cut ? 0.05 : 0.004) * rate));
        out.applyGainRamp(0, fadeIn, 0.0f, 1.0f);
        out.applyGainRamp(n - fadeOut, fadeOut, 1.0f, 0.0f);
        out.applyGain(0.9f / juce::jmax(1.0e-5f, out.getMagnitude(0, out.getNumSamples())));

        juce::MemoryBlock flac;
        if (!encode(out, rate, flac))
        {
            problem = "\"" + file.getFileName() + "\" has a sample rate Omen can't store.";
            return nullptr;
        }
        const auto* stored = add(std::move(flac), file.getFileNameWithoutExtension());
        if (stored == nullptr) problem = "\"" + file.getFileName() + "\" couldn't be stored.";
        return stored;
    }

    // From a session. Null if the data is damaged.
    const StoredClip* addFromBase64(const juce::String& name, const juce::String& data)
    {
        juce::MemoryBlock flac;
        return flac.fromBase64Encoding(data) ? add(std::move(flac), name) : nullptr;
    }

    // One that's already here, or from the samples folder.
    const StoredClip* find(const juce::String& id, const juce::String& name = {})
    {
        if (id.isEmpty() || !id.containsOnly("0123456789abcdef"))
            return nullptr;
        if (const auto* here = lookUp(id))
            return here;
        juce::MemoryBlock flac;
        const auto file = folder().getChildFile(id + ".flac");
        if (!file.existsAsFile() || file.getSize() > 64 * 1024 * 1024 || !file.loadFileAsData(flac))
            return nullptr;
        const auto* stored = add(std::move(flac), name);
        return stored != nullptr && stored->id == id ? stored : nullptr;
    }

    // So saved sounds and kits can find it again.
    static bool keepInFolder(const StoredClip& clip)
    {
        const auto file = folder().getChildFile(clip.id + ".flac");
        return (file.existsAsFile() && file.getSize() == (juce::int64)clip.flac.getSize())
            || (folder().createDirectory() && file.replaceWithData(clip.flac.getData(), clip.flac.getSize()));
    }

    static juce::File folder()
    {
        return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MAGE").getChildFile("Omen Samples");
    }

private:
    const StoredClip* lookUp(const juce::String& id) const
    {
        const juce::ScopedLock sl(lock);
        for (const auto& c : clips)
            if (c->id == id) return c.get();
        return nullptr;
    }

    static bool encode(const juce::AudioBuffer<float>& audio, double rate, juce::MemoryBlock& out)
    {
        auto stream = std::make_unique<juce::MemoryOutputStream>(out, false);
        juce::FlacAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(), rate, 2, 24, {}, 5));
        if (writer == nullptr)
            return false;
        stream.release();
        return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
    }

    const StoredClip* add(juce::MemoryBlock flac, const juce::String& name)
    {
        juce::uint64 hash = 1469598103934665603ull;
        for (const char byte : flac)
            hash = (hash ^ (juce::uint8)byte) * 1099511628211ull;
        const auto id = juce::String::toHexString((juce::int64)hash).paddedLeft('0', 16) + juce::String::toHexString((int)flac.getSize());
        if (const auto* here = lookUp(id))
            return here;

        juce::FlacAudioFormat format;
        std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(new juce::MemoryInputStream(flac, false), true));
        if (reader == nullptr || reader->numChannels != 2 || reader->sampleRate < 8000.0
            || reader->lengthInSamples < 64 || (double)reader->lengthInSamples > (maxSeconds + 1.0) * reader->sampleRate)
            return nullptr;
        const int n = (int)reader->lengthInSamples;
        juce::AudioBuffer<float> audio(2, n);
        if (!reader->read(&audio, 0, n, 0, true, true))
            return nullptr;
        auto clip = std::make_unique<StoredClip>();
        clip->id = id;
        clip->name = name;
        clip->audio.sampleRate = reader->sampleRate;
        clip->audio.L.assign(audio.getReadPointer(0), audio.getReadPointer(0) + n);
        clip->audio.R.assign(audio.getReadPointer(1), audio.getReadPointer(1) + n);
        const int window = juce::jmax(1, (int)(0.02 * reader->sampleRate));
        float best = -1.0f;
        for (int i = 0; i < n; i += window)
            if (const float level = audio.getRMSLevel(0, i, juce::jmin(window, n - i)) + audio.getRMSLevel(1, i, juce::jmin(window, n - i)); level > best)
            {
                best = level;
                clip->audio.loudest = i;
            }
        clip->base64 = flac.toBase64Encoding();
        clip->flac = std::move(flac);

        const juce::ScopedLock sl(lock);
        clips.push_back(std::move(clip));
        return clips.back().get();
    }

    juce::AudioFormatManager formats;
    juce::CriticalSection lock;
    // Never shortened: the audio thread, the waveform and the undo history may all still need a clip.
    std::vector<std::unique_ptr<StoredClip>> clips;
};
} // namespace mage::omen
