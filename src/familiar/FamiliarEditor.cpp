#include "familiar/FamiliarEditor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace mage::ui;
using namespace mage::ui::colours;

namespace familiarui
{
// The meters and the cat move all the time, and macOS then asks for the whole window again.
// So whatever stays the same is drawn once, at the screen's own resolution, and kept.
template <typename Paint>
static void drawCached(juce::Graphics& g, juce::Image& cache, juce::Rectangle<int> area, Paint&& paint)
{
    const float scale = juce::jlimit(0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = juce::jmax(1, juce::roundToInt((float)area.getWidth() * scale)), h = juce::jmax(1, juce::roundToInt((float)area.getHeight() * scale));
    if (cache.getWidth() != w || cache.getHeight() != h)
    {
        cache = juce::Image(juce::Image::ARGB, w, h, true);
        juce::Graphics c(cache);
        c.addTransform(juce::AffineTransform::scale((float)w / (float)area.getWidth(), (float)h / (float)area.getHeight()));
        paint(c);
    }
    g.drawImageTransformed(cache, juce::AffineTransform::scale((float)area.getWidth() / (float)w, (float)area.getHeight() / (float)h));
}

Panel::Panel(FamiliarAudioProcessor& p)
    : processor(p),
      follow(p.state, "follow", arcaneTheme().cyan),
      inMeter(true, arcaneTheme().cyan, arcaneTheme().pink),
      outMeter(true, arcaneTheme().cyan, arcaneTheme().pink)
{
    useTheme(getTheme());
    const auto& t = arcaneTheme();
    const juce::Colour amber { 0xffffb03a };
    const auto addLayer = [&](const char* id, const char* name, const char* toneName, juce::Colour c, const char* tip, const char* toneTip)
    {
        auto v = std::make_unique<LayerView>(p.state, id, name, toneName, c);
        v->on.setTooltip(tip);
        v->tone.getSlider().setTooltip(toneTip);
        v->interval.setTooltip("Where this layer plays, against your guitar");
        learnables.push_back({ &v->on, v->id + "On" });
        learnables.push_back({ &v->level, v->id + "Level" });
        learnables.push_back({ &v->tone, v->id + "Tone" });
        addAndMakeVisible(*v);
        layers.push_back(std::move(v));
    };
    addLayer("sub", "SUB", "WEIGHT", t.cyan, "A clean, steady low end in the middle. Very low notes move up an octave so speakers can play them.", "Adds harmonics, so small speakers hear it too");
    addLayer("growl", "GROWL", "BITE", t.pink, "A wide wall of saws that snarls when you dig in", "Darker or brighter, and how much it snarls");
    addLayer("strings", "STRINGS", "SWELL", t.violet, "A string section that fades in behind you", "How slowly it fades in");
    addLayer("haunt", "HAUNT", "METAL", amber, "Struck metal that rings out from every pick", "From a glassy bell to a bent, clanging one");

    const auto addKnob = [&](const char* id, const char* name, juce::Colour c, const char* tip)
    {
        auto k = std::make_unique<Knob>(p.state, id, name, c);
        k->getSlider().setTooltip(tip);
        learnables.push_back({ k.get(), id });
        addAndMakeVisible(*k);
        knobs.push_back(std::move(k));
    };
    addKnob("leash", "LEASH", t.cyan, "How closely it follows bends and vibrato. At 0 every note is exactly in tune.");
    addKnob("hunger", "HUNGER", t.cyan, "How much picking harder opens it up");
    addKnob("glide", "GLIDE", t.cyan, "How long it slides from one note to the next");
    addKnob("linger", "LINGER", t.cyan, "How long it hangs on after you stop");
    addKnob("drive", "DRIVE", t.pink, "Distorts everything but the sub");
    addKnob("wake", "WAKE", t.violet, "How loud the guitar has to be to wake it. Turn it up if noise sets it off.");
    addKnob("guitar", "GUITAR", t.violet, "Your guitar's level. Turn it all the way down to hear only the Familiar.");
    addKnob("familiar", "FAMILIAR", t.violet, "The synth's level");

    follow.setTooltip("LIVE: for playing. The note joins in a few hundredths of a second after the pick.\n"
                      "MIX: for a recorded part. It starts exactly with the pick, and your DAW makes up for the 64 ms delay.");
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p.state.getParameter("lowest")))
        lowest.addItemList(choice->choices, 1);
    lowestAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, "lowest", lowest);
    lowest.setTooltip("Your lowest string. It listens best when this is right, and a little too low is better than too high.");
    cat.setTooltip("It opens its eyes when it hears you");
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &cat, &trail, &follow, &lowest, &inMeter, &outMeter, &presetBox, &prevPreset, &nextPreset, &savePreset, &deletePreset })
        addAndMakeVisible(c);

    for (auto& [control, id] : learnables)
        control->addMouseListener(this, true);
    for (auto& l : layers) l->setBufferedToImage(true);
    for (auto& k : knobs) k->setBufferedToImage(true);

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
    prevPreset.setBounds(372, 36, 40, 40);
    presetBox.setBounds(418, 36, 208, 40);
    nextPreset.setBounds(632, 36, 40, 40);
    savePreset.setBounds(680, 36, 40, 40);
    deletePreset.setBounds(726, 36, 40, 40);
    follow.setBounds(790, 41, 168, 30);

    lowest.setBounds(48, 338, 232, 34);
    cat.setBounds(310, 116, 380, 272);
    trail.setBounds(716, 152, 236, 218);

    const int w = (designWidth - 48 - 36) / 4;
    for (size_t i = 0; i < layers.size(); ++i)
        layers[i]->setBounds(24 + (int)i * (w + 12), 414, w, 180);
    const int kw = 104;
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds(40 + (int)i * 109 + (i >= 6 ? 14 : 0), 616, kw - 6, 98);
    inMeter.setBounds(936, 628, 8, 74);
    outMeter.setBounds(950, 628, 8, 74);
}

