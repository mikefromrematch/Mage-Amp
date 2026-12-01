#include "CabRoomView.h"

using namespace mage::ui;
using namespace mage::ui::colours;

namespace
{
    // Distance marks on the pad, in inches from the grille.
    constexpr float distanceMarks[] = { 1.0f, 3.0f, 6.0f, 12.0f };
    float distFromInches(float inches) { return (inches - 0.25f) / 11.75f; }

    void setParam(juce::RangedAudioParameter* p, float value)
    {
        if (p != nullptr)
            p->setValueNotifyingHost(p->convertTo0to1(value));
    }

    juce::String slotLetter(int slot) { return juce::String::charToString((juce::juce_wchar)('A' + slot)); }
}

// ===========================================================================
MicPad::MicPad(juce::AudioProcessorValueTreeState& state, int slot, juce::Colour a)
    : accent(a)
{
    xParam = state.getParameter(mage::cab::paramID(slot, "MicX"));
    distParam = state.getParameter(mage::cab::paramID(slot, "MicDist"));
    jassert(xParam != nullptr && distParam != nullptr);
    xAttach = std::make_unique<juce::ParameterAttachment>(*xParam, [this](float v) { micX = v; repaint(); }, nullptr);
    distAttach = std::make_unique<juce::ParameterAttachment>(*distParam, [this](float v) { micDist = v; repaint(); }, nullptr);
    xAttach->sendInitialUpdate();
    distAttach->sendInitialUpdate();
    setTooltip("Drag the mic across the speaker (cap in the middle, cone edge outside) and back along the strip "
               "below (up to a foot away). Double-click either to return it to the reference spot. "
               "This shapes the tone like moving a mic; it isn't a recording of each position.");
}

juce::Rectangle<float> MicPad::faceArea() const
{
    return getLocalBounds().toFloat().withHeight(juce::jmax(120.0f, (float)getHeight() - 92.0f));
}

juce::Rectangle<float> MicPad::stripArea() const
{
    const auto top = faceArea();
    return getLocalBounds().toFloat().withTrimmedTop(top.getHeight() + 10.0f);
}

float MicPad::speakerRadius() const
{
    const auto f = faceArea();
    return juce::jmin((f.getWidth() - 48.0f) * 0.22f, (f.getHeight() - 42.0f) * 0.5f);
}

juce::Point<float> MicPad::speakerCentre() const
{
    const auto f = faceArea();
    const float gx = f.getX() + 24.0f, gw = f.getWidth() - 48.0f;
    return { gx + gw * 0.27f, f.getY() + 28.0f + speakerRadius() };
}

juce::Rectangle<float> MicPad::track() const
{
    const auto r = stripArea();
    return { r.getX() + 64.0f, r.getCentreY() - 6.0f, r.getWidth() - 64.0f - 92.0f, 12.0f };
}

MicPad::Zone MicPad::zoneAt(juce::Point<float> p) const
{
    if (stripArea().contains(p))
        return Zone::strip;
    if (faceArea().contains(p) && p.getDistanceFrom(speakerCentre()) <= speakerRadius() + 14.0f)
        return Zone::face;
    return Zone::none;
}

void MicPad::moveTo(Zone zone, juce::Point<float> p)
{
    if (zone == Zone::face)
    {
        const auto v = p - speakerCentre();
        const float len = std::hypot(v.x, v.y);
        if (len > 3.0f)
            angle = std::atan2(v.y, v.x);
        setParam(xParam, juce::jlimit(0.0f, 1.0f, len / micTravel()));
        repaint();
    }
    else if (zone == Zone::strip)
    {
        const auto t = track();
        setParam(distParam, juce::jlimit(0.0f, 1.0f, (p.x - t.getX()) / t.getWidth()));
    }
}

void MicPad::mouseMove(const juce::MouseEvent& e)
{
    setMouseCursor(zoneAt(e.position) == Zone::none ? juce::MouseCursor::NormalCursor
                                                    : juce::MouseCursor::PointingHandCursor);
}

void MicPad::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    dragging = zoneAt(e.position);
    if (dragging == Zone::none)
        return;
    (dragging == Zone::face ? xParam : distParam)->beginChangeGesture();
    moveTo(dragging, e.position);
}

void MicPad::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging != Zone::none)
        moveTo(dragging, e.position);
}

