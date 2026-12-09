#include "OrbRoomView.h"

using namespace mage::ui;
using namespace mage::ui::colours;

OrbButton::OrbButton(juce::AudioProcessorValueTreeState& state)
{
    if (auto* p = state.getParameter(mage::orb::onID()))
    {
        onWatcher = std::make_unique<juce::ParameterAttachment>(*p, [this](float v) { on = v > 0.5f; repaint(); }, nullptr);
        onWatcher->sendInitialUpdate();
    }
    if (auto* p = state.getParameter(mage::orb::placeID()))
    {
        placeWatcher = std::make_unique<juce::ParameterAttachment>(*p, [this](float v) { post = v > 0.5f; repaint(); }, nullptr);
        placeWatcher->sendInitialUpdate();
    }
    setTooltip("Open the Orb: a 7-band graphic EQ before the amp or after the cab");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void OrbButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& T = currentTheme();
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const bool hover = isMouseOver();
    g.setColour(T.bg);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour((on ? cyan : muted).withAlpha(hover ? 0.95f : 0.6f));
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.3f);

    // The little orb.
    const float d = r.getHeight() - 10.0f;
    const auto orb = juce::Rectangle<float>(d, d).withCentre({ r.getX() + 5.0f + d * 0.5f, r.getCentreY() });
    if (on)
    {
        g.setColour(violet.withAlpha(0.35f));
        g.fillEllipse(orb.expanded(4.0f));
    }
    juce::ColourGradient body(cyan.withAlpha(on ? 0.95f : 0.35f), orb.getCentreX(), orb.getY(),
                              violet.withAlpha(on ? 0.95f : 0.35f), orb.getCentreX(), orb.getBottom(), false);
    body.addColour(0.55, pink.withAlpha(on ? 0.7f : 0.25f));
    g.setGradientFill(body);
    g.fillEllipse(orb);
    g.setColour(ivory.withAlpha(on ? 0.5f : 0.2f));
    g.fillEllipse(orb.getX() + d * 0.22f, orb.getY() + d * 0.18f, d * 0.28f, d * 0.2f);
    g.setColour(ivory.withAlpha(on ? 0.7f : 0.3f));
    g.drawEllipse(orb, 1.0f);

    g.setColour(on ? ivory : muted);
    g.setFont(font(13.0f, true, 0.25f));
    const auto text = r.withTrimmedLeft(d + 12.0f);
    g.drawText("ORB", text.withTrimmedRight(text.getWidth() * 0.45f), juce::Justification::centredLeft);
    g.setFont(font(9.5f, true, 0.2f));
    g.setColour(on ? cyan : muted.withAlpha(0.7f));
    g.drawText(on ? (post ? "POST" : "PRE") : "OFF", text.withTrimmedLeft(text.getWidth() * 0.5f).withTrimmedRight(10.0f),
               juce::Justification::centredRight);
}

// ===========================================================================
OrbRoomView::OrbRoomView(MageAudioProcessor& p)
    : processor(p),
      on(p.state, mage::orb::onID(), "ON", cyan),
      place(p.state, mage::orb::placeID(), cyan),
      view(p.state, &p.orbTap)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &back, &on, &place, &view, &presetBox, &prevCurve, &nextCurve, &saveCurve, &deleteCurve })
        addAndMakeVisible(c);

    // Orb presets: the same curves as MAGE Orb (factory ones and your own).
    presetBox.setJustificationType(juce::Justification::centred);
    presetBox.setTooltip("Orb presets: change the curve only (not ON or PRE / POST). Shared with MAGE Orb.");
    presetBox.onAboutToShow = [this] { reloadPresets(); };
    presetBox.onChange = [this]
    {
        if (const int id = presetBox.getSelectedId(); id > 0)
            load(id - 1);
    };
    prevCurve.onClick = [this] { step(-1); };
    nextCurve.onClick = [this] { step(1); };
    saveCurve.onClick = [this] { saveDialog(); };
    deleteCurve.onClick = [this]
    {
        const int index = library.indexOfCurrent(processor.state);
        if (index < library.numFactory())
            return;
        const auto name = library.all()[(size_t)index].name;
        auto options = juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,
            "Delete Orb preset", "Delete \"" + name + "\"? This cannot be undone.", "Delete", "Cancel", this);
        const juce::Component::SafePointer<OrbRoomView> safe(this);   // made out here: Microsoft's compiler gets `this` wrong in a nested capture
        juce::AlertWindow::showAsync(options, [safe, name](int result)
        {
            if (safe != nullptr && result == 1)
            {
                safe->library.remove(name);
                safe->lastLoaded.clear();
                safe->shownText.clear();
            }
        });
    };
    reloadPresets();
    back.setTooltip("Close the Orb");
    back.onClick = [this] { if (onClose) onClose(); };
    on.setTooltip("Switch the Orb on or off");
    place.setTooltip("PRE: in front of the amp, like an EQ pedal (shapes what gets distorted). "
                     "POST: after the cab, like a mixing EQ.");
}

OrbRoomView::~OrbRoomView()
{
    if (dialog != nullptr)
        dialog->setLookAndFeel(nullptr);
}

void OrbRoomView::reloadPresets()
{
    library.reload();
    rebuildMenu();
    shownText.clear();
}

