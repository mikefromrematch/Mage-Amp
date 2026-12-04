#include "DesktopStrip.h"
#include "AttunerEditor.h"

using namespace mage::ui;
using namespace mage::ui::colours;
using mage::attuner::Reading;
namespace native = mage::attuner::native;

namespace
{
    const juce::Colour enclosure { 0xff151d2b }, edge { 0xff40536a };
    constexpr int toolsHeight = 28;

    void shadowedText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r,
                      juce::Justification j, juce::Colour c)
    {
        // A soft dark shadow keeps the text readable over any desktop when the strip is see-through.
        g.setColour(juce::Colours::black.withAlpha(0.7f * c.getFloatAlpha()));
        g.drawText(text, r.translated(0.0f, 1.0f), j, false);
        g.drawText(text, r.translated(0.6f, 1.6f), j, false);
        g.setColour(c);
        g.drawText(text, r, j, false);
    }
}

DesktopStrip::DesktopStrip(AttunerAudioProcessor& p, DesktopController& c) : processor(p), controller(c)
{
    lookAndFeel.applyTheme(arcaneTheme());
    setLookAndFeel(&lookAndFeel);
    setOpaque(false);
    setName("MAGE Attuner");

    glass.setRange(0.0, 1.0, 0.05);
    glass.setValue((double)processor.state.state.getProperty("glass", 0.55), juce::dontSendNotification);
    glass.setTooltip("Background opacity");
    glass.setColour(juce::Slider::trackColourId, pink);
    glass.setColour(juce::Slider::thumbColourId, pink);
    glass.setColour(juce::Slider::backgroundColourId, dim);
    glass.onValueChange = [this]
    {
        processor.state.state.setProperty("glass", glass.getValue(), nullptr);
        repaint();
    };
    throughButton.setTooltip("Clicks pass through to the apps underneath\n(Option+Shift+Cmd+C)");
    throughButton.onClick = [this] { controller.setClickThrough(!controller.isClickThrough()); };
    backButton.setTooltip("Back to the full tuner window\n(Option+Shift+Cmd+T)");
    backButton.onClick = [this] { controller.setDesktop(false); };
    for (auto* b : { &throughButton, &backButton })
        b->setColour(juce::TextButton::textColourOffId, ivory);
    addAndMakeVisible(glass);
    addAndMakeVisible(throughButton);
    addAndMakeVisible(backButton);

    constrainer.setMinimumSize(330, 110);
    constrainer.setMaximumSize(900, 320);
    constrainer.setMinimumOnscreenAmounts(40, 80, 40, 80);
    resizer.setBorderThickness(juce::BorderSize<int>(5));
    addAndMakeVisible(resizer);

    restoreBounds();
    addToDesktop(juce::ComponentPeer::windowAppearsOnTaskbar);
    setAlwaysOnTop(true);
    native::makeFloatingOnAllSpaces(*this);
    layoutTools();
}

DesktopStrip::~DesktopStrip()
{
    setLookAndFeel(nullptr);
}

void DesktopStrip::restoreBounds()
{
    auto r = juce::Rectangle<int>::fromString(processor.state.state.getProperty("stripBounds", "").toString());
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const bool visible = !r.isEmpty() && [&]
    {
        for (const auto& d : displays.displays)
            if (d.userArea.intersects(r))
                return true;
        return false;
    }();
    if (!visible)
    {
        const auto area = displays.getPrimaryDisplay() != nullptr ? displays.getPrimaryDisplay()->userArea
                                                                   : juce::Rectangle<int>(0, 0, 1280, 800);
        r = juce::Rectangle<int>(390, 124).withCentre({ area.getCentreX(), area.getY() + 100 });
    }
    setBounds(r);
}

void DesktopStrip::saveBounds()
{
    processor.state.state.setProperty("stripBounds", getBounds().toString(), nullptr);
}

void DesktopStrip::resized()
{
    resizer.setBounds(getLocalBounds());
    layoutTools();
}

void DesktopStrip::layoutTools()
{
    auto r = getLocalBounds().reduced(10, 8).removeFromBottom(toolsHeight);
    if (through)
    {
        throughButton.setBounds(r.removeFromRight(170));
        return;
    }
    backButton.setBounds(r.removeFromRight(104));
    r.removeFromRight(4);
    throughButton.setBounds(r.removeFromRight(104));
    r.removeFromRight(6);
    glass.setBounds(r.removeFromRight(70));
}