void MicPad::mouseUp(const juce::MouseEvent&)
{
    if (dragging == Zone::none)
        return;
    (dragging == Zone::face ? xParam : distParam)->endChangeGesture();
    dragging = Zone::none;
    repaint();
}

void MicPad::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto zone = zoneAt(e.position);
    if (zone == Zone::none)
        return;
    auto* p = zone == Zone::face ? xParam : distParam;
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->getDefaultValue());
    p->endChangeGesture();
}

void MicPad::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    paintFace(g);
    paintStrip(g);
}

void MicPad::paintFace(juce::Graphics& g)
{
    const auto& T = currentTheme();
    const auto f = faceArea();
    juce::Graphics::ScopedSaveState save(g);
    juce::Path clip;
    clip.addRoundedRectangle(f, 10.0f);
    g.reduceClipRegion(clip);

    // The cab: tolex, piping in the slot's colour, grille cloth. It runs off the bottom
    // of the view, as if we're looking at the top half of a 4x12.
    const auto tolex = f.withHeight(f.getHeight() + 80.0f);
    g.setColour(T.metal.darker(0.35f));
    g.fillRect(tolex);
    g.setColour(accent.withAlpha(0.85f));
    g.drawRoundedRectangle(tolex.reduced(8.0f), 6.0f, 2.2f);
    const auto grille = tolex.reduced(20.0f);
    g.setColour(T.face);
    g.fillRoundedRectangle(grille, 4.0f);
    {
        // Diagonal weave.
        juce::Graphics::ScopedSaveState s2(g);
        g.reduceClipRegion(grille.toNearestInt());
        g.setColour(ivory.withAlpha(0.035f));
        for (float x = grille.getX() - grille.getHeight(); x < grille.getRight(); x += 6.0f)
            g.drawLine(x, grille.getBottom(), x + grille.getHeight(), grille.getY(), 1.4f);

        // Woven into the cloth: runes on the Arcane channel, little flowers on Fae.
        const auto deco = (T.fae ? pink : violet).withAlpha(0.22f);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 9; ++col)
            {
                const float x = grille.getX() + 18.0f + (float)col * (grille.getWidth() - 36.0f) / 8.0f
                              + (row % 2 == 0 ? 0.0f : (grille.getWidth() - 36.0f) / 16.0f);
                const float y = grille.getY() + 16.0f + (float)row * 84.0f;
                if (T.fae)
                {
                    g.setColour(deco);
                    for (int k = 0; k < 5; ++k)
                    {
                        const float a = (float)k * juce::MathConstants<float>::twoPi / 5.0f;
                        g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre({ x + 4.0f * std::cos(a), y + 4.0f * std::sin(a) }));
                    }
                }
                else
                {
                    static constexpr Rune runes[] = { Rune::gain, Rune::delay, Rune::reverb, Rune::spell,
                                                      Rune::shimmer, Rune::drive, Rune::octave, Rune::freeze };
                    drawSectionRune(g, runes[(row * 9 + col) % 8], juce::Rectangle<float>(16.0f, 16.0f).withCentre({ x, y }),
                                    1.0f, deco);
                }
            }
    }

    const auto c = speakerCentre();
    const float R = speakerRadius();

    // The other speaker, behind the cloth.
    {
        const juce::Point<float> other { faceArea().getRight() - (c.x - faceArea().getX()), c.y };
        g.setColour(T.bg.withAlpha(0.35f));
        g.fillEllipse(juce::Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(other));
        g.setColour(ivory.withAlpha(0.08f));
        g.drawEllipse(juce::Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(other), 1.2f);
        g.drawEllipse(juce::Rectangle<float>(R * 0.64f, R * 0.64f).withCentre(other), 1.0f);
    }

    // The uncovered speaker: cut-out rim, cone, rings, dust cap, surround.
    g.setColour(T.bg);
    g.fillEllipse(juce::Rectangle<float>(R * 2.0f + 18.0f, R * 2.0f + 18.0f).withCentre(c));
    g.setColour(accent.withAlpha(0.55f));
    g.drawEllipse(juce::Rectangle<float>(R * 2.0f + 18.0f, R * 2.0f + 18.0f).withCentre(c), 2.0f);
    juce::ColourGradient cone(T.metal.brighter(0.15f), c.x, c.y, T.metal.darker(0.6f), c.x + R, c.y, true);
    g.setGradientFill(cone);
    g.fillEllipse(juce::Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c));
    g.setColour(ivory.withAlpha(0.07f));
    for (float k : { 0.78f, 0.56f })
        g.drawEllipse(juce::Rectangle<float>(R * 2.0f * k, R * 2.0f * k).withCentre(c), 1.0f);
    juce::ColourGradient dome(T.metal.brighter(0.7f), c.x - R * 0.12f, c.y - R * 0.12f, T.metal, c.x + R * 0.3f, c.y + R * 0.3f, true);
    g.setGradientFill(dome);
    g.fillEllipse(juce::Rectangle<float>(R * 0.64f, R * 0.64f).withCentre(c));
    g.setColour(T.bg.withAlpha(0.9f));
    g.drawEllipse(juce::Rectangle<float>(R * 2.0f - 4.0f, R * 2.0f - 4.0f).withCentre(c), 6.0f);

    // Reference spot: the ring where the tone model is flat.
    {
        juce::Path ring;
        const float rr = mage::cab::refMicX * micTravel();
        ring.addEllipse(juce::Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
        const float dashes[] = { 3.0f, 4.0f };
        juce::PathStrokeType(1.0f).createDashedStroke(ring, ring, dashes, 2);
        g.setColour(muted.withAlpha(0.55f));
        g.fillPath(ring);
    }

    // The mic, head-on: smaller and with a softer shadow the further back it is.
    const float scale = 1.0f - 0.45f * micDist;
    const auto mic = c + juce::Point<float>(std::cos(angle), std::sin(angle)) * (micX * micTravel());
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawLine(mic.x, mic.y, mic.x + 70.0f, mic.y + 170.0f, 3.5f);
    g.setColour(juce::Colours::black.withAlpha(0.5f - 0.35f * micDist));
    g.fillEllipse(juce::Rectangle<float>(38.0f * scale, 38.0f * scale).withCentre(mic + juce::Point<float>(4.0f + 10.0f * micDist, 5.0f + 12.0f * micDist)));
    if (dragging == Zone::face)
    {
        g.setColour(accent.withAlpha(0.25f));
        g.fillEllipse(juce::Rectangle<float>(50.0f * scale, 50.0f * scale).withCentre(mic));
    }
    const auto head = juce::Rectangle<float>(34.0f * scale, 34.0f * scale).withCentre(mic);
    g.setColour(ivory.withAlpha(0.92f));
    g.fillEllipse(head);
    g.setColour(accent);
    g.drawEllipse(head, 2.5f);
    g.setColour(T.metal);
    g.drawEllipse(head.reduced(8.0f * scale), 1.0f);

    // Readout plate.
    const juce::Rectangle<float> plate(f.getRight() - 32.0f - 170.0f, f.getY() + 28.0f, 170.0f, 20.0f);
    g.setColour(T.bg.withAlpha(0.9f));
    g.fillRoundedRectangle(plate, 5.0f);
    g.setColour(accent.withAlpha(0.45f));
    g.drawRoundedRectangle(plate, 5.0f, 1.0f);
    g.setColour(ivory);
    g.setFont(font(11.5f, true, 0.1f));
    g.drawText(mage::cab::micPlaceName(micX).toUpperCase() + "   " + juce::String(mage::cab::micInches(micDist), 1) + " IN",
               plate, juce::Justification::centred);
}

