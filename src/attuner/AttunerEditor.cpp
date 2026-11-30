#include "AttunerEditor.h"
#include "DesktopStrip.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace mage::ui;
using namespace mage::ui::colours;
using mage::attuner::Reading;

namespace attunerui
{
namespace
{
    const juce::Colour edge { 0xff40536a };

    juce::String dash() { return juce::String::fromUTF8("\xe2\x80\x94"); }   // em dash
    juce::String minus() { return juce::String::fromUTF8("\xe2\x88\x92"); }  // minus sign

    juce::Path diamond(juce::Point<float> c, float side)
    {
        juce::Path p;
        p.addRectangle(-side * 0.5f, -side * 0.5f, side, side);
        p.applyTransform(juce::AffineTransform::rotation(juce::MathConstants<float>::pi * 0.25f).translated(c));
        return p;
    }
}

juce::Colour noteColour(const Reading& r)
{
    if (r.state == Reading::State::in)
        return cyan;
    return r.state == Reading::State::off ? ivory : ivory.withAlpha(0.35f);
}

juce::String centsText(const Reading& r)
{
    if (r.target < 0)
        return dash() + juce::String::fromUTF8(" \xc2\xa2");
    const int c = juce::roundToInt(std::abs(r.cents));
    return (r.cents >= 0.0f ? "+" : minus()) + juce::String(c) + juce::String::fromUTF8(" \xc2\xa2");
}

juce::String hzText(const Reading& r)
{
    return r.target < 0 ? dash() + " Hz" : juce::String(r.hz, 1) + " Hz";
}

juce::String statusText(const Reading& r)
{
    if (r.state == Reading::State::idle)
        return juce::String::fromUTF8("Listening\xe2\x80\xa6 play a string");
    if (r.state == Reading::State::in)
        return "In tune";
    const bool flat = r.cents < 0.0f;
    if (std::abs(r.cents) > 50.0f)
        return flat ? juce::String::fromUTF8("Way flat \xe2\x80\x94 tune up") : juce::String::fromUTF8("Way sharp \xe2\x80\x94 tune down");
    return flat ? juce::String::fromUTF8("Flat \xe2\x80\x94 tune up \xe2\x86\x91") : juce::String::fromUTF8("Sharp \xe2\x80\x94 tune down \xe2\x86\x93");
}

void drawLeds(juce::Graphics& g, juce::Rectangle<float> area, const Reading& r, float side, float offAlpha)
{
    const float cell = area.getWidth() / 21.0f;
    const bool live = r.state != Reading::State::idle;
    const bool inTune = r.state == Reading::State::in;
    const int idx = live ? juce::roundToInt(juce::jlimit(-50.0f, 50.0f, r.cents) / 5.0f) + 10 : -100;
    for (int i = 0; i < 21; ++i)
    {
        const juce::Point<float> c { area.getX() + cell * ((float)i + 0.5f), area.getCentreY() };
        const bool centre = i == 10;
        const float s = centre ? side * 1.45f : side;
        if (centre)
        {
            g.setColour(cyan.withAlpha(0.45f));
            g.strokePath(diamond(c, s + 4.0f), juce::PathStrokeType(1.0f));
        }
        auto shape = diamond(c, s);
        if (i == idx)
        {
            const auto col = centre ? cyan : pink;
            g.setColour(col.withAlpha(0.3f));
            g.fillEllipse(juce::Rectangle<float>(s * 2.6f, s * 2.6f).withCentre(c));
            g.setColour(col);
        }
        else if (std::abs(i - idx) == 1 && !inTune)
            g.setColour(pink.withAlpha(0.35f));
        else
            g.setColour(muted.withAlpha(offAlpha));
        g.fillPath(shape);
    }
}

// ---------------------------------------------------------------------------
StringRow::StringRow(mage::attuner::Engine& e) : engine(e)
{
    setTooltip("Auto-detects the nearest string. Tap a string to lock to it; tap again to go back to auto.");
}

juce::Rectangle<float> StringRow::buttonArea(int index, int count) const
{
    const float d = 44.0f, gap = 8.0f;
    const float total = (float)count * d + (float)(count - 1) * gap;
    const float x0 = ((float)getWidth() - total) * 0.5f;
    return { x0 + (float)index * (d + gap), ((float)getHeight() - d) * 0.5f, d, d };
}

void StringRow::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& notes = engine.strings();
    const auto& r = engine.reading();
    const int n = (int)notes.size();
    for (int i = 0; i < n; ++i)
    {
        const int m = notes[(size_t)i];
        const auto b = buttonArea(i, n);
        const bool locked = engine.getLock() == m;
        const bool hit = r.string == m;
        const bool in = hit && r.state == Reading::State::in;
        if (hit && !locked)
        {
            g.setColour((in ? cyan : pink).withAlpha(0.22f));
            g.fillEllipse(b.expanded(5.0f));
        }
        if (locked)
        {
            juce::ColourGradient grad(cyan, b.getX(), b.getY(), pink, b.getRight(), b.getBottom(), false);
            g.setGradientFill(grad);
            g.fillEllipse(b);
        }
        else
        {
            g.setColour(currentTheme().screen.withAlpha(0.85f));
            g.fillEllipse(b);
            g.setColour(in ? cyan : hit ? pink : edge);
            g.drawEllipse(b.reduced(0.75f), 1.5f);
        }
        const auto name = mage::attuner::noteName(m);
        const auto oct = juce::String(mage::attuner::noteOctave(m));
        const auto nf = font(17.0f, true), of = font(11.0f, true);
        const float nw = juce::GlyphArrangement::getStringWidth(nf, name);
        const float ow = juce::GlyphArrangement::getStringWidth(of, oct);
        const float x = b.getCentreX() - (nw + ow + 1.0f) * 0.5f;
        g.setFont(nf);
        g.setColour(locked ? bg : in ? cyan : ivory);
        g.drawText(name, juce::Rectangle<float>(x, b.getY(), nw + 2.0f, b.getHeight()), juce::Justification::centredLeft, false);
        g.setFont(of);
        g.setColour(locked ? metal : muted);
        g.drawText(oct, juce::Rectangle<float>(x + nw + 1.0f, b.getCentreY() - 2.0f, ow + 2.0f, 14.0f),
                   juce::Justification::centredLeft, false);
    }
}

