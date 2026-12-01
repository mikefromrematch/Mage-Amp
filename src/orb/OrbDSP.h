#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include "dsp/AmpDSP.h"

// The Orb: a 7-band graphic EQ voiced for guitar (the classic EQ-pedal bands) with a
// level control. Shared by the MAGE amp (pre or post the amp) and the MAGE Orb plugin.
namespace mage::orb
{
constexpr int numBands = 7;
constexpr float bandHz[numBands] = { 100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f };
constexpr float maxDb = 15.0f;
constexpr float bandQ = 1.1f;   // octave-spaced bands that overlap smoothly when neighbours move together

inline juce::String bandID(int band) { return "orbBand" + juce::String(band + 1); }
inline const juce::String& levelID() { static const juce::String s { "orbLevel" }; return s; }
inline const juce::String& onID()    { static const juce::String s { "orbOn" }; return s; }
inline const juce::String& placeID() { static const juce::String s { "orbPlace" }; return s; }   // amp only
inline juce::String bandName(int band)
{
    const float hz = bandHz[band];
    return hz >= 1000.0f ? juce::String(hz / 1000.0f, 1) + "K" : juce::String((int)hz);
}

// Adds the Orb's parameters. `placement` adds the amp's Pre / Post choice.
inline void addParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout, bool placement, bool onByDefault)
{
    using namespace juce;
    const auto dbText = [](float v, int) { return (v > 0.05f ? "+" : "") + String(v, 1) + " dB"; };
    layout.add(std::make_unique<AudioParameterBool>(ParameterID { onID(), 1 }, "Orb On", onByDefault));
    if (placement)
        layout.add(std::make_unique<AudioParameterChoice>(ParameterID { placeID(), 1 }, "Orb Placement",
                                                          StringArray { "Pre", "Post" }, 0));
    for (int b = 0; b < numBands; ++b)
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID { bandID(b), 1 }, "Orb " + bandName(b) + " Hz",
            NormalisableRange<float>(-maxDb, maxDb, 0.1f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(dbText)));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { levelID(), 1 }, "Orb Level",
        NormalisableRange<float>(-maxDb, maxDb, 0.1f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(dbText)));
}

struct Settings
{
    bool on = true;
    std::array<float, numBands> bandDb {};
    float levelDb = 0.0f;
};

inline Settings readSettings(juce::AudioProcessorValueTreeState& state)
{
    Settings s;
    s.on = state.getRawParameterValue(onID())->load() > 0.5f;
    for (int b = 0; b < numBands; ++b)
        s.bandDb[(size_t)b] = state.getRawParameterValue(bandID(b))->load();
    s.levelDb = state.getRawParameterValue(levelID())->load();
    return s;
}

// The EQ's response (dB) at `hz` for a set of band gains, for drawing.
inline float responseDb(const std::array<float, numBands>& bandDb, float hz, double sampleRate = 48000.0)
{
    const double w = juce::MathConstants<double>::twoPi * hz / sampleRate;
    const std::complex<double> z1 = std::polar(1.0, -w), z2 = z1 * z1;
    double mag = 1.0;
    for (int b = 0; b < numBands; ++b)
    {
        if (std::abs(bandDb[(size_t)b]) < 0.01f)
            continue;
        const auto c = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter(sampleRate, bandHz[b], bandQ,
                                                                                juce::Decibels::decibelsToGain(bandDb[(size_t)b]));
        const auto h = ((double)c[0] + (double)c[1] * z1 + (double)c[2] * z2) / ((double)c[3] + (double)c[4] * z1 + (double)c[5] * z2);
        mag *= std::abs(h);
    }
    return (float)juce::Decibels::gainToDecibels(mag, -100.0);
}

// The EQ itself, for one or two channels. Switching on and off crossfades.
class Equaliser
{
public:
    void prepare(double newSampleRate, int numChannels)
    {
        sampleRate = newSampleRate;
        channels = juce::jlimit(1, 2, numChannels);
        for (auto& ch : filters)
            for (auto& f : ch)
                f.prepare(sampleRate);
        current.fill(0.0f);
        for (auto& ch : filters)
            for (size_t b = 0; b < (size_t)numBands; ++b)
                ch[b].setPeak(bandHz[b], bandQ, 0.0f);
        mix.reset(sampleRate, 0.03);
        mix.setCurrentAndTargetValue(0.0f);
        level.reset(sampleRate, 0.03);
        level.setCurrentAndTargetValue(1.0f);
        running = false;
    }

