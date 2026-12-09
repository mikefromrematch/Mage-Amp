// Loads a finished VST3 the way a DAW does, plays it, saves and restores it and opens its window.
// usage: HostCheck <plugin.vst3> [note to play] [picture.png]
// Instruments get a MIDI note; effects get a guitar-like tone (110 Hz with harmonics) instead.
#include <JuceHeader.h>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const juce::String& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    std::fflush(stdout);
    if (!ok) ++failures;
}

class HostCheck final : public juce::JUCEApplicationBase, private juce::Timer
{
public:
    const juce::String getApplicationName() override { return "HostCheck"; }
    const juce::String getApplicationVersion() override { return "1"; }
    bool moreThanOneInstanceAllowed() override { return true; }
    void anotherInstanceStarted(const juce::String&) override {}
    void suspended() override {}
    void resumed() override {}
    void systemRequestedQuit() override { quit(); }
    void unhandledException(const std::exception*, const juce::String&, int) override { check(false, "exception"); quit(); }
    void shutdown() override { window.reset(); editor.reset(); plugin.reset(); }

    void initialise(const juce::String&) override
    {
        const auto args = getCommandLineParameterArray();
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(args[0].unquoted());
        const int note = args.size() > 1 ? args[1].getIntValue() : 36;
        if (args.size() > 2)
            pictureFile = juce::File::getCurrentWorkingDirectory().getChildFile(args[2].unquoted());
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> found;
        format.findAllTypesForFile(found, file.getFullPathName());
        check(found.size() == 1, "finds one plugin in " + file.getFileName());
        if (found.isEmpty()) return finish();
        std::printf("     %s by %s, version %s, %s\n", found[0]->name.toRawUTF8(), found[0]->manufacturerName.toRawUTF8(),
                    found[0]->version.toRawUTF8(), found[0]->isInstrument ? "instrument" : "effect");
        juce::String error;
        plugin = format.createInstanceFromDescription(*found[0], 48000.0, 480, error);
        check(plugin != nullptr, "loads " + error);
        if (plugin == nullptr) return finish();

        plugin->prepareToPlay(48000.0, 480);
        float peak = 0.0f;
        bool bad = false;
        juce::AudioBuffer<float> buffer(juce::jmax(2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 480);
        double slowest = 0.0;
        for (int i = 0; i < 400; ++i)
        {
            juce::MidiBuffer midi;
            if (i == 2) midi.addEvent(juce::MidiMessage::noteOn(1, note, 1.0f), 100);
            if (i == 300) midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            buffer.clear();
            if (!found[0]->isInstrument && i >= 2 && i < 300)
                for (int c = 0; c < plugin->getTotalNumInputChannels(); ++c)
                    for (int s = 0; s < 480; ++s)
                    {
                        const double t = (i * 480 + s) / 48000.0, w = 2.0 * juce::MathConstants<double>::pi * 110.0 * t;
                        buffer.setSample(c, s, (float)(0.3 * std::sin(w) + 0.1 * std::sin(2 * w) + 0.05 * std::sin(3 * w)));
                    }
            const double start = juce::Time::getMillisecondCounterHiRes();
            plugin->processBlock(buffer, midi);
            slowest = juce::jmax(slowest, juce::Time::getMillisecondCounterHiRes() - start);
            for (int c = 0; c < 2; ++c)
                for (int s = 0; s < 480; ++s)
                {
                    bad = bad || !std::isfinite(buffer.getSample(c, s));
                    peak = juce::jmax(peak, std::abs(buffer.getSample(c, s)));
                }
        }
        const auto timing = ", slowest 10 ms block took " + juce::String(slowest, 2) + " ms";
        if (found[0]->isInstrument)
            check(peak > 0.01f && peak < 4.0f && !bad, "plays a note: peak " + juce::String(peak, 2) + timing);
        else   // a tuner may mute, a gate may close: only ask that the sound stays sane
            check(peak < 4.0f && !bad, "plays a guitar tone through: peak " + juce::String(peak, 2) + timing);

        juce::MemoryBlock saved;
        plugin->getStateInformation(saved);
        juce::AudioProcessorParameter* changed = nullptr;
        for (auto* p : plugin->getParameters())
            if (changed == nullptr && p->isAutomatable() && !p->isDiscrete()) changed = p;
        check(saved.getSize() > 100, "saves a session of " + juce::String((int)saved.getSize()) + " bytes");
        if (changed == nullptr)
            std::printf("     no knobs, only choices: skipping the knob restore\n");
        if (changed != nullptr)
        {
            const float before = changed->getValue();
            changed->setValue(before > 0.5f ? 0.1f : 0.9f);
            juce::MidiBuffer none;
            plugin->processBlock(buffer, none);
            plugin->setStateInformation(saved.getData(), (int)saved.getSize());
            check(std::abs(changed->getValue() - before) < 1.0e-4f, "restoring the session brings a changed knob back");
        }

        editor.reset(plugin->createEditorIfNeeded());
        check(editor != nullptr && editor->getWidth() > 200, "has a window" + (editor != nullptr ? ", " + editor->getBounds().toString() : juce::String()));
        if (editor == nullptr) return finish();
        window = std::make_unique<juce::DocumentWindow>("HostCheck", juce::Colours::black, 0);
        window->setContentNonOwned(editor.get(), true);
        window->setVisible(true);
        if (pictureFile != juce::File())
        {
            const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
            pictureFile.deleteFile();
            juce::FileOutputStream out(pictureFile);
            check(juce::PNGImageFormat().writeImageToStream(image, out), "draws its window: " + pictureFile.getFileName());
        }
        startTimer(3000);
    }

private:
    void timerCallback() override
    {
        stopTimer();
        check(true, "its window stays open for 3 seconds");
        window.reset();
        editor.reset();
        plugin.reset();
        check(true, "closes cleanly");
        finish();
    }
    void finish()
    {
        std::printf("%d failed\n", failures);
        std::fflush(stdout);
        setApplicationReturnValue(failures);
        quit();
    }
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::File pictureFile;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::unique_ptr<juce::DocumentWindow> window;
};

static juce::JUCEApplicationBase* createHostCheck() { return new HostCheck(); }
int main(int argc, char* argv[])
{
    juce::JUCEApplicationBase::createInstance = &createHostCheck;
    return juce::JUCEApplicationBase::main(argc, (const char**)argv);
}