void Panel::paintBackdrop(juce::Graphics& g)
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
    drawLogo(g, Logo::familiarSigil, { 136.0f, 28.0f, 60.0f, 56.0f });
    g.setColour(ivory);
    g.setFont(font(22.0f, true, 0.2f));
    g.drawText("FAMILIAR", juce::Rectangle<float>(202.0f, 30.0f, 164.0f, 30.0f), juce::Justification::centredLeft, false);
    g.setColour(muted);
    g.setFont(font(9.5f, true, 0.2f));
    g.drawText("GUITAR SYNTH", juce::Rectangle<float>(203.0f, 60.0f, 160.0f, 14.0f), juce::Justification::centredLeft, false);

    drawPanel(g, { 24.0f, 102.0f, (float)designWidth - 48.0f, 300.0f }, violet, 16.0f);
    drawPanel(g, { 24.0f, 606.0f, (float)designWidth - 48.0f, 116.0f }, blue, 16.0f);
    g.setColour(t.divider);
    g.fillRect(696.0f, 624.0f, 1.0f, 80.0f);

    g.setFont(font(10.5f, true, 0.18f));
    g.setColour(muted);
    g.drawText("IT HEARS", juce::Rectangle<float>(50.0f, 124.0f, 200.0f, 14.0f), juce::Justification::centredLeft, false);
    g.drawText("LOWEST STRING", juce::Rectangle<float>(50.0f, 318.0f, 200.0f, 14.0f), juce::Justification::centredLeft, false);
    g.drawText("LAST NOTES", juce::Rectangle<float>(752.0f, 124.0f, 200.0f, 14.0f), juce::Justification::centredRight, false);
}

void Panel::paint(juce::Graphics& g)
{
    useTheme(getTheme());
    drawCached(g, backdrop, getLocalBounds(), [this](juce::Graphics& c) { paintBackdrop(c); });

    const bool sounding = shownNote >= 0;
    g.setColour(sounding ? ivory : dim.brighter(0.3f));
    g.setFont(font(62.0f, true));
    g.drawText(lastNote < 0 ? juce::String("--") : juce::MidiMessage::getMidiNoteName(lastNote, true, true, 4),
               juce::Rectangle<float>(46.0f, 142.0f, 240.0f, 70.0f), juce::Justification::centredLeft, false);
    g.setFont(font(12.5f, true, 0.12f));
    g.setColour(sounding ? (shownChord ? pink : cyan) : muted.withAlpha(0.7f));
    g.drawText(sounding ? (shownChord ? "POWER CHORD" : "SINGLE NOTE") : lastNote < 0 ? "PLAY SOMETHING" : "ASLEEP",
               juce::Rectangle<float>(50.0f, 212.0f, 230.0f, 18.0f), juce::Justification::centredLeft, false);
    if (shownSide)
    {
        g.setColour(muted);
        g.setFont(font(10.5f, true, 0.1f));
        g.drawText("FOLLOWING THE SIDECHAIN", juce::Rectangle<float>(50.0f, 236.0f, 230.0f, 14.0f), juce::Justification::centredLeft, false);
    }
}

