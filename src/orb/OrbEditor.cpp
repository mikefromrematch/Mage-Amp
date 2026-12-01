#include "orb/OrbEditor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace mage::ui;
using namespace mage::ui::colours;

namespace orbui
{
Panel::Panel(OrbAudioProcessor& p)
    : processor(p),
      on(p.state, mage::orb::onID(), "ON", arcaneTheme().cyan),
      view(p.state, &p.tap)
{
    useTheme(getTheme());
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &on, &view, &presetBox, &prevPreset, &nextPreset, &savePreset, &deletePreset })
        addAndMakeVisible(c);
    on.setTooltip("Switch the Orb on or off");
    view.applyTheme();

    learnables = view.learnables();
    learnables.push_back({ &on, mage::orb::onID() });
    for (auto& [control, id] : learnables)
        control->addMouseListener(this, true);

    presetBox.setJustificationType(juce::Justification::centred);
    presetBox.setTooltip("Presets");
    presetBox.onAboutToShow = [this] { rebuildPresetList(); };
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            processor.presets.loadPreset(id - 1);
        shownPreset.clear();
    };
    prevPreset.onClick = [this] { processor.presets.loadPrevious(); };
    nextPreset.onClick = [this] { processor.presets.loadNext(); };
    savePreset.onClick = [this] { savePresetDialog(); };
    deletePreset.onClick = [this]
    {
        const auto name = processor.presets.getCurrentName();
        if (processor.presets.isFactory(name))
            return;
        auto options = juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,
            "Delete preset", "Delete \"" + name + "\"? This cannot be undone.", "Delete", "Cancel", this);
        juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<Panel>(this), name](int result)
        {
            if (safe != nullptr && result == 1)
                safe->processor.presets.deleteUserPreset(name);
        });
    };
    rebuildPresetList();
}

void Panel::resized()
{
    prevPreset.setBounds(388, 36, 40, 40);
    presetBox.setBounds(434, 36, 256, 40);
    nextPreset.setBounds(696, 36, 40, 40);
    savePreset.setBounds(748, 36, 40, 40);
    deletePreset.setBounds(794, 36, 40, 40);
    on.setBounds(870, 38, 84, 36);
    view.setBounds(40, 112, designWidth - 80, designHeight - 112 - 40);
}

void Panel::paint(juce::Graphics& g)
{
    useTheme(getTheme());
    const auto& t = getTheme();
    g.fillAll(bg);
    juce::ColourGradient aura(cyan.withAlpha(0.07f), 0.0f, 0.0f, violet.withAlpha(0.09f), (float)designWidth, (float)designHeight, false);
    g.setGradientFill(aura);
    g.fillRect(getLocalBounds());

    const juce::Rectangle<float> header { 24.0f, 24.0f, (float)designWidth - 48.0f, 64.0f };
    g.setColour(t.header);
    g.fillRoundedRectangle(header, 12.0f);
    g.setColour(t.headerLine);
    g.drawRoundedRectangle(header.reduced(0.5f), 12.0f, 1.0f);
    drawLogo(g, Logo::wordmark, { 44.0f, 28.0f, 70.0f, 56.0f });
    g.setColour(t.divider);
    g.fillRect(128.0f, 38.0f, 1.0f, 36.0f);

    // A small orb, then the name.
    const auto orb = juce::Rectangle<float>(36.0f, 36.0f).withCentre({ 162.0f, 56.0f });
    g.setColour(violet.withAlpha(0.3f));
    g.fillEllipse(orb.expanded(5.0f));
    juce::ColourGradient body(cyan, orb.getCentreX(), orb.getY(), violet, orb.getCentreX(), orb.getBottom(), false);
    body.addColour(0.55, pink.withAlpha(0.8f));
    g.setGradientFill(body);
    g.fillEllipse(orb);
    g.setColour(ivory.withAlpha(0.45f));
    g.fillEllipse(orb.getX() + 8.0f, orb.getY() + 6.0f, 10.0f, 7.0f);
    g.setColour(ivory.withAlpha(0.6f));
    g.drawEllipse(orb, 1.0f);
    g.setColour(ivory);
    g.setFont(font(22.0f, true, 0.3f));
    g.drawText("ORB", juce::Rectangle<float>(192.0f, 30.0f, 120.0f, 30.0f), juce::Justification::centredLeft, false);
    g.setColour(muted);
    g.setFont(font(9.5f, true, 0.2f));
    g.drawText("7-BAND GRAPHIC EQ", juce::Rectangle<float>(193.0f, 60.0f, 180.0f, 14.0f), juce::Justification::centredLeft, false);
}