void StringRow::mouseDown(const juce::MouseEvent& e)
{
    const auto& notes = engine.strings();
    for (int i = 0; i < (int)notes.size(); ++i)
        if (buttonArea(i, (int)notes.size()).contains(e.position))
        {
            engine.toggleLock(notes[(size_t)i]);
            repaint();
            if (onChange)
                onChange();
            return;
        }
}

// ---------------------------------------------------------------------------
A4Stepper::A4Stepper(juce::AudioProcessorValueTreeState& s) : param(*s.getParameter("a4"))
{
    attachment = std::make_unique<juce::ParameterAttachment>(param, [this](float v)
    {
        value = juce::roundToInt(v);
        repaint();
    });
    attachment->sendInitialUpdate();
    down.setTooltip("Lower the reference pitch");
    up.setTooltip("Raise the reference pitch");
    down.onClick = [this] { step(-1); };
    up.onClick = [this] { step(1); };
    addAndMakeVisible(down);
    addAndMakeVisible(up);
}

void A4Stepper::step(int delta)
{
    attachment->setValueAsCompleteGesture((float)juce::jlimit(415, 466, value + delta));
}

void A4Stepper::resized()
{
    auto r = getLocalBounds();
    down.setBounds(r.removeFromLeft(getHeight()));
    up.setBounds(r.removeFromRight(getHeight()));
}

void A4Stepper::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    g.setColour(ivory);
    g.setFont(font(17.0f, true));
    g.drawText(juce::String(value) + " Hz", getLocalBounds().reduced(getHeight(), 0), juce::Justification::centred, false);
}