void MicPad::paintStrip(juce::Graphics& g)
{
    const auto& T = currentTheme();
    const auto r = stripArea();
    const auto t = track();

    g.setColour(T.screen);
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(accent.withAlpha(0.3f));
    g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

    // Side view of the cab's front edge and the grille.
    const float gx = t.getX();
    g.setColour(T.metal.darker(0.35f));
    g.fillRoundedRectangle(r.getX() + 14.0f, r.getY() + 12.0f, gx - r.getX() - 22.0f, r.getHeight() - 24.0f, 3.0f);
    g.setColour(accent.withAlpha(0.7f));
    g.drawRoundedRectangle(r.getX() + 14.0f, r.getY() + 12.0f, gx - r.getX() - 22.0f, r.getHeight() - 24.0f, 3.0f, 1.2f);
    {
        juce::Path grille;
        grille.startNewSubPath(gx, r.getY() + 10.0f);
        grille.lineTo(gx, r.getBottom() - 10.0f);
        const float dashes[] = { 3.0f, 4.0f };
        juce::PathStrokeType(1.2f).createDashedStroke(grille, grille, dashes, 2);
        g.setColour(muted.withAlpha(0.7f));
        g.fillPath(grille);
    }

    g.setFont(font(10.0f, true, 0.12f));
    for (float inches : distanceMarks)
    {
        const float x = t.getX() + distFromInches(inches) * t.getWidth();
        g.setColour(dim.withAlpha(0.7f));
        g.drawVerticalLine(juce::roundToInt(x), r.getY() + 12.0f, r.getBottom() - 22.0f);
        g.setColour(muted.withAlpha(0.85f));
        g.drawText(juce::String((int)inches) + " IN", juce::Rectangle<float>(x - 24.0f, r.getBottom() - 20.0f, 48.0f, 14.0f),
                   juce::Justification::centred);
    }
    g.setColour(muted);
    g.drawText("DISTANCE", juce::Rectangle<float>(r.getRight() - 86.0f, r.getY() + 8.0f, 76.0f, 14.0f), juce::Justification::centredRight);

    // The mic from the side, pointing at the grille.
    const float hx = t.getX() + micDist * t.getWidth(), cy = t.getCentreY() - 4.0f;
    {
        juce::Path beam;
        beam.startNewSubPath(gx, cy);
        beam.lineTo(hx, cy);
        const float dashes[] = { 2.0f, 5.0f };
        juce::PathStrokeType(1.2f).createDashedStroke(beam, beam, dashes, 2);
        g.setColour(accent.withAlpha(0.6f));
        g.fillPath(beam);
    }
    if (dragging == Zone::strip)
    {
        g.setColour(accent.withAlpha(0.25f));
        g.fillEllipse(juce::Rectangle<float>(30.0f, 30.0f).withCentre({ hx, cy }));
    }
    const juce::Rectangle<float> body(hx + 2.0f, cy - 6.0f, 62.0f, 12.0f);
    g.setColour(T.metal.brighter(0.6f));
    g.fillRoundedRectangle(body, 5.0f);
    g.setColour(accent.withAlpha(0.8f));
    g.drawRoundedRectangle(body, 5.0f, 1.0f);
    g.setColour(ivory);
    g.fillEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre({ hx, cy }));
    g.setColour(accent);
    g.drawEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre({ hx, cy }), 2.0f);
}