void OrbRoomView::rebuildMenu()
{
    presetBox.clear(juce::dontSendNotification);
    presetBox.addSectionHeading("FACTORY");
    const auto& curves = library.all();
    for (size_t i = 0; i < curves.size(); ++i)
    {
        if ((int)i == library.numFactory())
        {
            presetBox.addSeparator();
            presetBox.addSectionHeading("YOURS (SHARED WITH MAGE ORB)");
        }
        presetBox.addItem(curves[i].name, (int)i + 1);
    }
    if ((int)curves.size() == library.numFactory())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading("YOURS  (none saved yet)");
    }
    presetBox.setSelectedId(library.indexOfCurrent(processor.state) + 1, juce::dontSendNotification);
}

void OrbRoomView::load(int index)
{
    const auto& curves = library.all();
    if (!juce::isPositiveAndBelow(index, (int)curves.size()))
        return;
    mage::orb::CurveLibrary::apply(processor.state, &processor.undoManager, curves[(size_t)index]);
    lastLoaded = curves[(size_t)index].name;
    shownText.clear();
}

void OrbRoomView::step(int delta)
{
    const int count = (int)library.all().size();
    int current = library.indexOfCurrent(processor.state);
    if (current < 0)
        for (int i = 0; i < count; ++i)
            if (library.all()[(size_t)i].name == lastLoaded)
                current = i;
    load(current < 0 ? (delta > 0 ? 0 : count - 1) : (current + delta + count) % count);
}

void OrbRoomView::saveDialog()
{
    const int index = library.indexOfCurrent(processor.state);
    const auto suggestion = index >= library.numFactory() ? library.all()[(size_t)index].name
                          : lastLoaded.isNotEmpty() ? lastLoaded + " (mine)" : juce::String("My Orb curve");
    dialog = std::make_unique<juce::AlertWindow>("Save Orb Preset", "Name this curve:", juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel(&getLookAndFeel());
    dialog->addTextEditor("name", suggestion);
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<OrbRoomView>(this)](int result)
        {
            if (safe == nullptr || safe->dialog == nullptr)
                return;
            const auto name = safe->dialog->getTextEditorContents("name");
            if (result == 1)
            {
                if (safe->library.save(safe->processor.state, name))
                {
                    safe->lastLoaded = juce::File::createLegalFileName(name.trim());
                    safe->rebuildMenu();
                    safe->shownText.clear();
                }
                else
                    juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
                        "Couldn't save the Orb preset", "Choose a name that isn't empty and isn't a factory preset name."), nullptr);
            }
            juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->dialog.reset(); });
        }), false);
}

void OrbRoomView::refresh()
{
    if (presetBox.isPopupActive())
        return;
    const int index = library.indexOfCurrent(processor.state);
    const auto text = index >= 0 ? library.all()[(size_t)index].name
                    : lastLoaded.isNotEmpty() ? lastLoaded + "  *" : juce::String("Custom curve");
    if (text != shownText)
    {
        shownText = text;
        presetBox.setText(text, juce::dontSendNotification);
        deleteCurve.setEnabled(index >= library.numFactory());
    }
}

std::vector<std::pair<juce::Component*, juce::String>> OrbRoomView::learnables()
{
    auto all = view.learnables();
    all.push_back({ &on, mage::orb::onID() });
    all.push_back({ &place, mage::orb::placeID() });
    return all;
}

void OrbRoomView::applyTheme()
{
    on.setAccent(cyan);
    place.setAccent(cyan);
    back.setColour(juce::TextButton::textColourOffId, ivory);
    view.applyTheme();
    presetBox.setColour(juce::ComboBox::backgroundColourId, currentTheme().control);
    presetBox.setColour(juce::ComboBox::outlineColourId, cyan.withAlpha(0.6f));
    presetBox.setColour(juce::ComboBox::textColourId, ivory);
    presetBox.setColour(juce::ComboBox::arrowColourId, muted);
    repaint();
}

void OrbRoomView::resized()
{
    back.setBounds(24, 18, 170, 36);
    place.setBounds(getWidth() - 24 - 170, 20, 170, 32);
    on.setBounds(getWidth() - 24 - 170 - 100, 20, 84, 32);
    const int cx = getWidth() / 2;
    prevCurve.setBounds(cx - 190, 66, 36, 36);
    presetBox.setBounds(cx - 148, 66, 260, 36);
    nextCurve.setBounds(cx + 118, 66, 36, 36);
    saveCurve.setBounds(cx + 162, 66, 36, 36);
    deleteCurve.setBounds(cx + 206, 66, 36, 36);
    view.setBounds(getLocalBounds().withTrimmedTop(114).withTrimmedBottom(46).reduced(40, 0));
}

void OrbRoomView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat();
    g.fillAll(bg);
    juce::ColourGradient aura(cyan.withAlpha(0.08f), 0.0f, 0.0f, violet.withAlpha(0.10f), r.getWidth(), r.getHeight(), false);
    g.setGradientFill(aura);
    g.fillRect(r);

    g.setColour(ivory);
    g.setFont(font(24.0f, true, 0.3f));
    g.drawText("THE ORB", juce::Rectangle<float>(0.0f, 16.0f, r.getWidth(), 40.0f), juce::Justification::centred);
    g.setColour(muted);
    g.setFont(font(11.0f, true, 0.12f));
    g.drawText("Seven bands voiced for guitar. Drag a fader, scroll on it, or double-click to reset.",
               juce::Rectangle<float>(40.0f, r.getBottom() - 34.0f, r.getWidth() - 80.0f, 20.0f), juce::Justification::centred);
}