void DesktopStrip::showThrough(bool on)
{
    through = on;
    hot = false;
    glass.setVisible(!on);
    backButton.setVisible(!on);
    resizer.setVisible(!on);
    throughButton.setButtonText(on ? "Turn off click-through" : "Click-through");
    throughButton.setColour(juce::TextButton::textColourOffId, on ? pink : ivory);
    native::setIgnoresMouse(*this, on);
    layoutTools();
    repaint();
}

bool DesktopStrip::isMouseOverThroughButton() const
{
    return throughButton.isShowing()
        && throughButton.getScreenBounds().contains(juce::Desktop::getMousePosition());
}

void DesktopStrip::refresh()
{
    const auto before = std::exchange(shown, processor.engine.reading());
    const auto mouse = juce::Desktop::getMousePosition();
    const bool wasHover = std::exchange(hover, getScreenBounds().contains(mouse));

    // While click-through is on the window ignores the mouse, except right over the
    // "Turn off click-through" button so you can always get the strip back.
    if (through)
    {
        const bool nowHot = isMouseOverThroughButton();
        if (nowHot != hot)
        {
            hot = nowHot;
            native::setIgnoresMouse(*this, !hot);
        }
    }

    // The tools stay faint until you point at them.
    auto toolsArea = getScreenBounds().reduced(10, 8).removeFromBottom(toolsHeight);
    toolsArea = toolsArea.removeFromRight(through ? 170 : 290);
    const bool lit = toolsArea.contains(mouse);
    const float alpha = through ? (hot ? 1.0f : 0.6f) : (lit ? 1.0f : 0.55f);
    for (auto* c : std::initializer_list<juce::Component*> { &glass, &throughButton, &backButton })
        c->setAlpha(alpha);
    toolsLit = lit;
    // The whole strip is see-through, so it's only redrawn when something on it looks different.
    if (hover != wasHover || shown.state != before.state || shown.target != before.target
        || attunerui::litLed(shown) != attunerui::litLed(before)
        || attunerui::centsText(shown) != attunerui::centsText(before) || attunerui::hzText(shown) != attunerui::hzText(before))
        repaint();
}

void DesktopStrip::paint(juce::Graphics& g)
{
    useTheme(getTheme());
    const float level = (float)glass.getValue();
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(enclosure.withAlpha(level));
    g.fillRoundedRectangle(r, 16.0f);
    g.setColour(edge.withAlpha(juce::jmin(1.0f, level + 0.15f)));
    g.drawRoundedRectangle(r, 16.0f, 1.0f);
    if (hover && !through)
    {
        g.setColour(cyan.withAlpha(0.35f));
        g.drawRoundedRectangle(r, 16.0f, 1.0f);
    }

    // Note on the left; LEDs and numbers to its right.
    auto content = getLocalBounds().toFloat();
    content.removeFromLeft(16.0f);
    content.removeFromRight(14.0f);
    content.removeFromTop(10.0f);
    content.removeFromBottom((float)toolsHeight + 12.0f);
    const float noteSize = juce::jlimit(40.0f, 140.0f, content.getHeight() * 0.95f);
    const auto noteColumn = content.removeFromLeft(noteSize * 1.55f);
    content.removeFromLeft(10.0f);

    const auto name = shown.target >= 0 ? mage::attuner::noteName(shown.target) : juce::String::fromUTF8("\xe2\x80\x93");
    const auto oct = shown.target >= 0 ? juce::String(mage::attuner::noteOctave(shown.target)) : juce::String();
    const auto nf = font(noteSize, true), of = font(noteSize * 0.3f, true);
    const float nw = juce::GlyphArrangement::getStringWidth(nf, name);
    const float ow = oct.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth(of, oct) + 3.0f;
    const float x = noteColumn.getCentreX() - (nw + ow) * 0.5f;
    if (shown.state == Reading::State::in)
    {
        g.setColour(cyan.withAlpha(0.22f));
        g.fillEllipse(noteColumn.withSizeKeepingCentre(nw + 30.0f, noteSize * 0.85f));
    }
    g.setFont(nf);
    shadowedText(g, name, { x, noteColumn.getY(), nw + 4.0f, noteColumn.getHeight() }, juce::Justification::centredLeft,
                 attunerui::noteColour(shown));
    g.setFont(of);
    shadowedText(g, oct, { x + nw + 3.0f, noteColumn.getCentreY(), ow + 4.0f, noteSize * 0.4f },
                 juce::Justification::centredLeft, muted.withAlpha(shown.state == Reading::State::idle ? 0.35f : 1.0f));

    const float rowH = content.getHeight() * 0.5f;
    attunerui::drawLeds(g, content.removeFromTop(rowH), shown, juce::jlimit(6.0f, 11.0f, content.getWidth() / 26.0f), 0.3f);
    g.setFont(font(15.0f, true));
    const auto numColour = ivory.withAlpha(shown.state == Reading::State::idle ? 0.45f : 1.0f);
    shadowedText(g, attunerui::centsText(shown), content, juce::Justification::centredLeft, numColour);
    shadowedText(g, attunerui::hzText(shown), content, juce::Justification::centredRight, numColour);
}