// ===========================================================================
CabSlotView::CabSlotView(MageAudioProcessor& p, int s, juce::Colour a)
    : processor(p), slot(s), accent(a),
      on(p.state, mage::cab::paramID(s, "On"), "ON", a),
      pad(p.state, s, a),
      level(p.state, mage::cab::paramID(s, "Level"), "LEVEL", a),
      pan(p.state, mage::cab::paramID(s, "Pan"), "PAN", a),
      delay(p.state, mage::cab::paramID(s, "Delay"), "DELAY", a),
      invert(p.state, mage::cab::paramID(s, "Invert"), "INVERT", a)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &on, &solo, &load, &builtIn, &prevIR, &nextIR, &pad, &level, &pan, &delay, &invert })
        addAndMakeVisible(c);

    on.setTooltip("Switch cab " + slotLetter(slot) + " on or off");
    solo.setTooltip("Hear only this cab while you set it up (not saved)");
    solo.onClick = [this] { processor.setCabSolo(slot, !processor.isCabSoloed(slot)); refresh(); };
    load.setTooltip("Load an impulse response (.wav / .aiff) into cab " + slotLetter(slot));
    load.onClick = [this] { chooseIR(); };
    builtIn.setTooltip("Use MAGE's built-in cabinet voicing in this slot");
    builtIn.onClick = [this] { processor.useBuiltInCab(slot); refresh(); };
    prevIR.onClick = [this] { processor.stepCabIR(slot, -1); refresh(); };
    nextIR.onClick = [this] { processor.stepCabIR(slot, 1); refresh(); };
    invert.setTooltip("Flip this cab's polarity. Try it when a blend sounds thin or hollow.");
    delay.getSlider().setTooltip("Delays this cab by up to 2 ms to line its phase up with the others "
                                 "(AUTO-ALIGN sets it for you)");
    refresh();
}

std::vector<std::pair<juce::Component*, juce::String>> CabSlotView::learnables()
{
    return { { &on, mage::cab::paramID(slot, "On") }, { &level, mage::cab::paramID(slot, "Level") },
             { &pan, mage::cab::paramID(slot, "Pan") }, { &delay, mage::cab::paramID(slot, "Delay") },
             { &invert, mage::cab::paramID(slot, "Invert") } };
}

