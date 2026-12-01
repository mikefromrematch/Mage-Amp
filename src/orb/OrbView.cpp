#include "orb/OrbView.h"

using namespace mage::ui;
using namespace mage::ui::colours;

namespace mage::orb
{
namespace
{
    constexpr float lowestHz = 50.0f, highestHz = 12800.0f;
    // Height on the sphere (0 = bottom, 1 = top) for a frequency, and back.
    float heightOf(float hz) { return std::log(hz / lowestHz) / std::log(highestHz / lowestHz); }
    float hzAt(float u) { return lowestHz * std::pow(highestHz / lowestHz, u); }
}

juce::Colour bandColour(int band)
{
    const float t = (float)band / (float)(numBands - 1);
    return t < 0.5f ? violet.interpolatedWith(pink, t * 2.0f) : pink.interpolatedWith(cyan, (t - 0.5f) * 2.0f);
}

// ===========================================================================
Fader::Fader(juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& text, juce::Colour a)
    : caption(text), accent(a)
{
    slider.setSliderStyle(juce::Slider::LinearVertical);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setScrollWheelEnabled(true);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, paramID, slider);
    if (auto* param = state.getParameter(paramID))
    {
        slider.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
        slider.setTooltip(param->getName(64) + "  (double-click to reset, right-click for MIDI Learn)");
    }
}

void Fader::resized()
{
    slider.setBounds(getLocalBounds().withTrimmedTop(22).withTrimmedBottom(24));
}

void Fader::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat();
    const float v = (float)slider.getValue();
    const bool showValue = slider.isMouseOverOrDragging() || std::abs(v) > 0.05f;
    g.setFont(font(11.0f, true, 0.05f));
    g.setColour(showValue ? accent.brighter(0.3f) : muted.withAlpha(0.5f));
    g.drawText((v > 0.05f ? "+" : "") + juce::String(v, 1), r.withHeight(18.0f), juce::Justification::centred);
    g.setColour(ivory.withAlpha(0.85f));
    g.setFont(font(12.0f, true, 0.12f));
    g.drawText(caption, r.withTrimmedTop(r.getHeight() - 20.0f), juce::Justification::centred);
}

void Fader::Track::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& T = currentTheme();
    const auto r = getLocalBounds().toFloat();
    const float cx = r.getCentreX();
    const float top = (float)getPositionOfValue(getMaximum()), bottom = (float)getPositionOfValue(getMinimum());
    const float zero = (float)getPositionOfValue(0.0), pos = (float)getPositionOfValue(getValue());

    // Slot and tick marks.
    g.setColour(T.screen);
    g.fillRoundedRectangle(cx - 4.0f, top - 4.0f, 8.0f, bottom - top + 8.0f, 4.0f);
    g.setColour(owner.accent.withAlpha(0.25f));
    g.drawRoundedRectangle(cx - 4.0f, top - 4.0f, 8.0f, bottom - top + 8.0f, 4.0f, 1.0f);
    for (int k = 0; k <= 6; ++k)
    {
        const float y = top + (bottom - top) * (float)k / 6.0f;
        g.setColour(k == 3 ? ivory.withAlpha(0.5f) : dim.withAlpha(0.8f));
        g.drawHorizontalLine(juce::roundToInt(y), cx - (k == 3 ? 16.0f : 11.0f), cx - 7.0f);
        g.drawHorizontalLine(juce::roundToInt(y), cx + 7.0f, cx + (k == 3 ? 16.0f : 11.0f));
    }
    // Lit from the 0 dB line to the thumb.
    g.setColour(owner.accent.withAlpha(0.85f));
    g.fillRoundedRectangle(cx - 2.0f, juce::jmin(zero, pos), 4.0f, std::abs(pos - zero), 2.0f);

    // Thumb: a small jewel.
    const auto thumb = juce::Rectangle<float>(30.0f, 16.0f).withCentre({ cx, pos });
    if (isMouseOverOrDragging())
    {
        g.setColour(owner.accent.withAlpha(0.22f));
        g.fillRoundedRectangle(thumb.expanded(5.0f), 9.0f);
    }
    juce::ColourGradient cap(T.capHi, thumb.getX(), thumb.getY(), T.capLo, thumb.getX(), thumb.getBottom(), false);
    g.setGradientFill(cap);
    g.fillRoundedRectangle(thumb, 6.0f);
    g.setColour(owner.accent);
    g.drawRoundedRectangle(thumb, 6.0f, 1.4f);
    g.fillRoundedRectangle(thumb.getCentreX() - 8.0f, thumb.getCentreY() - 1.0f, 16.0f, 2.0f, 1.0f);
}

// ===========================================================================
Display::Display(juce::AudioProcessorValueTreeState& s, SpectrumTap* t) : state(s), tap(t)
{
    setInterceptsMouseClicks(false, false);
    startTimerHz(30);
}

