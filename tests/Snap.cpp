// Draws one plugin's window into a PNG, from inside the plugin's own code (a host can't
// photograph a plugin's window: it lives in the plugin's own native view).
// usage: <Plugin>Snap <picture.png> [parameterID value]...
#include <JuceHeader.h>
#include <cstdio>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main(int argc, char** argv)
{
    if (argc < 2) { std::puts("usage: Snap <picture.png> [parameterID value]..."); return 2; }
    const juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    for (int a = 2; a + 1 < argc; a += 2)
        for (auto* p : plugin->getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p); r != nullptr && r->getParameterID() == juce::String(argv[a]))
                r->setValueNotifyingHost(r->convertTo0to1(juce::String(argv[a + 1]).getFloatValue()));
    std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditor());
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(argv[1]));
    file.deleteFile();
    juce::FileOutputStream out(file);
    const bool ok = juce::PNGImageFormat().writeImageToStream(image, out);
    std::printf("%s %s, %d x %d\n", ok ? "ok  " : "FAIL", file.getFileName().toRawUTF8(), editor->getWidth(), editor->getHeight());
    editor.reset();
    return ok ? 0 : 1;
}
