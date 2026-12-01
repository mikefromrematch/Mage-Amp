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
    setTooltip("Drag the mic: up and down moves it from the dust cap to the cone edge, left and right "
               "moves it closer or further back. Double-click to return it to the reference spot. "
               "This shapes the tone like moving a mic; it isn't a recording of each position.");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> MicPad::field() const
{
    auto r = getLocalBounds().toFloat();
    return { r.getX() + 112.0f, r.getY() + 38.0f, r.getWidth() - 112.0f - 26.0f, r.getHeight() - 38.0f - 40.0f };
}

juce::Point<float> MicPad::micPoint() const
{
    const auto f = field();
    return { f.getX() + micDist * f.getWidth(), f.getBottom() - micX * f.getHeight() };
}

void MicPad::moveTo(juce::Point<float> pos)
{
    const auto f = field();
    setParam(distParam, juce::jlimit(0.0f, 1.0f, (pos.x - f.getX()) / f.getWidth()));
    setParam(xParam, juce::jlimit(0.0f, 1.0f, (f.getBottom() - pos.y) / f.getHeight()));
}

void MicPad::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    dragging = true;
    xParam->beginChangeGesture();
    distParam->beginChangeGesture();
    moveTo(e.position);
}

void MicPad::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging)
        moveTo(e.position);
}

void MicPad::mouseUp(const juce::MouseEvent&)
{
    if (!dragging)
        return;
    dragging = false;
    xParam->endChangeGesture();
    distParam->endChangeGesture();
    repaint();
}

void MicPad::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    for (auto* p : { xParam, distParam })
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->getDefaultValue());
        p->endChangeGesture();
    }
}

void MicPad::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& T = currentTheme();
    const auto r = getLocalBounds().toFloat();
    const auto f = field();

    g.setColour(T.screen);
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(accent.withAlpha(0.3f));
    g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.2f);

    // Distance grid.
    g.setFont(font(10.0f, true, 0.12f));
    for (float inches : distanceMarks)
    {
        const float x = f.getX() + distFromInches(inches) * f.getWidth();
        g.setColour(dim.withAlpha(0.6f));
        g.drawVerticalLine(juce::roundToInt(x), f.getY(), f.getBottom());
        g.setColour(muted.withAlpha(0.8f));
        g.drawText(juce::String((int)inches) + " IN", juce::Rectangle<float>(x - 24.0f, f.getBottom() + 8.0f, 48.0f, 14.0f),
                   juce::Justification::centred);
    }
    // Cap-to-edge guides.
    for (float xv : { 0.15f, 0.45f, 0.75f })
    {
        const float y = f.getBottom() - xv * f.getHeight();
        g.setColour(dim.withAlpha(0.35f));
        g.drawHorizontalLine(juce::roundToInt(y), f.getX(), f.getRight());
    }

    // The speaker, in cross-section: centre line along the bottom, cone edge at the top.
    const float grilleX = f.getX() - 6.0f;
    const float top = f.getY() - 6.0f, axis = f.getBottom();
    {
        // Magnet and basket.
        g.setColour(T.metal.brighter(0.25f));
        g.fillRoundedRectangle(r.getX() + 12.0f, axis - 46.0f, 26.0f, 46.0f, 3.0f);
        g.setColour(T.metal.brighter(0.5f));
        g.drawRoundedRectangle(r.getX() + 12.0f, axis - 46.0f, 26.0f, 46.0f, 3.0f, 1.0f);

        // Cone: from the voice coil out to the surround.
        juce::Path cone;
        cone.startNewSubPath(r.getX() + 44.0f, axis - 30.0f);
        cone.quadraticTo(grilleX - 46.0f, top + (axis - top) * 0.45f, grilleX - 12.0f, top + 4.0f);
        juce::Path coneFill(cone);
        coneFill.lineTo(r.getX() + 44.0f, top + 4.0f);
        coneFill.closeSubPath();
        g.setColour(accent.withAlpha(0.06f));
        g.fillPath(coneFill);
        g.setColour(ivory.withAlpha(0.7f));
        g.strokePath(cone, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // Surround roll.
        g.drawEllipse(grilleX - 16.0f, top - 2.0f, 9.0f, 9.0f, 1.6f);
        // Dust cap: a dome on the centre line.
        juce::Path cap;
        cap.startNewSubPath(r.getX() + 44.0f, axis - 30.0f);
        cap.quadraticTo(r.getX() + 76.0f, axis - 24.0f, r.getX() + 78.0f, axis);
        g.strokePath(cap, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Grille.
        juce::Path grille;
        grille.startNewSubPath(grilleX, top - 6.0f);
        grille.lineTo(grilleX, axis);
        const float dashes[] = { 3.0f, 4.0f };
        juce::PathStrokeType(1.2f).createDashedStroke(grille, grille, dashes, 2);
        g.setColour(muted.withAlpha(0.6f));
        g.fillPath(grille);

        g.setColour(muted);
        g.setFont(font(9.5f, true, 0.2f));
        g.drawText("CAP", juce::Rectangle<float>(r.getX() + 6.0f, axis + 6.0f, 90.0f, 14.0f), juce::Justification::centred);
        g.drawText("EDGE", juce::Rectangle<float>(grilleX - 60.0f, r.getY() + 10.0f, 56.0f, 14.0f), juce::Justification::centredRight);
    }

    // Reference spot (where the tone model is flat).
    {
        const juce::Point<float> ref { f.getX() + mage::cab::refMicDist * f.getWidth(),
                                       f.getBottom() - mage::cab::refMicX * f.getHeight() };
        g.setColour(muted.withAlpha(0.5f));
        g.drawEllipse(juce::Rectangle<float>(12.0f, 12.0f).withCentre(ref), 1.0f);
    }

    // The mic, pointing at the speaker, with a beam to where it's aimed.
    const auto mic = micPoint();
    {
        juce::Path beam;
        beam.startNewSubPath(mic);
        beam.lineTo(grilleX, mic.y);
        const float dashes[] = { 2.0f, 5.0f };
        juce::PathStrokeType(1.2f).createDashedStroke(beam, beam, dashes, 2);
        g.setColour(accent.withAlpha(0.6f));
        g.fillPath(beam);

        g.setColour(accent.withAlpha(dragging ? 0.35f : 0.2f));
        g.fillEllipse(juce::Rectangle<float>(34.0f, 34.0f).withCentre(mic));
        const juce::Rectangle<float> body(mic.x + 2.0f, mic.y - 6.0f, 58.0f, 12.0f);
        g.setColour(T.metal.brighter(0.6f));
        g.fillRoundedRectangle(body, 5.0f);
        g.setColour(accent.withAlpha(0.8f));
        g.drawRoundedRectangle(body, 5.0f, 1.0f);
        g.setColour(ivory);
        g.fillEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre(mic));
        g.setColour(accent);
        g.drawEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre(mic), 2.0f);
    }

    // Readout.
    g.setColour(ivory.withAlpha(0.9f));
    g.setFont(font(13.0f, true, 0.1f));
    g.drawText(mage::cab::micPlaceName(micX).toUpperCase() + "   " + juce::String(mage::cab::micInches(micDist), 1) + " IN",
               juce::Rectangle<float>(r.getRight() - 230.0f, r.getY() + 10.0f, 216.0f, 18.0f),
               juce::Justification::centredRight);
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