void Display::timerCallback()
{
    if (!isShowing())
        return;
    // Newest audio into a rolling 2048-sample window, then band energies from an FFT.
    if (tap != nullptr)
    {
        std::array<float, 2048> fresh {};
        const int got = tap->pull(fresh.data(), (int)fresh.size());
        if (got > 0)
        {
            std::move(history.begin() + got, history.end(), history.begin());
            std::copy(fresh.begin(), fresh.begin() + got, history.end() - got);
        }
        std::fill(fftData.begin(), fftData.end(), 0.0f);
        std::copy(history.begin(), history.end(), fftData.begin());
        window.multiplyWithWindowingTable(fftData.data(), 2048);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        const double rate = tap->getSampleRate();
        float total = 0.0f;
        for (int b = 0; b < numBands; ++b)
        {
            const int lo = juce::jmax(1, (int)(bandHz[b] / 1.414f * 2048.0f / (float)rate));
            const int hi = juce::jmin(1023, juce::jmax(lo + 1, (int)(bandHz[b] * 1.414f * 2048.0f / (float)rate)));
            float sum = 0.0f;
            for (int k = lo; k <= hi; ++k)
                sum += fftData[(size_t)k] * fftData[(size_t)k];
            const float db = 10.0f * std::log10(sum / 1024.0f + 1.0e-12f);
            const float target = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 50.0f);
            auto& e = energy[(size_t)b];
            e += (target - e) * (target > e ? 0.5f : 0.12f);
            total += e;
        }
        loudness += (total / numBands - loudness) * 0.2f;
    }
    phase += 0.012f + 0.06f * loudness;
    if (phase > juce::MathConstants<float>::twoPi)
        phase -= juce::MathConstants<float>::twoPi;
    repaint();
}

void Display::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& T = currentTheme();
    const auto r = getLocalBounds().toFloat();
    const auto c = r.getCentre();
    const float R = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f * 0.8f;
    const bool on = state.getRawParameterValue(onID())->load() > 0.5f;
    const float alpha = on ? 1.0f : 0.4f;

    std::array<float, numBands> gains {};
    for (int b = 0; b < numBands; ++b)
        gains[(size_t)b] = state.getRawParameterValue(bandID(b))->load();
    const float levelDb = state.getRawParameterValue(levelID())->load();

    // Aura.
    {
        const float aura = R * (1.45f + 0.15f * loudness);
        juce::ColourGradient glow(violet.withAlpha((0.16f + 0.18f * loudness) * alpha), c.x, c.y,
                                  violet.withAlpha(0.0f), c.x + aura, c.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(juce::Rectangle<float>(aura * 2.0f, aura * 2.0f).withCentre(c));
    }

    // The surface: lows at the bottom, highs at the top, bulging with the EQ curve.
    juce::Path orb;
    constexpr int points = 180;
    for (int k = 0; k <= points; ++k)
    {
        const float theta = juce::MathConstants<float>::twoPi * (float)k / (float)points;   // 0 = top
        const float fromTop = theta <= juce::MathConstants<float>::pi ? theta : juce::MathConstants<float>::twoPi - theta;
        const float u = 1.0f - fromTop / juce::MathConstants<float>::pi;
        const float db = responseDb(gains, hzAt(u)) + levelDb * 0.35f;
        const float ripple = 0.012f * loudness * std::sin(6.0f * theta + phase * 3.0f);
        const float rad = R * (1.0f + 0.013f * db + ripple);
        const juce::Point<float> p { c.x + rad * std::sin(theta), c.y - rad * std::cos(theta) };
        if (k == 0) orb.startNewSubPath(p); else orb.lineTo(p);
    }
    orb.closeSubPath();

    juce::ColourGradient body(cyan.withAlpha(0.85f * alpha), c.x, c.y - R, violet.withAlpha(0.9f * alpha), c.x, c.y + R, false);
    body.addColour(0.55, pink.withAlpha(0.55f * alpha));
    g.setGradientFill(body);
    g.fillPath(orb);
    {
        // Depth: darker towards the rim, a highlight up and to the left.
        juce::ColourGradient shade(juce::Colours::transparentBlack, c.x, c.y, T.bg.withAlpha(0.75f), c.x + R * 1.1f, c.y, true);
        g.setGradientFill(shade);
        g.fillPath(orb);
        juce::ColourGradient shine(ivory.withAlpha(0.32f * alpha), c.x - R * 0.35f, c.y - R * 0.45f,
                                   ivory.withAlpha(0.0f), c.x - R * 0.35f + R * 0.6f, c.y - R * 0.45f, true);
        g.setGradientFill(shine);
        g.fillPath(orb);
    }

    {
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(orb);
        // Longitudes, turning with the audio.
        for (int j = 0; j < 6; ++j)
        {
            const float a = phase + (float)j * juce::MathConstants<float>::pi / 6.0f;
            const float w = std::abs(std::sin(a)) * R;
            g.setColour(ivory.withAlpha((0.05f + 0.05f * loudness) * alpha));
            g.drawEllipse(juce::Rectangle<float>(w * 2.0f, R * 2.0f).withCentre(c), 1.0f);
        }
        // A latitude for each band, lit by how much of that band is coming through.
        for (int b = 0; b < numBands; ++b)
        {
            const float fromTop = juce::MathConstants<float>::pi * (1.0f - heightOf(bandHz[b]));
            const float y = c.y - R * std::cos(fromTop), half = R * std::sin(fromTop);
            const float e = energy[(size_t)b];
            g.setColour(bandColour(b).brighter(0.4f).withAlpha((0.12f + 0.75f * e) * alpha));
            g.drawEllipse(juce::Rectangle<float>(half * 2.0f, half * 0.28f).withCentre({ c.x, y }), 1.0f + 2.5f * e);
        }
    }

    // Rim glow and outline.
    for (int k = 3; k >= 1; --k)
    {
        g.setColour(cyan.withAlpha(0.06f * alpha));
        g.strokePath(orb, juce::PathStrokeType((float)k * 4.0f));
    }
    g.setColour(ivory.withAlpha(0.55f * alpha));
    g.strokePath(orb, juce::PathStrokeType(1.4f));

    // Band markers on both sides of the rim.
    for (int b = 0; b < numBands; ++b)
    {
        const float fromTop = juce::MathConstants<float>::pi * (1.0f - heightOf(bandHz[b]));
        const float rad = R * (1.0f + 0.013f * (responseDb(gains, bandHz[b]) + levelDb * 0.35f)) + 10.0f;
        const bool moved = std::abs(gains[(size_t)b]) > 0.05f;
        for (float side : { -1.0f, 1.0f })
        {
            const juce::Point<float> p { c.x + side * rad * std::sin(fromTop), c.y - rad * std::cos(fromTop) };
            g.setColour(bandColour(b).withAlpha((moved ? 1.0f : 0.45f) * alpha));
            g.fillEllipse(juce::Rectangle<float>(moved ? 7.0f : 5.0f, moved ? 7.0f : 5.0f).withCentre(p));
        }
    }

    if (!on)
    {
        g.setColour(ivory.withAlpha(0.7f));
        g.setFont(font(14.0f, true, 0.3f));
        g.drawText("BYPASSED", juce::Rectangle<float>(c.x - 80.0f, c.y - 10.0f, 160.0f, 20.0f), juce::Justification::centred);
    }
}

