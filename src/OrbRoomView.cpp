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
    : on(p.state, mage::orb::onID(), "ON", cyan),
      place(p.state, mage::orb::placeID(), cyan),
      view(p.state, &p.orbTap)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &back, &on, &place, &view })
        addAndMakeVisible(c);
    back.setTooltip("Close the Orb");
    back.onClick = [this] { if (onClose) onClose(); };
    on.setTooltip("Switch the Orb on or off");
    place.setTooltip("PRE: in front of the amp, like an EQ pedal (shapes what gets distorted). "
                     "POST: after the cab, like a mixing EQ.");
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
    repaint();
}

void OrbRoomView::resized()
{
    back.setBounds(24, 18, 170, 36);
    place.setBounds(getWidth() - 24 - 170, 20, 170, 32);
    on.setBounds(getWidth() - 24 - 170 - 100, 20, 84, 32);
    view.setBounds(getLocalBounds().withTrimmedTop(70).withTrimmedBottom(46).reduced(40, 0));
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
