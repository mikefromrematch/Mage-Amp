// Plays a guitar DI through the amp (the Arcane channel's lead amp) and writes a WAV,
// for listening side by side. Prints each one's loudness.
// usage: AmpRender <di.wav or "riff"> <out folder> [parameterID value]...
//   "riff" plays a built-in test riff (palm mutes and a held chord) instead of a file.
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <cstdio>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
// Palm-muted low E chugs, then an open power chord left to ring. Not a guitar, but
// enough to set levels and hear the amp's character with no recording to hand.
juce::AudioBuffer<float> riff(double rate)
{
    const int n = (int)(rate * 6.0);
    juce::AudioBuffer<float> b(1, n);
    auto* x = b.getWritePointer(0);
    juce::Random random(3);
    auto pluck = [&](double start, double hz, double length, double damp, double level)
    {
        // Karplus-Strong string: a burst of noise into a tuned, damped delay line.
        const int s0 = (int)(start * rate), len = (int)(length * rate);
        const int period = juce::jmax(2, (int)std::round(rate / hz));
        std::vector<float> line((size_t)period);
        for (auto& v : line) v = (float)(random.nextFloat() * 2.0f - 1.0f);
        float last = 0.0f;
        for (int i = 0; i < len && s0 + i < n; ++i)
        {
            const size_t k = (size_t)(i % period);
            const float y = 0.5f * (line[k] + last) * (float)damp;
            last = line[k];
            line[k] = y;
            x[s0 + i] += (float)level * y;
        }
    };
    for (int beat = 0; beat < 16; ++beat)
        pluck(beat * 0.18, 82.41, 0.16, 0.996, 0.35);          // chugs
    for (double hz : { 82.41, 123.47, 164.81 })
        pluck(3.0, hz, 3.0, 0.9995, 0.2);                     // E5, held
    return b;
}

// Share of the sound in each band (dB, relative to the whole): lows, low mids,
// mids, upper mids, fizz.
juce::String bands(const juce::AudioBuffer<float>& b, double rate)
{
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    struct Band { const char* name; float lo, hi; };
    const Band list[] = { { "<150", 0, 150 }, { "150-800", 150, 800 }, { "0.8-3k", 800, 3000 }, { "3-6k", 3000, 6000 }, { ">6k", 6000, 0 } };
    double total = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i) total += (double)b.getSample(0, i) * b.getSample(0, i);
    juce::String text;
    for (const auto& band : list)
    {
        std::vector<juce::dsp::IIR::Filter<float>> chain;
        for (int k = 0; k < 2; ++k)
        {
            if (band.lo > 0) chain.emplace_back(Coeffs::makeHighPass(rate, band.lo));
            if (band.hi > 0) chain.emplace_back(Coeffs::makeLowPass(rate, band.hi));
        }
        double sum = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float x = b.getSample(0, i);
            for (auto& f : chain) x = f.processSample(x);
            sum += (double)x * x;
        }
        text << band.name << " " << juce::String(10.0 * std::log10(sum / (total + 1e-20) + 1e-20), 1) << "  ";
    }
    return text;
}

float rmsDb(const juce::AudioBuffer<float>& b)
{
    double s = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i) s += (double)b.getSample(0, i) * b.getSample(0, i);
    return (float)(10.0 * std::log10(s / juce::jmax(1, b.getNumSamples()) + 1e-20));
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 3) { std::puts("usage: AmpRender <di.wav or riff> <out folder> [parameterID value]..."); return 2; }
    const juce::ScopedJuceInitialiser_GUI gui;
    double rate = 48000.0;
    juce::AudioBuffer<float> di;
    const juce::String source(argv[1]);
    if (source == "riff")
        di = riff(rate);
    else
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(juce::File::getCurrentWorkingDirectory().getChildFile(source)));
        if (reader == nullptr) { std::puts("can't read the DI"); return 1; }
        rate = reader->sampleRate;
        // Interfaces often record the guitar on one side of a stereo file: use the louder side.
        juce::AudioBuffer<float> all((int)reader->numChannels, (int)reader->lengthInSamples);
        reader->read(&all, 0, all.getNumSamples(), 0, true, true);
        int best = 0;
        for (int c = 1; c < all.getNumChannels(); ++c)
            if (all.getRMSLevel(c, 0, all.getNumSamples()) > all.getRMSLevel(best, 0, all.getNumSamples()))
                best = c;
        di.setSize(1, all.getNumSamples());
        di.copyFrom(0, 0, all, best, 0, all.getNumSamples());
        std::printf("using channel %d of %d, peak %.2f\n", best + 1, all.getNumChannels(), di.getMagnitude(0, 0, di.getNumSamples()));
    }
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
    folder.createDirectory();
    std::printf("DI: %.1f s at %.0f Hz, %.1f dB RMS\n", di.getNumSamples() / rate, rate, rmsDb(di));

    for (const char* name : { "amp" })
    {
        std::unique_ptr<juce::AudioProcessor> amp(createPluginFilter());
        auto& state = dynamic_cast<MageAudioProcessor&>(*amp).state;
        auto set = [&](const juce::String& id, float v)
        {
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id)))
                p->setValueNotifyingHost(p->convertTo0to1(v));
        };
        // A fresh instance opens on the first factory preset; start from plain defaults
        // instead, so a render is exactly the settings given here.
        for (auto* param : amp->getParameters())
            param->setValueNotifyingHost(param->getDefaultValue());
        for (int a = 3; a + 1 < argc; a += 2)
            set(argv[a], juce::String(argv[a + 1]).getFloatValue());
        const int block = 256;
        amp->setPlayConfigDetails(2, 2, rate, block);
        amp->prepareToPlay(rate, block);
        juce::AudioBuffer<float> out(2, di.getNumSamples()), io(2, block);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < di.getNumSamples(); pos += block)
        {
            const int n = juce::jmin(block, di.getNumSamples() - pos);
            io.setSize(2, n, false, false, true);
            for (int c = 0; c < 2; ++c) io.copyFrom(c, 0, di, 0, pos, n);
            amp->processBlock(io, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom(c, pos, io, c, 0, n);
        }
        const auto file = folder.getChildFile(juce::String(name) + ".wav");
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(new juce::FileOutputStream(file), rate, 2, 24, {}, 0));
        writer->writeFromAudioSampleBuffer(out, 0, out.getNumSamples());
        std::printf("%-8s %.1f dB RMS, peak %.2f -> %s\n         bands: %s\n", name, rmsDb(out), out.getMagnitude(0, out.getNumSamples()),
                    file.getFileName().toRawUTF8(), bands(out, rate).toRawUTF8());
    }
    return 0;
}