void Panel::refresh()
{
    const auto name = processor.presets.getCurrentName();
    const bool modified = processor.presets.isModified();
    if (name != shownPreset || modified != shownModified)
    {
        shownPreset = name;
        shownModified = modified;
        presetBox.setText(modified ? name + " *" : name, juce::dontSendNotification);
        deletePreset.setEnabled(!processor.presets.isFactory(name));
    }
    updateMidiHighlight();
}

void Panel::rebuildPresetList()
{
    auto& pm = processor.presets;
    presetBox.clear(juce::dontSendNotification);
    const auto names = pm.getPresetNames();
    for (int n = 0; n < names.size(); ++n)
    {
        if (n == pm.getNumFactoryPresets())
        {
            presetBox.addSeparator();
            presetBox.addSectionHeading("USER");
        }
        presetBox.addItem(names[n], n + 1);
    }
    presetBox.setSelectedId(pm.getCurrentIndex() + 1, juce::dontSendNotification);
}

void Panel::savePresetDialog()
{
    const auto current = processor.presets.getCurrentName();
    saveDialog = std::make_unique<juce::AlertWindow>("Save Preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    saveDialog->setLookAndFeel(&getLookAndFeel());
    saveDialog->addTextEditor("name", processor.presets.isFactory(current) ? current + " (edit)" : current);
    saveDialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    saveDialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    saveDialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<Panel>(this)](int result)
        {
            if (safe == nullptr || safe->saveDialog == nullptr)
                return;
            const auto name = safe->saveDialog->getTextEditorContents("name");
            if (result == 1 && !safe->processor.presets.saveUserPreset(name))
                juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
                    "Couldn't save preset", "Choose a name that isn't empty and isn't a factory preset name."), nullptr);
            juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->saveDialog.reset(); });
        }), false);
}

// ---------------------------------------------------------------------------
// MIDI Learn (same as the amp and Spell: right-click a control).
void Panel::mouseDown(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu())
        return;
    for (auto* c = e.originalComponent; c != nullptr && c != this; c = c->getParentComponent())
        for (auto& [control, id] : learnables)
            if (control == c)
            {
                showMidiMenu(*control, id);
                return;
            }
}

juce::Component* Panel::findLearnable(const juce::String& id) const
{
    if (id.isEmpty())
        return nullptr;
    for (auto& [control, pid] : learnables)
        if (pid == id)
            return control;
    return nullptr;
}

void Panel::showMidiMenu(juce::Component& control, const juce::String& paramID)
{
    auto& learn = processor.midiLearn;
    const int cc = learn.getCCFor(paramID);
    const bool learningThis = learn.getLearningParam() == paramID;
    juce::PopupMenu menu;
    if (auto* p = processor.state.getParameter(paramID))
        menu.addSectionHeader(p->getName(40) + (cc >= 0 ? "  -  MIDI CC " + juce::String(cc) : juce::String()));
    if (learningThis)
        menu.addItem(1, "Cancel MIDI Learn");
    else
        menu.addItem(2, cc >= 0 ? "Re-learn MIDI" : "MIDI Learn");
    menu.addItem(3, "Clear MIDI", cc >= 0);
    if (learn.hasAnyMapping())
    {
        menu.addSeparator();
        menu.addItem(4, "Clear all MIDI mappings");
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&control),
        [safe = juce::Component::SafePointer<Panel>(this), paramID](int result)
        {
            if (safe == nullptr || result == 0)
                return;
            auto& ml = safe->processor.midiLearn;
            switch (result)
            {
                case 1: ml.cancelLearning(); break;
                case 2: ml.startLearning(paramID); break;
                case 3: ml.clear(paramID); ml.saveAsDefault(); break;
                case 4: ml.clearAll(); ml.saveAsDefault(); break;
                default: break;
            }
            safe->updateMidiHighlight();
        });
}

juce::Rectangle<int> Panel::boundsInPanel(const juce::Component& c) const
{
    return getLocalArea(&c, c.getLocalBounds());
}