// ---------------------------------------------------------------------------
void CatView::update(int picks, float energy, bool awake)
{
    if (picks != seenPicks) { seenPicks = picks; wide = 1.0f; }
    wide += ((awake ? 0.15f + 0.45f * energy : 0.0f) - wide) * 0.14f;
    open += ((awake ? 1.0f : 0.0f) - open) * (awake ? 0.5f : 0.05f);
    glow += (energy - glow) * 0.3f;
    // Mostly only the pupils move. The whole face is redrawn when its brightness has visibly changed.
    if (std::abs(open - shownOpen) > 0.04f || std::abs(glow - shownGlow) > 0.08f)
    {
        shownOpen = open;
        shownGlow = glow;
        shownWide = wide;
        repaint();
    }
    else if (std::abs(wide - shownWide) > 0.015f)
    {
        shownWide = wide;
        const auto r = facePlace();
        for (const float ex : eyeX)
            repaint(juce::Rectangle<float>(r.getHeight() * 0.11f, r.getHeight() * 0.15f)
                        .withCentre({ r.getX() + r.getWidth() * ex, r.getY() + r.getHeight() * eyeY }).getSmallestIntegerContainer());
    }
}

juce::Rectangle<float> CatView::facePlace() const
{
    const auto area = getLocalBounds().toFloat();
    const float aspect = logoAspect(Logo::familiarFace);
    return area.withSizeKeepingCentre(juce::jmin(area.getWidth(), area.getHeight() * aspect), juce::jmin(area.getHeight(), area.getWidth() / aspect));
}

void CatView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto area = getLocalBounds().toFloat();
    {
        juce::Graphics::ScopedSaveState save(g);
        g.setOpacity(0.2f + 0.8f * shownGlow);
        drawCached(g, halo, getLocalBounds(), [&](juce::Graphics& c)
        {
            c.setGradientFill({ violet.withAlpha(0.27f), area.getCentreX(), area.getCentreY(), violet.withAlpha(0.0f), area.getCentreX(), area.getY(), true });
            c.fillEllipse(area.withSizeKeepingCentre(area.getHeight(), area.getHeight()));
        });
        g.setOpacity(0.55f + 0.45f * shownOpen);
        drawCached(g, face, getLocalBounds(), [&](juce::Graphics& c) { drawLogo(c, Logo::familiarFace, area); });
    }
    const auto painted = facePlace();
    for (const float ex : eyeX)
    {
        const juce::Point<float> c { painted.getX() + painted.getWidth() * ex, painted.getY() + painted.getHeight() * eyeY };
        const float h = painted.getHeight() * 0.0505f * (0.45f + 0.55f * shownOpen), w = h * (0.16f + 0.62f * shownWide);
        juce::Path pupil;
        pupil.startNewSubPath(c.x, c.y - h);
        pupil.quadraticTo(c.x + w * 1.15f, c.y, c.x, c.y + h);
        pupil.quadraticTo(c.x - w * 1.15f, c.y, c.x, c.y - h);
        const auto colour = cyan.interpolatedWith(pink, juce::jlimit(0.0f, 1.0f, shownGlow * 0.5f));
        for (int i = 4; i >= 1; --i)
        {
            g.setColour(colour.withAlpha((0.08f + 0.08f * shownGlow) * shownOpen));
            g.strokePath(pupil, juce::PathStrokeType((float)i * 4.0f));
        }
        g.setColour(colour.interpolatedWith(dim, 1.0f - shownOpen));
        g.fillPath(pupil);
        g.setColour(ivory.withAlpha((0.35f + 0.5f * shownGlow) * shownOpen));
        g.fillPath(pupil, juce::AffineTransform::scale(0.45f, 0.8f, c.x, c.y));
    }
}

void TrailView::push(int note, bool chord)
{
    std::rotate(moments.begin(), moments.begin() + 1, moments.end());
    moments.back() = { note, chord };
    int lo = 127, hi = 0;
    for (const auto& m : moments)
        if (m.note >= 0) { lo = juce::jmin(lo, m.note); hi = juce::jmax(hi, m.note); }
    const bool nothing = hi < lo;
    if (!nothing)
    {
        const float mid = 0.5f * (float)(lo + hi), half = juce::jmax(7.0f, 0.5f * (float)(hi - lo) + 1.0f);
        low += 0.2f * (mid - half - low);
        high += 0.2f * (mid + half - high);
    }
    if (!nothing || !empty) repaint();
    empty = nothing;
}