// ---------------------------------------------------------------------------
Panel::Panel(AttunerAudioProcessor& p, bool isStandalone)
    : processor(p), standalone(isStandalone), strings(p.engine), a4(p.state),
      mute(p.state, "mute", "MUTE OUTPUT", pink)
{
    tuning.addItemList(mage::attuner::tuningLabels(), 1);
    tuningAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, "tuning", tuning);
    tuning.setTooltip("Tuning");
    addAndMakeVisible(tuning);
    addAndMakeVisible(strings);
    addAndMakeVisible(a4);
    strings.onChange = [this] { repaint(); };

    if (standalone)
    {
        desktopButton.setTooltip(juce::String::fromUTF8("Slim floating strip that sits over your DAW (Option+Shift+Cmd+T from any app)"));
        audioButton.setTooltip("Choose your audio interface and input channel");
        addAndMakeVisible(desktopButton);
        addAndMakeVisible(audioButton);
    }
    else
    {
        mute.setTooltip("Silence the output while you tune, like a tuner pedal");
        addAndMakeVisible(mute);
    }
}

void Panel::resized()
{
    desktopButton.setBounds(270, 25, 124, 34);
    strings.setBounds(14, 488, 392, 52);
    tuning.setBounds(14, 596, 392, 38);
    a4.setBounds(14, 666, 186, 38);
    audioButton.setBounds(220, 666, 186, 38);
    mute.setBounds(220, 666, 186, 38);
}

void Panel::refresh()
{
    shown = processor.engine.reading();
    const float target = shown.state == Reading::State::idle ? needle : juce::jlimit(-50.0f, 50.0f, shown.cents);
    needle += (target - needle) * 0.65f;
    strings.repaint();
    repaint();
}

