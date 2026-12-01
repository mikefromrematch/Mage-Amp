#include "AttunerEditor.h"
#include "DesktopStrip.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace mage::ui;
using namespace mage::ui::colours;

// ---------------------------------------------------------------------------
AttunerEditor::AttunerEditor(AttunerAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p),
      panel(p.state, p.engine, p.isStandalone() ? attunerui::Panel::Mode::standalone : attunerui::Panel::Mode::plugin,
            { "tuning", "a4", "mute" })
{
    lookAndFeel.applyTheme(arcaneTheme());
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(336, 592, 840, 1480);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio((double)attunerui::Panel::designWidth / attunerui::Panel::designHeight);
    const int w = juce::jlimit(336, 840, (int)p.state.state.getProperty("uiWidth", attunerui::Panel::designWidth));
    setSize(w, juce::roundToInt(w * (double)attunerui::Panel::designHeight / attunerui::Panel::designWidth));

    if (p.isStandalone())
    {
        desktop = std::make_unique<DesktopController>(p, *this);
        panel.desktopButton.onClick = [this] { desktop->setDesktop(true); };
       #if JucePlugin_Build_Standalone
        panel.audioButton.onClick = []
        {
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
        };
        // JUCE's standalone app mutes the input by default; unmute it once (see the amp).
        // Safe here: the Attuner app never plays anything back.
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            if (holder->settings != nullptr && !holder->settings->getBoolValue("mageInputUnmuted", false))
            {
                holder->getMuteInputValue().setValue(false);
                holder->settings->setValue("mageInputUnmuted", true);
            }
       #endif
    }
    startTimerHz(30);
}

AttunerEditor::~AttunerEditor()
{
    stopTimer();
    desktop.reset();
    setLookAndFeel(nullptr);
}

void AttunerEditor::paint(juce::Graphics& g)
{
    useTheme(arcaneTheme());
    g.fillAll(bg);
}

void AttunerEditor::resized()
{
    using attunerui::Panel;
    const float scale = juce::jmin((float)getWidth() / Panel::designWidth, (float)getHeight() / Panel::designHeight);
    const float ox = ((float)getWidth() - Panel::designWidth * scale) * 0.5f;
    const float oy = ((float)getHeight() - Panel::designHeight * scale) * 0.5f;
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale).translated(ox, oy));
    processor.state.state.setProperty("uiWidth", getWidth(), nullptr);
}

void AttunerEditor::timerCallback()
{
    auto& engine = processor.engine;
    engine.setTuning((int)processor.state.getRawParameterValue("tuning")->load());
    engine.setA4(processor.state.getRawParameterValue("a4")->load());
    engine.update(processor.tap);
    panel.refresh();
    if (desktop != nullptr)
        desktop->refresh();
}