    // Call once per block before process().
    void set(const Settings& s, bool active)
    {
        mix.setTargetValue(active && s.on ? 1.0f : 0.0f);
        target = s.bandDb;
        level.setTargetValue(juce::Decibels::decibelsToGain(s.levelDb));
    }

    bool isActive() const { return mix.getTargetValue() > 0.0f || mix.isSmoothing(); }

    void process(float* const* data, int numChannels, int n)
    {
        if (!isActive())
        {
            running = false;
            return;
        }
        if (!running)
        {
            for (auto& ch : filters)
                for (auto& f : ch)
                    f.reset();
            current = target;   // no sweep when it comes back on
            updateCoefficients(true);
            running = true;
        }
        updateCoefficients(false);

        const int chans = juce::jmin(numChannels, channels);
        for (int i = 0; i < n; ++i)
        {
            const float m = mix.getNextValue(), g = level.getNextValue();
            for (int c = 0; c < chans; ++c)
            {
                const float x = data[c][i];
                float y = x;
                for (size_t b = 0; b < (size_t)numBands; ++b)
                    if (live[b])
                        y = filters[(size_t)c][b].process(y);
                y *= g;
                data[c][i] = x + (y - x) * m;
            }
        }
    }

private:
    // Band gains glide toward the target block by block, so moving a fader doesn't zip.
    // A band sitting at 0 dB is left out altogether, so a flat Orb is exactly transparent.
    void updateCoefficients(bool force)
    {
        for (size_t b = 0; b < (size_t)numBands; ++b)
        {
            const float diff = target[b] - current[b];
            if (force || std::abs(diff) >= 1.0e-3f)
            {
                current[b] = force || std::abs(diff) < 0.05f ? target[b] : current[b] + 0.35f * diff;
                for (int c = 0; c < channels; ++c)
                    filters[(size_t)c][b].setPeak(bandHz[b], bandQ, current[b]);
            }
            const bool needed = std::abs(current[b]) > 1.0e-4f || std::abs(target[b]) > 1.0e-4f;
            if (needed && !live[b])
                for (int c = 0; c < channels; ++c)
                    filters[(size_t)c][b].reset();   // fresh start; it begins near 0 dB, so no jump
            live[b] = needed;
        }
    }

    double sampleRate = 48000.0;
    int channels = 2;
    std::array<std::array<mage::dsp::Biquad, numBands>, 2> filters;
    std::array<float, numBands> current {}, target {};
    std::array<bool, numBands> live {};
    juce::SmoothedValue<float> mix, level;
    bool running = false;
};

// A copy of the audio for the Orb's display (audio thread writes, UI reads).
class SpectrumTap
{
public:
    static constexpr int size = 8192;
    void setSampleRate(double sr) { rate.store(sr); }
    double getSampleRate() const { return rate.load(); }

    void push(const float* l, const float* r, int n)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite(n, s1, n1, s2, n2);
        const auto copy = [&](int start, int count, int offset)
        {
            for (int i = 0; i < count; ++i)
                buffer[(size_t)(start + i)] = r != nullptr ? 0.5f * (l[offset + i] + r[offset + i]) : l[offset + i];
        };
        copy(s1, n1, 0);
        copy(s2, n2, n1);
        fifo.finishedWrite(n1 + n2);
    }

    // Pulls up to `n` of the newest samples into `dest`; returns how many.
    int pull(float* dest, int n)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        const int total = n1 + n2, skip = juce::jmax(0, total - n);
        int written = 0;
        for (int k = 0; k < total; ++k)
        {
            const int idx = k < n1 ? s1 + k : s2 + (k - n1);
            if (k >= skip)
                dest[written++] = buffer[(size_t)idx];
        }
        fifo.finishedRead(total);
        return written;
    }

private:
    juce::AbstractFifo fifo { size };
    std::array<float, size> buffer {};
    std::atomic<double> rate { 48000.0 };
};
} // namespace mage::orb