juce::Rectangle<int> Panel::midiBadgeArea(const juce::Component& c) const
{
    const auto b = boundsInPanel(c);
    return { b.getCentreX() - 92, b.getY() - 26, 184, 22 };
}

void Panel::updateMidiHighlight()
{
    auto& learn = processor.midiLearn;
    if (const int learned = learn.lastLearnedParam.exchange(-1); learned >= 0)
    {
        flashParam = learn.getParamID(learned);
        flashFrames = 50;
        learn.saveAsDefault();
    }
    else if (flashFrames > 0)
    {
        --flashFrames;
    }
    const auto learning = learn.getLearningParam();
    const auto shown = learning.isNotEmpty() ? learning : (flashFrames > 0 ? flashParam : juce::String());
    juce::Rectangle<int> area;
    if (auto* c = findLearnable(shown); c != nullptr && c->isShowing())
        area = boundsInPanel(*c).expanded(8).getUnion(midiBadgeArea(*c)).expanded(4);
    if (!highlightArea.isEmpty())
        repaint(highlightArea);
    highlightParam = shown;
    highlightArea = area;
    if (!area.isEmpty())
        repaint(area);
}

void Panel::paintOverChildren(juce::Graphics& g)
{
    auto* c = findLearnable(highlightParam);
    if (c == nullptr || !c->isShowing())
        return;
    useTheme(getTheme());
    const bool learning = processor.midiLearn.getLearningParam() == highlightParam;
    const float t = (float)(juce::Time::getMillisecondCounter() % 1200) / 1200.0f;
    const float pulse = learning ? 0.55f + 0.45f * std::sin(t * juce::MathConstants<float>::twoPi) : (float)flashFrames / 50.0f;
    const auto colour = learning ? pink : cyan;
    g.setColour(colour.withAlpha(0.9f * pulse));
    g.drawRoundedRectangle(boundsInPanel(*c).toFloat().expanded(6.0f), 10.0f, 2.0f);
    const auto badge = midiBadgeArea(*c).toFloat();
    g.setColour(bg.withAlpha(0.92f));
    g.fillRoundedRectangle(badge, 11.0f);
    g.setColour(colour.withAlpha(0.6f + 0.4f * pulse));
    g.drawRoundedRectangle(badge.reduced(0.5f), 11.0f, 1.2f);
    g.setFont(font(12.0f, true, 0.12f));
    const int cc = processor.midiLearn.getCCFor(highlightParam);
    g.drawText(learning ? juce::String("MOVE A MIDI CONTROL") : "MIDI CC " + juce::String(cc), badge, juce::Justification::centred, false);
}
} // namespace orbui

// ===========================================================================
OrbEditor::OrbEditor(OrbAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p), panel(p)
{
    lookAndFeel.applyTheme(arcaneTheme());
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(750, 540, 2000, 1440);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio((double)orbui::Panel::designWidth / orbui::Panel::designHeight);
    const int w = juce::jlimit(750, 2000, (int)p.state.state.getProperty("uiWidth", 1000));
    setSize(w, juce::roundToInt(w * (double)orbui::Panel::designHeight / orbui::Panel::designWidth));
    startTimerHz(30);

   #if JucePlugin_Build_Standalone
    // JUCE's standalone app mutes the input by default; unmute it once (see the amp).
    if (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            if (holder->settings != nullptr && !holder->settings->getBoolValue("mageInputUnmuted", false))
            {
                holder->getMuteInputValue().setValue(false);
                holder->settings->setValue("mageInputUnmuted", true);
            }
   #endif
}

OrbEditor::~OrbEditor()
{
    setLookAndFeel(nullptr);
}

void OrbEditor::paint(juce::Graphics& g)
{
    useTheme(arcaneTheme());
    g.fillAll(bg);
}

void OrbEditor::resized()
{
    using orbui::Panel;
    const float scale = juce::jmin((float)getWidth() / Panel::designWidth, (float)getHeight() / Panel::designHeight);
    const float ox = ((float)getWidth() - Panel::designWidth * scale) * 0.5f;
    const float oy = ((float)getHeight() - Panel::designHeight * scale) * 0.5f;
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale).translated(ox, oy));
    processor.state.state.setProperty("uiWidth", getWidth(), nullptr);
}

void OrbEditor::timerCallback()
{
    panel.refresh();
}