void TrailView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat();
    g.setColour(currentTheme().divider.withMultipliedAlpha(0.6f));
    for (int i = 0; i < 5; ++i) g.fillRect(r.getX(), r.getY() + r.getHeight() * (0.1f + 0.2f * (float)i), r.getWidth(), 1.0f);
    const float w = r.getWidth() / (float)length;
    for (int i = 0; i < length;)
    {
        const auto m = moments[(size_t)i];
        int j = i + 1;
        while (j < length && moments[(size_t)j].note == m.note && moments[(size_t)j].chord == m.chord) ++j;
        if (m.note >= 0)
        {
            const float y = r.getBottom() - r.getHeight() * ((float)m.note - low) / juce::jmax(1.0f, high - low);
            const auto colour = (m.chord ? pink : violet).withAlpha(0.35f + 0.65f * (float)j / (float)length);
            const juce::Rectangle<float> bar { r.getX() + (float)i * w, y - 3.5f, juce::jmax(3.0f, (float)(j - i) * w - 1.5f), 7.0f };
            if (bar.getY() > r.getY() && bar.getBottom() < r.getBottom())
            {
                g.setColour(colour);
                g.fillRoundedRectangle(bar, 3.0f);
            }
        }
        i = j;
    }
}

// ---------------------------------------------------------------------------
LayerView::LayerView(juce::AudioProcessorValueTreeState& state, const juce::String& layerID, const juce::String& name,
                     const juce::String& toneName, juce::Colour c)
    : on(state, layerID + "On", name, c), level(state, layerID + "Level", "LEVEL", c), tone(state, layerID + "Tone", toneName, c),
      id(layerID), colour(c)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(id + "Pitch")))
        interval.addItemList(choice->choices, 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, id + "Pitch", interval);
    for (juce::Component* k : std::initializer_list<juce::Component*> { &on, &interval, &level, &tone })
        addAndMakeVisible(k);
}

void LayerView::resized()
{
    on.setBounds(12, 13, 102, 28);
    interval.setBounds(getWidth() - 12 - 108, 14, 108, 27);
    level.setBounds(14, 52, (getWidth() - 34) / 2, 112);
    tone.setBounds(getWidth() - 14 - (getWidth() - 34) / 2, 52, (getWidth() - 34) / 2, 112);
}

void LayerView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    drawPanel(g, getLocalBounds().toFloat().withTrimmedBottom(6.0f), wasOn ? colour : colour.interpolatedWith(bg, 0.65f), 14.0f);
}

void LayerView::refresh()
{
    if (on.getToggleState() == wasOn) return;
    wasOn = on.getToggleState();
    for (juce::Component* k : std::initializer_list<juce::Component*> { &interval, &level, &tone })
        k->setAlpha(wasOn ? 1.0f : 0.45f);
    repaint();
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
    const int note = processor.heardNote.load();
    const bool chord = processor.heardChord.load(), side = processor.usingSidechain.load();
    if (note != shownNote || chord != shownChord || side != shownSide)
    {
        shownNote = note;
        shownChord = chord;
        shownSide = side;
        if (note >= 0) lastNote = note;
        repaint(40, 120, 250, 140);
    }
    cat.update(processor.picks.load(), juce::jlimit(0.0f, 1.0f, processor.energy.load()), note >= 0);
    if ((++frame & 1) == 0) trail.push(note, chord);
    for (auto& l : layers) l->refresh();
    inMeter.setLevel(processor.inputPeak.exchange(0.0f));
    outMeter.setLevel(processor.outputPeak.exchange(0.0f));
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
} // namespace familiarui

// ===========================================================================
FamiliarEditor::FamiliarEditor(FamiliarAudioProcessor& p)
    : AudioProcessorEditor(p), familiar(p), panel(p)
{
    lookAndFeel.applyTheme(arcaneTheme());
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(750, 558, 2000, 1488);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio((double)familiarui::Panel::designWidth / familiarui::Panel::designHeight);
    const int w = juce::jlimit(750, 2000, (int)p.state.state.getProperty("uiWidth", 1000));
    setSize(w, juce::roundToInt(w * (double)familiarui::Panel::designHeight / familiarui::Panel::designWidth));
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

FamiliarEditor::~FamiliarEditor()
{
    setLookAndFeel(nullptr);
}

void FamiliarEditor::paint(juce::Graphics& g)
{
    useTheme(arcaneTheme());
    g.fillAll(bg);
}

void FamiliarEditor::resized()
{
    using familiarui::Panel;
    const float scale = juce::jmin((float)getWidth() / Panel::designWidth, (float)getHeight() / Panel::designHeight);
    const float ox = ((float)getWidth() - Panel::designWidth * scale) * 0.5f;
    const float oy = ((float)getHeight() - Panel::designHeight * scale) * 0.5f;
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale).translated(ox, oy));
    familiar.state.state.setProperty("uiWidth", getWidth(), nullptr);
}

void FamiliarEditor::timerCallback()
{
    panel.refresh();
}