void DesktopStrip::mouseDown(const juce::MouseEvent& e)
{
    if (!through)
        dragger.startDraggingComponent(this, e);
}

void DesktopStrip::mouseDrag(const juce::MouseEvent& e)
{
    if (!through)
        dragger.dragComponent(this, e, &constrainer);
}

void DesktopStrip::mouseUp(const juce::MouseEvent&)
{
    saveBounds();
}

// ---------------------------------------------------------------------------
DesktopController::DesktopController(AttunerAudioProcessor& p, juce::Component& ed) : processor(p), editor(ed)
{
    hotKeys = std::make_unique<native::HotKeys>(
        [this] { setDesktop(!desktop); },
        [this]
        {
            if (!desktop)
            {
                setDesktop(true);
                juce::Component::SafePointer<juce::Component> safe(&editor);
                juce::Timer::callAfterDelay(150, [this, safe] { if (safe != nullptr) setClickThrough(true); });
            }
            else
                setClickThrough(!through);
        });
    // Clicks pass straight through a click-through strip, so bringing the app to the front
    // (Dock icon, Cmd-Tab) means "I want it back": turn click-through off.
    activation = std::make_unique<native::ActivationWatcher>([this]
    {
        if (through && strip != nullptr && !strip->isMouseOverThroughButton())
            setClickThrough(false);
    });
   #if JUCE_MAC
    juce::MenuBarModel::setMacMainMenu(this);
   #endif
}

DesktopController::~DesktopController()
{
   #if JUCE_MAC
    juce::MenuBarModel::setMacMainMenu(nullptr);
   #endif
    if (strip != nullptr)
        strip->saveBounds();
    activation.reset();
    hotKeys.reset();
    strip.reset();
}

void DesktopController::setDesktop(bool on)
{
    if (on == desktop)
        return;
    desktop = on;
    auto* window = editor.getTopLevelComponent();
    if (on)
    {
        if (strip == nullptr)
            strip = std::make_unique<DesktopStrip>(processor, *this);
        else
            strip->restoreBounds();
        strip->setVisible(true);
        strip->toFront(false);
        if (window != nullptr && window != &editor)
            window->setVisible(false);
    }
    else
    {
        setClickThrough(false);
        if (strip != nullptr)
        {
            strip->saveBounds();
            strip->setVisible(false);
        }
        if (window != nullptr)
        {
            window->setVisible(true);
            window->toFront(true);
        }
    }
    menuItemsChanged();
}

void DesktopController::setClickThrough(bool on)
{
    on = on && desktop && strip != nullptr;
    if (on == through)
        return;
    through = on;
    if (strip != nullptr)
        strip->showThrough(on);
    // You turned click-through on to work in the app underneath: hand it the focus back.
    if (on && native::isAppActive())
        native::deactivateApp();
    menuItemsChanged();
}

void DesktopController::refresh()
{
    if (desktop && strip != nullptr)
        strip->refresh();
}

juce::PopupMenu DesktopController::getMenuForIndex(int, const juce::String&)
{
    juce::PopupMenu m;
    m.addItem(juce::PopupMenu::Item("Window mode").setID(1).setTicked(!desktop));
    m.addItem(juce::PopupMenu::Item(juce::String::fromUTF8("Desktop mode  (\xe2\x8c\xa5\xe2\x87\xa7\xe2\x8c\x98T)")).setID(2).setTicked(desktop));
    m.addItem(juce::PopupMenu::Item(juce::String::fromUTF8("Click-through  (\xe2\x8c\xa5\xe2\x87\xa7\xe2\x8c\x98" "C)"))
                  .setID(3).setTicked(through).setEnabled(desktop));
    return m;
}

void DesktopController::menuItemSelected(int itemID, int)
{
    if (itemID == 1)      setDesktop(false);
    else if (itemID == 2) setDesktop(true);
    else if (itemID == 3) setClickThrough(!through);
}