void Panel::paint(juce::Graphics& g)
{
    useTheme(getTheme());
    const auto& t = getTheme();
    g.fillAll(bg);
    juce::ColourGradient aura(cyan.withAlpha(0.07f), 0.0f, 0.0f, violet.withAlpha(0.08f), (float)designWidth, (float)designHeight, false);
    g.setGradientFill(aura);
    g.fillRect(getLocalBounds());

    // ---- Header ----
    const juce::Rectangle<float> header { 14.0f, 14.0f, 392.0f, 56.0f };
    g.setColour(t.header);
    g.fillRoundedRectangle(header, 12.0f);
    g.setColour(t.headerLine);
    g.drawRoundedRectangle(header.reduced(0.5f), 12.0f, 1.0f);
    const juce::Rectangle<float> markArea { 24.0f, 20.0f, 44.0f, 44.0f };
    if (shown.state == Reading::State::in)
    {
        // The mark lights up cyan when a string is in tune.
        Theme lit = t;
        lit.pink = lit.violet = lit.glow = cyan;
        useTheme(lit);
        drawLogo(g, Logo::mark, markArea);
        useTheme(t);
    }
    else
        drawLogo(g, Logo::mark, markArea);
    const auto brandFont = font(21.0f, true, 0.3f);
    const float brandWidth = juce::GlyphArrangement::getStringWidth(brandFont, "MAGE");
    g.setColour(pink);
    g.setFont(brandFont);
    g.drawText("MAGE", juce::Rectangle<float>(76.0f, 26.0f, brandWidth + 4.0f, 32.0f), juce::Justification::centredLeft, false);
    g.setColour(muted);
    g.setFont(font(12.0f, true, 0.18f));
    g.drawText("ATTUNER", juce::Rectangle<float>(76.0f + brandWidth + 10.0f, 28.0f, 100.0f, 30.0f),
               juce::Justification::centredLeft, false);

    // ---- Readout ----
    const juce::Rectangle<float> screen { 14.0f, 82.0f, 392.0f, 392.0f };
    g.setColour(t.screen);
    g.fillRoundedRectangle(screen, 14.0f);
    {
        juce::ColourGradient top(cyan.withAlpha(0.12f), screen.getCentreX(), screen.getY() + 110.0f,
                                 cyan.withAlpha(0.0f), screen.getCentreX(), screen.getY() + 320.0f, true);
        g.setGradientFill(top);
        g.fillRoundedRectangle(screen, 14.0f);
        juce::ColourGradient bottom(pink.withAlpha(0.09f), screen.getCentreX(), screen.getBottom() - 20.0f,
                                    pink.withAlpha(0.0f), screen.getCentreX(), screen.getBottom() - 210.0f, true);
        g.setGradientFill(bottom);
        g.fillRoundedRectangle(screen, 14.0f);
    }
    g.setColour(cyan.withAlpha(0.22f));
    g.drawRoundedRectangle(screen.reduced(0.5f), 14.0f, 1.0f);

    // Note name + octave.
    {
        const auto col = noteColour(shown);
        const auto name = shown.target >= 0 ? mage::attuner::noteName(shown.target) : juce::String::fromUTF8("\xe2\x80\x93");
        const auto oct = shown.target >= 0 ? juce::String(mage::attuner::noteOctave(shown.target)) : juce::String();
        const auto nf = font(92.0f, true), of = font(26.0f, true);
        const float nw = juce::GlyphArrangement::getStringWidth(nf, name);
        const float ow = oct.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth(of, oct) + 4.0f;
        const float x = screen.getCentreX() - (nw + ow) * 0.5f;
        const juce::Rectangle<float> noteArea { x, 94.0f, nw + 4.0f, 104.0f };
        if (shown.state == Reading::State::in)
        {
            g.setColour(cyan.withAlpha(0.25f));
            g.fillEllipse(noteArea.withSizeKeepingCentre(nw + 60.0f, 90.0f));
        }
        g.setColour(col);
        g.setFont(nf);
        g.drawText(name, noteArea, juce::Justification::centredLeft, false);
        g.setColour(shown.state == Reading::State::idle ? muted.withAlpha(0.35f) : muted);
        g.setFont(of);
        g.drawText(oct, juce::Rectangle<float>(x + nw + 4.0f, 150.0f, ow + 4.0f, 34.0f), juce::Justification::centredLeft, false);
    }

    paintDial(g, { 45.0f, 196.0f, 330.0f, 187.0f });
    drawLeds(g, { 30.0f, 390.0f, 360.0f, 20.0f }, shown, 9.0f, 0.16f);

    const float numsAlpha = shown.state == Reading::State::idle ? 0.35f : 1.0f;
    g.setColour(muted.withAlpha(numsAlpha));
    g.setFont(font(15.0f, true));
    g.drawText(centsText(shown), juce::Rectangle<float>(32.0f, 414.0f, 170.0f, 22.0f), juce::Justification::centredLeft, false);
    g.drawText(hzText(shown), juce::Rectangle<float>(218.0f, 414.0f, 170.0f, 22.0f), juce::Justification::centredRight, false);
    g.setColour(shown.state == Reading::State::in ? cyan : ivory);
    g.setFont(font(16.0f, false));
    g.drawText(statusText(shown), juce::Rectangle<float>(24.0f, 440.0f, 372.0f, 24.0f), juce::Justification::centred, false);

    // ---- Strings / hint ----
    const bool chromatic = processor.engine.strings().empty();
    strings.setVisible(!chromatic);
    g.setColour(muted);
    g.setFont(font(12.5f, false));
    g.drawText(chromatic ? juce::String("Chromatic: shows whatever note you play.")
                         : juce::String("Auto-detects the nearest string. Tap a string to lock to it."),
               juce::Rectangle<float>(14.0f, chromatic ? 500.0f : 544.0f, 392.0f, 18.0f), juce::Justification::centred, false);

    // ---- Control labels ----
    g.setColour(muted);
    g.setFont(font(11.0f, true, 0.14f));
    g.drawText("TUNING", juce::Rectangle<float>(16.0f, 576.0f, 200.0f, 16.0f), juce::Justification::centredLeft, false);
    g.drawText("REFERENCE A4", juce::Rectangle<float>(16.0f, 646.0f, 186.0f, 16.0f), juce::Justification::centredLeft, false);
    g.drawText(standalone ? "INPUT" : "OUTPUT", juce::Rectangle<float>(222.0f, 646.0f, 186.0f, 16.0f),
               juce::Justification::centredLeft, false);
}