// ===========================================================================
View::View(juce::AudioProcessorValueTreeState& s, SpectrumTap* tap) : state(s), display(s, tap)
{
    addAndMakeVisible(display);
    for (int b = 0; b < numBands; ++b)
        faders.push_back(std::make_unique<Fader>(s, bandID(b), bandName(b), bandColour(b)));
    faders.push_back(std::make_unique<Fader>(s, levelID(), "LEVEL", ivory));
    for (auto& f : faders)
        addAndMakeVisible(*f);
    addAndMakeVisible(flat);
    flat.setTooltip("Set every band back to 0 dB");
    flat.onClick = [this]
    {
        for (int b = 0; b < numBands; ++b)
            if (auto* p = state.getParameter(bandID(b)))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost(p->getDefaultValue());
                p->endChangeGesture();
            }
    };
}

void View::applyTheme()
{
    for (int b = 0; b < numBands; ++b)
        faders[(size_t)b]->setAccent(bandColour(b));
    faders.back()->setAccent(ivory);
    flat.setColour(juce::TextButton::textColourOffId, muted);
    repaint();
}

std::vector<std::pair<juce::Component*, juce::String>> View::learnables()
{
    std::vector<std::pair<juce::Component*, juce::String>> all;
    for (int b = 0; b < numBands; ++b)
        all.push_back({ faders[(size_t)b].get(), bandID(b) });
    all.push_back({ faders.back().get(), levelID() });
    return all;
}

void View::resized()
{
    const auto r = getLocalBounds();
    const int faderH = juce::jmin(230, r.getHeight() * 2 / 5);
    display.setBounds(r.withTrimmedBottom(faderH + 10));

    // Faders in a gentle arc under the orb, the level fader set apart on the right.
    const int fw = juce::jmin(76, r.getWidth() / 11);
    const int gap = fw / 3;
    const int total = fw * 8 + gap;
    const int x0 = r.getCentreX() - total / 2;
    for (int k = 0; k < 8; ++k)
    {
        const float d = ((float)k - 3.0f) / 3.0f;
        const int lift = k < 7 ? juce::roundToInt(18.0f * d * d) : 0;
        faders[(size_t)k]->setBounds(x0 + k * fw + (k == 7 ? gap : 0), r.getBottom() - faderH - lift + 18, fw, faderH - 18);
    }
    flat.setBounds(x0 + total - fw, r.getBottom() - faderH - 22, fw, 26);
}

void View::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    // A faint line separating the bands from the level fader.
    const int fw = juce::jmin(76, getWidth() / 11);
    const auto& lvl = *faders.back();
    g.setColour(dim.withAlpha(0.6f));
    g.drawVerticalLine(lvl.getX() - fw / 6, (float)lvl.getY() + 10.0f, (float)lvl.getBottom() - 10.0f);
}
} // namespace mage::orb
