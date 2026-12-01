#include "TunerRoomView.h"

using namespace mage::ui;
using namespace mage::ui::colours;

TunerButton::TunerButton()
{
    setTooltip("Open the tuner (it listens to your guitar input)");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void TunerButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& T = currentTheme();
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const bool hover = isMouseOver();
    g.setColour(T.bg);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour(muted.withAlpha(hover ? 0.95f : 0.6f));
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.3f);

    // A little needle dial.
    const float d = r.getHeight() - 10.0f;
    const auto dial = juce::Rectangle<float>(d, d).withCentre({ r.getX() + 5.0f + d * 0.5f, r.getCentreY() });
    juce::Path arc;
    arc.addCentredArc(dial.getCentreX(), dial.getBottom() - 4.0f, d * 0.48f, d * 0.48f, 0.0f,
                      -juce::MathConstants<float>::pi * 0.38f, juce::MathConstants<float>::pi * 0.38f, true);
    g.setColour(blue.withAlpha(0.8f));
    g.strokePath(arc, juce::PathStrokeType(1.4f));
    g.setColour(cyan);
    g.drawLine(dial.getCentreX(), dial.getBottom() - 4.0f, dial.getCentreX() + d * 0.12f, dial.getY() + 5.0f, 1.8f);
    g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre({ dial.getCentreX(), dial.getBottom() - 4.0f }));

    g.setColour(hover ? ivory : ivory.withAlpha(0.85f));
    g.setFont(font(13.0f, true, 0.25f));
    g.drawText("TUNER", r.withTrimmedLeft(d + 12.0f), juce::Justification::centredLeft);
}

// ===========================================================================
TunerRoomView::TunerRoomView(MageAudioProcessor& p)
    : processor(p),
      panel(p.state, p.tunerEngine, attunerui::Panel::Mode::amp, { "tunerTuning", "tunerA4", "tunerMute" })
{
    addAndMakeVisible(back);
    addAndMakeVisible(panel);
    back.setTooltip("Close the tuner");
    back.onClick = [this] { if (onClose) onClose(); };
}

void TunerRoomView::refresh()
{
    auto& engine = processor.tunerEngine;
    engine.setTuning((int)processor.state.getRawParameterValue("tunerTuning")->load());
    engine.setA4(processor.state.getRawParameterValue("tunerA4")->load());
    engine.update(processor.tunerTap);
    panel.refresh();
    const int t = juce::roundToInt(processor.state.getRawParameterValue("transpose")->load());
    if (t != shownTranspose)
    {
        shownTranspose = t;
        repaint();
    }
}

void TunerRoomView::resized()
{
    back.setBounds(24, 18, 170, 36);
    // The Attuner's own face, scaled to fit the height.
    using attunerui::Panel;
    const float scale = juce::jmin(1.0f, ((float)getHeight() - 40.0f) / (float)Panel::designHeight);
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale)
                           .translated(((float)getWidth() - Panel::designWidth * scale) * 0.5f, 20.0f));
}

void TunerRoomView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat();
    g.fillAll(bg);
    juce::ColourGradient aura(cyan.withAlpha(0.08f), 0.0f, 0.0f, violet.withAlpha(0.10f), r.getWidth(), r.getHeight(), false);
    g.setGradientFill(aura);
    g.fillRect(r);

    // Side notes, left of the tuner.
    juce::Rectangle<float> notes { 32.0f, 90.0f, 320.0f, 240.0f };
    g.setColour(muted);
    g.setFont(font(13.0f, false));
    g.drawFittedText("The tuner listens to your guitar as it comes in, before transpose, the pedals and the amp.",
                     notes.removeFromTop(64.0f).toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
    if (shownTranspose != 0)
    {
        g.setColour(pink);
        g.drawFittedText("TRANSPOSE is " + juce::String(shownTranspose > 0 ? "+" : "") + juce::String(shownTranspose)
                             + " st. Tune your guitar as normal: the amp shifts it after the tuner.",
                         notes.removeFromTop(64.0f).toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
    }
}