void Panel::paintDial(juce::Graphics& g, juce::Rectangle<float> area)
{
    // Laid out on the original 300 x 170 dial grid; the pivot sits at (150, 158).
    const float s = area.getWidth() / 300.0f;
    const auto pt = [&](float c, float r)
    {
        const float a = juce::degreesToRadians(c * 1.2f);
        return juce::Point<float> { area.getX() + (150.0f + r * std::sin(a)) * s, area.getY() + (158.0f - r * std::cos(a)) * s };
    };
    const juce::Point<float> pivot = pt(0.0f, 0.0f);
    const auto arc = [&](float r, float c0, float c1)
    {
        juce::Path p;
        p.addCentredArc(pivot.x, pivot.y, r * s, r * s, 0.0f, juce::degreesToRadians(c0 * 1.2f), juce::degreesToRadians(c1 * 1.2f), true);
        return p;
    };

    g.setColour(blue.withAlpha(0.5f));
    g.strokePath(arc(142.0f, -56.0f, 56.0f), juce::PathStrokeType(1.0f * s));

    for (int c = -50; c <= 50; c += 5)
    {
        const bool big = c % 25 == 0;
        g.setColour(big ? ivory : muted);
        g.drawLine(juce::Line<float>(pt((float)c, 130.0f), pt((float)c, big ? 114.0f : 121.0f)), (big ? 2.5f : 1.5f) * s);
        if (big)
        {
            const auto label = c > 0 ? "+" + juce::String(c) : c == 0 ? juce::String("0") : minus() + juce::String(-c);
            const auto lp = pt((float)c, 98.0f);
            g.setColour(muted);
            g.setFont(font(12.0f * s, false));
            g.drawText(label, juce::Rectangle<float>(40.0f, 16.0f).withCentre(lp), juce::Justification::centred, false);
        }
    }

    // Flat (descending) and sharp (ascending) sigils at the ends of the scale.
    const auto glyph = [&](float c, bool sharp)
    {
        const auto o = pt(c, 146.0f);
        const float k = sharp ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath(o.x - 5.0f * s, o.y - 6.0f * s * k);
        p.lineTo(o.x, o.y);
        p.lineTo(o.x + 5.0f * s, o.y - 6.0f * s * k);
        p.startNewSubPath(o.x, o.y);
        p.lineTo(o.x, o.y + 7.0f * s * k);
        g.setColour(pink.withAlpha(0.75f));
        g.strokePath(p, juce::PathStrokeType(1.6f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    glyph(-60.0f, false);
    glyph(60.0f, true);

    // In-tune zone.
    const auto zone = arc(138.0f, -5.0f, 5.0f);
    g.setColour(cyan.withAlpha(0.15f));
    g.strokePath(zone, juce::PathStrokeType(13.0f * s));
    g.setColour(cyan.withAlpha(0.45f));
    g.strokePath(zone, juce::PathStrokeType(7.0f * s));

    // Needle.
    const bool in = shown.state == Reading::State::in;
    const auto tip = pt(needle, 122.0f);
    const juce::Line<float> line { pivot, tip };
    g.setColour((in ? cyan : pink).withAlpha(0.25f));
    g.drawLine(line, 8.0f * s);
    if (in)
        g.setColour(cyan);
    else
        g.setGradientFill(juce::ColourGradient(blue, pivot.x, pivot.y, pink, tip.x, tip.y, false));
    juce::Path needlePath;
    needlePath.startNewSubPath(pivot);
    needlePath.lineTo(tip);
    g.strokePath(needlePath, juce::PathStrokeType(3.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto hub = juce::Rectangle<float>(12.0f * s, 12.0f * s).withCentre(pivot);
    g.setColour(juce::Colour(0xff101827));
    g.fillEllipse(hub);
    g.setColour(cyan);
    g.drawEllipse(hub, 2.0f * s);
}
} // namespace attunerui

// ---------------------------------------------------------------------------
AttunerEditor::AttunerEditor(AttunerAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p), panel(p, p.isStandalone())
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