void CabSlotView::chooseIR()
{
    auto start = processor.getCabIRFile(slot);
    if (start == juce::File() || !start.getParentDirectory().isDirectory())
        start = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    chooser = std::make_unique<juce::FileChooser>("Choose an impulse response for cab " + slotLetter(slot), start,
                                                  "*.wav;*.aif;*.aiff");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<CabSlotView>(this)](const juce::FileChooser& fc)
        {
            if (safe == nullptr)
                return;
            const auto file = fc.getResult();
            if (file.existsAsFile() && !safe->processor.loadCabIR(safe->slot, file))
                juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
                    "Unsupported impulse response", "Please choose a WAV or AIFF file."), nullptr);
            safe->refresh();
        });
}

void CabSlotView::refresh()
{
    const int version = processor.cabSourceVersion.load();
    const bool soloed = processor.isCabSoloed(slot);
    if (version == shownVersion && soloed == shownSolo)
        return;
    shownVersion = version;
    shownSolo = soloed;
    irName = processor.getCabIRName(slot);
    usesIR = processor.cabUsesIR(slot);
    missing = processor.isCabIRMissing(slot);
    builtIn.setEnabled(usesIR || missing);
    prevIR.setEnabled(usesIR || missing);
    nextIR.setEnabled(usesIR || missing);
    solo.setButtonText(soloed ? "SOLOED" : "SOLO");
    solo.setColour(juce::TextButton::textColourOffId, soloed ? accent : muted);
    load.setColour(juce::TextButton::textColourOffId, accent);
    builtIn.setColour(juce::TextButton::textColourOffId, muted);
    repaint();
}

void CabSlotView::setAccent(juce::Colour a)
{
    accent = a;
    for (auto* k : { &level, &pan, &delay }) k->setAccent(a);
    on.setAccent(a);
    invert.setAccent(a);
    pad.setAccent(a);
    shownVersion = -1;   // recolours the buttons
    refresh();
}

juce::Rectangle<float> CabSlotView::screenArea() const
{
    return { 16.0f, 62.0f, (float)getWidth() - 32.0f, 64.0f };
}

void CabSlotView::resized()
{
    const auto i = [](float x, float y, float w, float h) { return juce::Rectangle<float>(x, y, w, h).toNearestInt(); };
    const float w = (float)getWidth();
    on.setBounds(i(w - 220.0f, 18.0f, 80.0f, 30.0f));
    solo.setBounds(i(w - 126.0f, 18.0f, 104.0f, 30.0f));
    const auto screen = screenArea();
    prevIR.setBounds(i(screen.getX() + 6.0f, screen.getCentreY() - 16.0f, 32.0f, 32.0f));
    nextIR.setBounds(i(screen.getRight() - 38.0f, screen.getCentreY() - 16.0f, 32.0f, 32.0f));
    const float half = (w - 32.0f - 10.0f) * 0.5f;
    load.setBounds(i(16.0f, 136.0f, half, 32.0f));
    builtIn.setBounds(i(26.0f + half, 136.0f, half, 32.0f));
    pad.setBounds(i(16.0f, 182.0f, w - 32.0f, 318.0f));
    const float kw = 104.0f;
    level.setBounds(i(16.0f, 516.0f, kw, 120.0f));
    pan.setBounds(i(16.0f + kw, 516.0f, kw, 120.0f));
    delay.setBounds(i(16.0f + kw * 2.0f, 516.0f, kw, 120.0f));
    invert.setBounds(i(w - 140.0f, 556.0f, 120.0f, 32.0f));
}

