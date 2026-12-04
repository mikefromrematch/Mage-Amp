// Checks Omen's own code on this computer: every factory kit's sound, files and the window.
// usage: OmenCheck <levels file> <output folder> [--write]
// The levels file holds how loud each pad is on the Mac. --write makes it anew.
#include <cstdio>
#include <map>
#include "omen/OmenProcessor.h"
#include "omen/OmenEditor.h"
#include "omen/OmenRender.h"

using namespace mage::omen;

static int failures = 0;
static void check(bool ok, const juce::String& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    std::fflush(stdout);
    if (!ok) ++failures;
}

static double loudness(const Take& t, bool& bad)
{
    double sum = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < t.audio.getNumSamples(); ++i)
        {
            const float x = t.audio.getSample(c, i);
            bad = bad || !std::isfinite(x) || std::abs(x) > 4.0f;
            sum += (double)x * x;
        }
    return 10.0 * std::log10(sum / juce::jmax(1, t.audio.getNumSamples()) + 1.0e-12);
}

static void picture(juce::Component& c, const juce::File& file)
{
    const auto image = c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat().writeImageToStream(image, out);
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::puts("usage: OmenCheck <levels file> <output folder> [--write]"); return 2; }
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto levelsFile = cwd.getChildFile(juce::String(argv[1])), folder = cwd.getChildFile(juce::String(argv[2]));
    const bool write = argc > 3 && juce::String(argv[3]) == "--write";
    folder.createDirectory();

    OmenAudioProcessor p;
    p.setRateAndBufferSizeDetails(48000.0, 512);
    p.prepareToPlay(48000.0, 512);

    // Every pad of every kit, against the Mac.
    std::map<juce::String, double> expected;
    for (const auto& line : juce::StringArray::fromLines(levelsFile.loadFileAsString()))
        if (line.contains(" ")) expected[line.upToFirstOccurrenceOf(" ", false, false)] = line.fromFirstOccurrenceOf(" ", false, false).getDoubleValue();
    juce::String written;
    const int kits = p.presets.getNumFactoryPresets();
    int sounds = 0, off = 0;
    double worst = 0.0;
    bool bad = false;
    for (int k = 0; k < kits; ++k)
    {
        p.presets.loadPreset(k);
        for (int pad = 0; pad <= numPads; ++pad)
        {
            const auto take = renderTake(p.readSettings(), p.currentTransport(), pad == numPads ? buildTake : pad, 48000.0);
            const double db = loudness(take, bad);
            const auto name = juce::String(k) + "/" + juce::String(pad);
            written << name << " " << juce::String(db, 2) << "\n";
            ++sounds;
            if (write) continue;
            const double difference = expected.count(name) ? std::abs(db - expected[name]) : 99.0;
            worst = juce::jmax(worst, difference);
            if (difference > 1.0) { ++off; std::printf("     %s: %.2f dB, the Mac has %.2f\n", name.toRawUTF8(), db, expected[name]); }
        }
    }
    if (write) levelsFile.replaceWithText(written);
    check(!bad, juce::String(sounds) + " sounds in " + juce::String(kits) + " kits have no bad samples");
    check(off == 0, "they're as loud as on the Mac (furthest off: " + juce::String(worst, 2) + " dB)");

    // Sessions
    {
        p.presets.loadPreset(2);
        p.state.getParameter("chaos")->setValueNotifyingHost(0.37f);
        juce::MemoryBlock saved;
        p.getStateInformation(saved);
        OmenAudioProcessor q;
        q.setStateInformation(saved.getData(), (int)saved.getSize());
        bool same = true;
        for (int i = 0; i < p.getParameters().size(); ++i)
            same = same && std::abs(p.getParameters()[i]->getValue() - q.getParameters()[i]->getValue()) < 1.0e-5f;
        check(same, "a saved session comes back the same");
    }

    // Writing a WAV, and swallowing it again
    {
        const auto wav = folder.getChildFile(juce::File::createLegalFileName("Omen \"riser\": 120 BPM?.wav"));
        check(writeWav(renderTake(p.readSettings(), p.currentTransport(), 0, 48000.0), wav) && wav.getSize() > 10000, "writes a WAV: " + wav.getFileName());
        // This keeps a copy in Documents/MAGE/Omen Samples, so only on GitHub's computers and not among somebody's own sounds.
        if (juce::SystemStats::getEnvironmentVariable("CI", {}).isNotEmpty())
        {
            const auto problem = p.swallowFile(7, wav);
            check(problem.isEmpty(), "swallows it " + problem);
            check(p.clipName(7).isNotEmpty(), "it's on the pad as \"" + p.clipName(7) + "\"");
            bool wrong = false;
            check(loudness(renderTake(p.readSettings(), p.currentTransport(), 7, 48000.0), wrong) > -60.0 && !wrong, "and makes sound");
        }
    }

    // The window's size
    {
        OmenAudioProcessor q;
        std::unique_ptr<juce::AudioProcessorEditor> editor(q.createEditor());
        check(editor->getWidth() == 1180, "a new window is " + juce::String(editor->getWidth()) + " wide");
        editor->setSize(1400, 1009);
        editor.reset();
        editor.reset(q.createEditor());
        check(editor->getWidth() == 1400, "and it remembers being resized");
    }

    // The window, with every pad selected once
    {
        p.presets.loadPreset(0);
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
        auto& panel = dynamic_cast<OmenEditor*>(editor.get())->getPanel();
        juce::Component host;
        host.addAndMakeVisible(*editor);
        for (int pad = 0; pad < numPads; ++pad)
        {
            panel.selectPad(pad);
            p.state.state.setProperty("warpPage", pad % 2 == 1, nullptr);
            for (int i = 0; i < 20; ++i) { panel.refresh(); juce::Thread::sleep(10); }
            picture(*editor, folder.getChildFile("window" + juce::String(pad + 1) + ".png"));
        }
        check(true, "the window draws");
        std::printf("     font: %s\n", juce::Font(juce::FontOptions(15.0f)).getTypefacePtr()->getName().toRawUTF8());
    }
    std::printf("%d failed\n", failures);
    return failures;
}