void CabSlotView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& T = currentTheme();
    const auto r = getLocalBounds().toFloat();
    drawPanel(g, r, accent, 15.0f);

    g.setColour(accent);
    g.setFont(font(30.0f, true));
    g.drawText(slotLetter(slot), juce::Rectangle<float>(22.0f, 12.0f, 34.0f, 40.0f), juce::Justification::centredLeft);
    g.setColour(ivory);
    g.setFont(font(15.0f, true, 0.18f));
    g.drawText("CAB " + slotLetter(slot), juce::Rectangle<float>(58.0f, 22.0f, 120.0f, 20.0f), juce::Justification::centredLeft);

    const auto screen = screenArea();
    g.setColour(T.screen);
    g.fillRoundedRectangle(screen, 7.0f);
    g.setColour(accent.withAlpha(0.35f));
    g.drawRoundedRectangle(screen, 7.0f, 1.2f);
    const auto text = screen.reduced(44.0f, 4.0f);
    g.setFont(font(9.5f, true, 0.2f));
    g.setColour(missing ? pink : muted);
    g.drawText(missing ? "IR FILE NOT FOUND  -  PLAYING BUILT-IN" : usesIR ? "IMPULSE RESPONSE" : "CABINET",
               text.withHeight(22.0f), juce::Justification::centred);
    g.setColour(usesIR ? accent.brighter(0.2f) : ivory.withAlpha(missing ? 0.5f : 0.85f));
    g.setFont(font(14.0f, true));
    g.drawFittedText(usesIR || missing ? irName : juce::String("BUILT-IN 4x12"),
                     text.withTrimmedTop(20.0f).toNearestInt(), juce::Justification::centred, 2);

    g.setColour(muted);
    g.setFont(font(10.0f, true, 0.2f));
    g.drawText("POLARITY", juce::Rectangle<float>(r.getRight() - 140.0f, 532.0f, 120.0f, 16.0f), juce::Justification::centred);
}

// ===========================================================================
CabRoomView::CabRoomView(MageAudioProcessor& p) : processor(p)
{
    const juce::Colour accents[] = { cyan, pink, violet };
    for (int s = 0; s < mage::cab::numSlots; ++s)
    {
        slots[(size_t)s] = std::make_unique<CabSlotView>(p, s, accents[s]);
        addAndMakeVisible(*slots[(size_t)s]);
    }
    addAndMakeVisible(back);
    addAndMakeVisible(align);
    back.setTooltip("Close the Cab Room");
    back.onClick = [this] { if (onClose) onClose(); };
    align.setTooltip("Line up the cabs that are on: sets each one's DELAY and POLARITY so they add up "
                     "instead of cancelling (you can undo it)");
    align.onClick = [this]
    {
        if (!processor.autoAlignCab())
            juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::InfoIcon,
                "Auto-align", "Switch on at least two cabs to line them up."), nullptr);
    };
}

std::vector<std::pair<juce::Component*, juce::String>> CabRoomView::learnables()
{
    std::vector<std::pair<juce::Component*, juce::String>> all;
    for (auto& s : slots)
        for (auto& l : s->learnables())
            all.push_back(l);
    return all;
}

void CabRoomView::applyTheme()
{
    const juce::Colour accents[] = { cyan, pink, violet };
    for (int s = 0; s < mage::cab::numSlots; ++s)
        slots[(size_t)s]->setAccent(accents[s]);
    back.setColour(juce::TextButton::textColourOffId, ivory);
    align.setColour(juce::TextButton::textColourOffId, cyan);
    repaint();
}

void CabRoomView::refresh()
{
    for (auto& s : slots)
        s->refresh();
}

void CabRoomView::resized()
{
    back.setBounds(24, 18, 170, 36);
    align.setBounds(getWidth() - 24 - 170, 18, 170, 36);
    const int gap = 20, w = (getWidth() - 48 - gap * 2) / 3;
    for (int s = 0; s < mage::cab::numSlots; ++s)
        slots[(size_t)s]->setBounds(24 + s * (w + gap), 74, w, 656);
}

void CabRoomView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat();
    g.fillAll(bg);
    juce::ColourGradient aura(cyan.withAlpha(0.10f), 0.0f, 0.0f, pink.withAlpha(0.09f), r.getWidth(), r.getHeight(), false);
    g.setGradientFill(aura);
    g.fillRect(r);

    drawRuneTitle(g, Rune::cabinet, "CAB ROOM", { 0.0f, 16.0f, r.getWidth(), 40.0f }, font(24.0f, true, 0.2f), ivory, 30.0f);
    g.setColour(muted);
    g.setFont(font(11.0f, true, 0.12f));
    g.drawText("Blend up to three cabs. The mic pads shape each cab's tone like moving a mic. For true positions, "
               "load IRs recorded at each spot and step through them with the arrows.",
               juce::Rectangle<float>(40.0f, r.getBottom() - 42.0f, r.getWidth() - 80.0f, 20.0f), juce::Justification::centred);
}
