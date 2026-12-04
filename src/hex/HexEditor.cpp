#include "hex/HexEditor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace mage::ui;
using namespace mage::ui::colours;
using namespace mage::hex;

namespace hexui
{
const std::array<LaneLook, numLanes> looks { {
    { "CHOP", "Cuts the volume. A tall step is loud, an empty one is silent.", "HOLD", "How long each step stays open. Turn it all the way up and steps run into each other.", 0xff59ddff },
    { "MAW", "A growling filter. A tall step opens its mouth, a low one shuts it.", "BITE", "How much the filter rings and snarls", 0xffb06bff },
    { "RUST", "Distortion that folds over on itself. Tall steps tear.", "BRIGHT", "How much of the top end gets through", 0xffff7a4d },
    { "METAL", "A ring modulator. Tall steps clang.", "PITCH", "How high it clangs", 0xff458bff },
    { "SHATTER", "Crushes the sound into fewer, bigger pieces.", "GRIT", "How big the pieces get", 0xffff70d5 },
    { "ECHO", "Throws single steps into an echo. The rest stays dry.", "REPEATS", "How many times it comes back", 0xffffb03a },
} };

namespace
{
    // Where the hexagon is in its painting, as parts of the width and height (assets/brand/brush_symbols.py).
    constexpr float frameX = 0.48704f, frameY = 0.47518f, frameR = 0.38610f;

    // The rings move all the time, so whatever stays the same is drawn once, at the screen's own resolution, and kept.
    template <typename Paint>
    void drawCached(juce::Graphics& g, juce::Image& cache, juce::Rectangle<int> area, Paint&& paint)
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

    bool same(const Settings& a, const Settings& b)
    {
        for (size_t k = 0; k < numLanes; ++k)
            if (a.lanes[k].on != b.lanes[k].on || a.lanes[k].length != b.lanes[k].length || a.lanes[k].speed != b.lanes[k].speed || a.lanes[k].steps != b.lanes[k].steps)
                return false;
        return a.lock == b.lock;
    }
}

int Moment::step(int lane) const
{
    const auto& l = settings.lanes[(size_t)lane];
    return running && l.on ? stepAt(l, beat).step : -1;
}

double Moment::round(int lane) const
{
    const auto& l = settings.lanes[(size_t)lane];
    const auto at = stepAt(l, beat);
    return (at.step + at.through) / l.length;
}

// ---------------------------------------------------------------------------
juce::Point<float> RingsView::centre() const { return { (float)getWidth() * frameX, (float)getHeight() * frameY }; }
float RingsView::radius() const { return (float)getWidth() * frameR; }
float RingsView::ringRadius(int lane) const { return radius() * (0.845f - 0.118f * (float)lane); }
float RingsView::thickness(float v) const { return 2.0f + v * radius() * 0.066f; }

juce::Point<float> RingsView::onRing(int lane, double round) const
{
    const double u = wrap(round, 1.0) * 6.0, side = std::floor(u);
    const float r = ringRadius(lane), f = (float)(u - side);
    const auto corner = [&](double k) { const auto a = (float)(k * pi / 3.0); return centre() + juce::Point<float>(std::sin(a), -std::cos(a)) * r; };
    return corner(side) + (corner(side + 1.0) - corner(side)) * f;
}

juce::Path RingsView::segment(int lane, int step) const
{
    const int n = shown.settings.lanes[(size_t)lane].length;
    const double gap = 0.0035 * 6.0 / (6.0 - lane * 0.6), from = (double)step / n + gap, to = (step + 1.0) / n - gap;
    juce::Path p;
    p.startNewSubPath(onRing(lane, from));
    for (int k = 1; k < 6; ++k)
        if (k / 6.0 > from && k / 6.0 < to) p.lineTo(onRing(lane, k / 6.0));
    p.lineTo(onRing(lane, to - 1.0e-9));
    return p;
}

void RingsView::update(const Moment& m, bool changed)
{
    const auto before = shown;
    shown = m;
    const bool locked = m.running && before.running && m.lockLength > 0.0 && m.beat < 1.0 && before.beat > m.lockLength - 1.0;
    if (locked) flash = 1.0f;
    if (changed) rings = {};
    if (changed || flash > 0.0f || m.running != before.running)
    {
        if (!locked) flash = flash > 0.03f ? flash * 0.86f : 0.0f;
        repaint();
        return;
    }
    if (!m.running) return;
    for (int k = 0; k < numLanes; ++k)
    {
        if (!m.settings.lanes[(size_t)k].on) continue;
        for (const auto* w : { &before, &m })
        {
            const auto p = onRing(k, w->round(k));
            repaint(juce::Rectangle<float>(18.0f, 18.0f).withCentre(p).getSmallestIntegerContainer());
        }
        if (const int was = before.step(k), is = m.step(k); was != is)
            for (const int s : { was, is })
                if (s >= 0 && s < m.settings.lanes[(size_t)k].length && m.settings.lanes[(size_t)k].steps[(size_t)s] > 0.0f)
                    repaint(segment(k, s).getBounds().expanded(thickness(1.0f) * 0.5f + 7.0f).getSmallestIntegerContainer());
    }
}

void RingsView::paintRings(juce::Graphics& g)
{
    for (int k = 0; k < numLanes; ++k)
    {
        const auto& l = shown.settings.lanes[(size_t)k];
        for (int s = 0; s < l.length; ++s)
        {
            const auto p = segment(k, s);
            const float v = l.steps[(size_t)s];
            g.setColour(laneColour(k).withAlpha(v > 0.0f ? (l.on ? (k == shown.selected ? 0.75f : 0.5f) : 0.14f) : (l.on ? 0.28f : 0.1f)));
            g.strokePath(p, juce::PathStrokeType(thickness(v), juce::PathStrokeType::mitered));
        }
    }
}

void RingsView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    drawCached(g, frame, getLocalBounds(), [this](juce::Graphics& c) { c.setOpacity(0.9f); drawLogo(c, Logo::hexFrame, getLocalBounds().toFloat()); });
    if (flash > 0.0f)
    {
        const auto c = centre();
        g.setGradientFill({ violet.withAlpha(0.5f * flash), c.x, c.y, violet.withAlpha(0.0f), c.x, c.y - radius(), true });
        g.fillEllipse(juce::Rectangle<float>(radius() * 2.0f, radius() * 2.0f).withCentre(c));
    }
    drawCached(g, rings, getLocalBounds(), [this](juce::Graphics& c) { paintRings(c); });
    if (!shown.running) return;
    const auto clip = g.getClipBounds().toFloat();
    for (int k = 0; k < numLanes; ++k)
    {
        const auto& l = shown.settings.lanes[(size_t)k];
        if (!l.on) continue;
        const auto colour = laneColour(k);
        const int s = shown.step(k);
        if (const float v = l.steps[(size_t)s]; v > 0.0f)
        {
            const auto p = segment(k, s);
            const float w = thickness(v);
            if (p.getBounds().expanded(w + 7.0f).intersects(clip))
            {
                for (const float more : { 12.0f, 6.0f })
                {
                    g.setColour(colour.withAlpha(0.16f));
                    g.strokePath(p, juce::PathStrokeType(w + more, juce::PathStrokeType::mitered));
                }
                g.setColour(colour);
                g.strokePath(p, juce::PathStrokeType(w, juce::PathStrokeType::mitered));
            }
        }
        const auto dot = onRing(k, shown.round(k));
        g.setColour(colour.withAlpha(0.35f));
        g.fillEllipse(juce::Rectangle<float>(15.0f, 15.0f).withCentre(dot));
        g.setColour(juce::Colours::white);
        g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre(dot));
    }
}

void RingsView::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const auto p = e.position - centre();
    float to = 0.0f;                            // how big a hexagon reaches out to here
    for (int k = 0; k < 6; ++k)
    {
        const auto a = (float)(pi / 6.0 + k * pi / 3.0);
        to = juce::jmax(to, p.x * std::sin(a) - p.y * std::cos(a));
    }
    to /= std::cos((float)pi / 6.0f);
    int best = 0;
    for (int k = 1; k < numLanes; ++k)
        if (std::abs(ringRadius(k) - to) < std::abs(ringRadius(best) - to)) best = k;
    if (std::abs(ringRadius(best) - to) < radius() * 0.09f && onSelect) onSelect(best);
}

// ---------------------------------------------------------------------------
void StepsView::update(const Moment& m, bool changed)
{
    const bool moved = m.step(m.selected) != shown.step(shown.selected);
    shown = m;
    if (changed || moved) repaint();
}

void StepsView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat();
    g.setColour(currentTheme().screen);
    g.fillRoundedRectangle(r, 10.0f);
    const auto& l = shown.settings.lanes[(size_t)shown.selected];
    const auto colour = laneColour(shown.selected);
    const int hit = shown.step(shown.selected);
    const float w = (r.getWidth() - 8.0f) / (float)l.length;
    for (int s = 0; s < l.length; ++s)
    {
        const juce::Rectangle<float> cell(4.0f + (float)s * w + 3.0f, 10.0f, w - 6.0f, r.getHeight() - 20.0f);
        const float v = l.steps[(size_t)s];
        g.setColour(s == hit ? juce::Colour(0xff1b2742) : juce::Colour(0xff0e1526));
        g.fillRoundedRectangle(cell, 5.0f);
        g.setColour(colour.withAlpha(l.on ? (s == hit ? 1.0f : v > 0.0f ? 0.72f : 0.5f) : 0.3f));
        if (v > 0.0f)
            g.fillRoundedRectangle(cell.withTop(cell.getBottom() - juce::jmax(3.0f, cell.getHeight() * v)), 5.0f);
        else
            g.fillRect(cell.reduced(cell.getWidth() * 0.2f, 0.0f).removeFromBottom(2.0f).translated(0.0f, -3.0f));
    }
}

void StepsView::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    finish();
    hex.state.copyState();                      // anything still on its way belongs to the undo step before
    hex.undoManager.beginNewTransaction("Draw steps");
    lane = shown.selected;
    draw(e.position);
    // Drawing in a curse that's off means you want to hear it.
    if (auto* on = hex.state.getParameter(juce::String(HexAudioProcessor::laneIDs[(size_t)lane]) + "On"); on != nullptr && on->getValue() < 0.5f)
    {
        on->beginChangeGesture();
        on->setValueNotifyingHost(1.0f);
        on->endChangeGesture();
    }
}

void StepsView::mouseDrag(const juce::MouseEvent& e)
{
    if (lane >= 0) draw(e.position);
}

void StepsView::draw(juce::Point<float> p)
{
    const int n = hex.readSettings().lanes[(size_t)lane].length;
    const int at = juce::jlimit(0, n - 1, (int)std::floor((p.x - 4.0f) / ((float)getWidth() - 8.0f) * (float)n));
    float v = juce::jlimit(0.0f, 1.0f, 1.0f - (p.y - 10.0f) / ((float)getHeight() - 20.0f));
    if (v < 0.05f) v = 0.0f;
    if (v > 0.95f) v = 1.0f;
    // A fast drag skips over steps: join them up with a straight line.
    const int from = last < 0 ? at : last, way = at < from ? -1 : 1;
    for (int s = from == at ? at : from + way; ; s += way)
    {
        if (auto* param = hex.state.getParameter(juce::String(HexAudioProcessor::laneIDs[(size_t)lane]) + "Step" + juce::String(s + 1)))
        {
            if (touched.addIfNotAlreadyThere(param)) param->beginChangeGesture();
            param->setValueNotifyingHost(from == at ? v : lastValue + (v - lastValue) * (float)(s - from) / (float)(at - from));
        }
        if (s == at) break;
    }
    lastValue = v;
    last = at;
}

void StepsView::finish()
{
    if (lane < 0) return;
    for (auto* p : touched) p->endChangeGesture();
    touched.clear();
    lane = last = -1;
    hex.state.copyState();
    hex.undoManager.beginNewTransaction();
}

// ---------------------------------------------------------------------------
LaneCard::LaneCard(juce::AudioProcessorValueTreeState& state, int k)
    : on(state, juce::String(HexAudioProcessor::laneIDs[(size_t)k]) + "On", {}, laneColour(k)), lane(k)
{
    on.setTooltip(juce::String(looks[(size_t)k].name) + " on or off");
    setTooltip(juce::String(looks[(size_t)k].name) + ": " + looks[(size_t)k].what);
    addAndMakeVisible(on);
    on.addMouseListener(this, false);           // clicking the light selects it too (presets and automation don't)
}

void LaneCard::update(const Moment& m, bool changed)
{
    const bool moved = m.step(lane) != shown.step(lane);
    shown = m;
    if (changed)
    {
        panel = {};
        repaint();
    }
    else if (moved)
        repaint(bars().expanded(2.0f).getSmallestIntegerContainer());
}

void LaneCard::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& l = shown.settings.lanes[(size_t)lane];
    const auto colour = laneColour(lane);
    drawCached(g, panel, getLocalBounds(), [&](juce::Graphics& c)
    {
        drawPanel(c, getLocalBounds().toFloat().withTrimmedBottom(6.0f).reduced(1.0f), shown.selected == lane ? colour : colour.interpolatedWith(bg, 0.68f), 13.0f);
        c.setColour(l.on ? ivory : muted.withAlpha(0.6f));
        c.setFont(font(13.0f, true, 0.06f));
        c.drawText(looks[(size_t)lane].name, 43, 12, getWidth() - 49, 20, juce::Justification::centredLeft, false);
        static const char* const speeds[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
        c.setColour(muted.withAlpha(l.on ? 1.0f : 0.6f));
        c.setFont(font(11.0f, false));
        c.drawText(juce::String(l.length) + (l.length == 1 ? " step  -  " : " steps  -  ") + speeds[l.speed], 14, 77, getWidth() - 28, 16, juce::Justification::centredLeft, false);
    });
    const auto b = bars();
    const float w = b.getWidth() / (float)l.length;
    const int hit = shown.step(lane);
    for (int s = 0; s < l.length; ++s)
    {
        g.setColour(colour.withAlpha(l.on ? (s == hit ? 1.0f : 0.5f) : 0.2f));
        const float h = juce::jmax(2.0f, b.getHeight() * l.steps[(size_t)s]);
        g.fillRoundedRectangle(b.getX() + (float)s * w + 1.0f, b.getBottom() - h, w - 2.0f, h, 1.5f);
    }
}

void CurseButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(down ? pink : pink.withAlpha(highlighted ? 0.28f : 0.14f));
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour(pink);
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.4f);
    g.setColour(down ? bg : pink.brighter(0.35f));
    g.setFont(font(14.0f, true, 0.16f));
    g.drawText("CURSE IT", getLocalBounds(), juce::Justification::centred, false);
}

// ---------------------------------------------------------------------------
Panel::Panel(HexAudioProcessor& p)
    : hex(p), steps(p),
      tempo(p.state, "tempo", "TEMPO", arcaneTheme().cyan),
      mix(p.state, "mix", "MIX", arcaneTheme().violet), output(p.state, "output", "OUTPUT", arcaneTheme().violet),
      inMeter(true, arcaneTheme().cyan, arcaneTheme().pink), outMeter(true, arcaneTheme().cyan, arcaneTheme().pink)
{
    useTheme(getTheme());
    now.selected = juce::jlimit(0, numLanes - 1, (int)p.state.state.getProperty("hexLane", 0));
    addAndMakeVisible(rings);
    addAndMakeVisible(steps);
    rings.onSelect = [this](int k) { select(k); };
    rings.setTooltip("Each ring is one curse. Click a ring to edit it.");
    steps.setTooltip("Drag to draw the steps");

    for (int k = 0; k < numLanes; ++k)
    {
        const juce::String id(HexAudioProcessor::laneIDs[(size_t)k]);
        const auto colour = laneColour(k);
        auto& c = controls[(size_t)k];
        c.length = std::make_unique<Stepper>(p.state, id + "Steps", "STEPS", colour);
        c.length->setTooltip("How many steps before this pattern starts again");
        c.speed = std::make_unique<juce::ComboBox>();
        fill(*c.speed, id + "Speed", c.speedAttachment);
        c.speed->setTooltip("How long each step is");
        c.amount = std::make_unique<Knob>(p.state, id + "Amount", "AMOUNT", colour);
        c.amount->getSlider().setTooltip("How strongly the steps are felt");
        c.slide = std::make_unique<Knob>(p.state, id + "Slide", "SLIDE", colour);
        c.slide->getSlider().setTooltip("How smoothly one step slides into the next");
        c.tone = std::make_unique<Knob>(p.state, id + "Tone", looks[(size_t)k].tone, colour);
        c.tone->getSlider().setTooltip(looks[(size_t)k].toneTip);
        for (auto& [control, name] : std::initializer_list<std::pair<juce::Component*, const char*>> {
                 { c.length.get(), "Steps" }, { c.speed.get(), "Speed" }, { c.amount.get(), "Amount" }, { c.slide.get(), "Slide" }, { c.tone.get(), "Tone" } })
        {
            learnables.push_back({ control, id + name });
            addChildComponent(control);
        }
        for (auto* knob : { c.amount.get(), c.slide.get(), c.tone.get() }) knob->setBufferedToImage(true);
        auto card = std::make_unique<LaneCard>(p.state, k);
        card->onSelect = [this, k] { select(k); };
        learnables.push_back({ &card->on, id + "On" });
        addAndMakeVisible(*card);
        cards[(size_t)k] = std::move(card);
    }

    fill(lock, "lock", lockAttachment);
    lock.setTooltip("How often every pattern jumps back to its first step together");
    fill(echoTime, "echoTime", echoTimeAttachment);
    echoTime.setTooltip("Time between the repeats");
    tempo.setTooltip("Tempo. In a DAW this follows the song.");
    mix.getSlider().setTooltip("Blends your untouched sound back in");
    output.getSlider().setTooltip("Overall level");
    curse.setTooltip("New patterns for every curse that's on. The knobs stay where they are, and undo brings the old patterns back.");
    curse.onClick = [this] { hex.curse(); };
    for (const auto& [control, name] : std::initializer_list<std::pair<juce::Component*, const char*>> {
             { &lock, "lock" }, { &echoTime, "echoTime" }, { &mix, "mix" }, { &output, "output" } })
        learnables.push_back({ control, name });
    mix.setBufferedToImage(true);
    output.setBufferedToImage(true);
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &lock, &tempo, &mix, &output, &inMeter, &outMeter, &curse, &undo, &redo, &presetBox, &prevPreset, &nextPreset, &savePreset, &deletePreset })
        addAndMakeVisible(c);
    addChildComponent(echoTime);
    for (auto& [control, id] : learnables)
        control->addMouseListener(this, true);

    undo.onClick = [this] { hex.state.copyState(); hex.undoManager.undo(); };
    redo.onClick = [this] { hex.undoManager.redo(); };
    presetBox.setJustificationType(juce::Justification::centred);
    presetBox.setTooltip("Presets");
    presetBox.onAboutToShow = [this] { rebuildPresetList(); };
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            hex.presets.loadPreset(id - 1);
        shownPreset.clear();
    };
    prevPreset.onClick = [this] { hex.presets.loadPrevious(); };
    nextPreset.onClick = [this] { hex.presets.loadNext(); };
    savePreset.onClick = [this] { savePresetDialog(); };
    deletePreset.onClick = [this]
    {
        const auto name = hex.presets.getCurrentName();
        if (hex.presets.isFactory(name))
            return;
        auto options = juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,
            "Delete preset", "Delete \"" + name + "\"? This cannot be undone.", "Delete", "Cancel", this);
        juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<Panel>(this), name](int result)
        {
            if (safe != nullptr && result == 1)
                safe->hex.presets.deleteUserPreset(name);
        });
    };
    rebuildPresetList();
    select(now.selected);
}

void Panel::fill(juce::ComboBox& box, const juce::String& id, std::unique_ptr<BoxAttachment>& attachment)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(hex.state.getParameter(id)))
        box.addItemList(choice->choices, 1);
    attachment = std::make_unique<BoxAttachment>(hex.state, id, box);
}

void Panel::select(int lane)
{
    now.selected = lane;
    hex.state.state.setProperty("hexLane", lane, nullptr);
    for (int k = 0; k < numLanes; ++k)
    {
        auto& c = controls[(size_t)k];
        for (juce::Component* control : std::initializer_list<juce::Component*> { c.length.get(), c.speed.get(), c.amount.get(), c.slide.get(), c.tone.get() })
            control->setVisible(k == lane);
    }
    echoTime.setVisible(lane == echo);
    backdrop = {};
    first = true;
    refresh();
    repaint();
}

void Panel::resized()
{
    undo.setBounds(336, 36, 38, 40);
    redo.setBounds(378, 36, 38, 40);
    prevPreset.setBounds(430, 36, 36, 40);
    presetBox.setBounds(470, 36, 202, 40);
    nextPreset.setBounds(676, 36, 36, 40);
    savePreset.setBounds(718, 36, 38, 40);
    deletePreset.setBounds(760, 36, 38, 40);
    curse.setBounds(814, 36, 146, 40);

    rings.setBounds(40, 110, 372, juce::roundToInt(372.0f / logoAspect(Logo::hexFrame)));
    for (auto& c : controls)
    {
        c.length->setBounds(438, 182, 142, 36);
        c.speed->setBounds(652, 182, 122, 36);
        const int w = 108, gap = 48, x = 438 + (520 - 3 * w - 2 * gap) / 2;
        int i = 0;
        for (auto* k : { c.amount.get(), c.slide.get(), c.tone.get() })
            k->setBounds(x + (i++) * (w + gap), 388, w, 106);
    }
    echoTime.setBounds(846, 182, 112, 36);
    steps.setBounds(438, 230, 520, 150);

    const int gap = 10, w = (designWidth - 48 - 5 * gap) / numLanes;
    for (int k = 0; k < numLanes; ++k)
        cards[(size_t)k]->setBounds(24 + k * (w + gap), 522, w, 112);

    lock.setBounds(48, 682, 168, 34);
    tempo.setBounds(612, 668, 136, 42);
    mix.setBounds(764, 648, 84, 88);
    output.setBounds(850, 648, 84, 88);
    inMeter.setBounds(942, 656, 8, 70);
    outMeter.setBounds(956, 656, 8, 70);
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
    drawLogo(g, Logo::hexSigil, { 136.0f, 27.0f, 58.0f, 58.0f });
    g.setColour(ivory);
    g.setFont(font(22.0f, true, 0.2f));
    g.drawText("HEX", juce::Rectangle<float>(202.0f, 30.0f, 124.0f, 30.0f), juce::Justification::centredLeft, false);
    g.setColour(muted);
    g.setFont(font(9.5f, true, 0.2f));
    g.drawText("RHYTHM CURSES", juce::Rectangle<float>(203.0f, 60.0f, 130.0f, 14.0f), juce::Justification::centredLeft, false);

    const auto& look = looks[(size_t)now.selected];
    const auto colour = laneColour(now.selected);
    drawPanel(g, { 24.0f, 102.0f, (float)designWidth - 48.0f, 404.0f }, colour, 16.0f);
    drawPanel(g, { 24.0f, 642.0f, (float)designWidth - 48.0f, 100.0f }, blue, 16.0f);
    g.setColour(colour);
    g.setFont(font(28.0f, true, 0.06f));
    g.drawText(look.name, juce::Rectangle<float>(438.0f, 116.0f, 300.0f, 34.0f), juce::Justification::centredLeft, false);
    g.setColour(juce::Colour(0xffa9b6ca));
    g.setFont(font(13.5f, false));
    g.drawText(look.what, juce::Rectangle<float>(438.0f, 150.0f, 520.0f, 20.0f), juce::Justification::centredLeft, false);

    g.setFont(font(10.5f, true, 0.16f));
    g.setColour(muted);
    g.drawText("SPEED", juce::Rectangle<float>(594.0f, 182.0f, 52.0f, 36.0f), juce::Justification::centredRight, false);
    if (now.selected == echo)
        g.drawText("TIME", juce::Rectangle<float>(784.0f, 182.0f, 54.0f, 36.0f), juce::Justification::centredRight, false);
    g.drawText("LOCK BACK TOGETHER", juce::Rectangle<float>(50.0f, 660.0f, 190.0f, 14.0f), juce::Justification::centredLeft, false);
}

juce::String Panel::explanation(const Settings& s) const
{
    if (std::none_of(s.lanes.begin(), s.lanes.end(), [](const LaneSettings& l) { return l.on; }))
        return "Nothing is on. Click a curse's light, or draw some steps.";
    const double beats = hex.shownBeatsPerBar.load();
    const int bars = barsToLineUp(s, beats), locked = lockBars[s.lock];
    if (bars == 1)
        return "These patterns all fit into one bar, so they repeat every bar.";
    auto text = bars == 0 ? juce::String("Left alone, these would take more than 64 bars to line up.")
                          : "Left alone, these line up every " + juce::String(bars) + " bars.";
    if (locked > 0 && (bars == 0 || locked < bars))
        text << " LOCK pulls them back sooner, every " << (locked == 1 ? juce::String("bar") : juce::String(locked) + " bars") << ".";
    return text;
}

void Panel::paint(juce::Graphics& g)
{
    useTheme(getTheme());
    drawCached(g, backdrop, getLocalBounds(), [this](juce::Graphics& c) { paintBackdrop(c); });
    g.setColour(juce::Colour(0xffa9b6ca));
    g.setFont(font(13.0f, false));
    g.drawFittedText(shownText, 240, 662, 352, 56, juce::Justification::centredLeft, 3, 1.0f);
    if (shownTempo.isNotEmpty())
    {
        const auto r = tempo.getBounds().toFloat().reduced(1.0f);
        g.setColour(muted);
        g.setFont(font(9.5f, true, 0.16f));
        g.drawText("SONG TEMPO", r.withHeight(18.0f), juce::Justification::centred, false);
        g.setColour(ivory);
        g.setFont(font(19.0f, true));
        g.drawText(shownTempo, r.withTrimmedTop(17.0f), juce::Justification::centred, false);
    }
}

void Panel::refresh()
{
    auto next = now;
    next.settings = hex.readSettings();
    next.running = hex.running.load();
    next.beat = hex.patternBeat.load();
    next.lockLength = lockBars[next.settings.lock] * hex.shownBeatsPerBar.load();
    const bool changed = first || !same(next.settings, now.settings);
    first = false;
    now = next;
    rings.update(now, changed);
    steps.update(now, changed);
    for (auto& c : cards) c->update(now, changed);
    inMeter.setLevel(hex.inputPeak.exchange(0.0f));
    outMeter.setLevel(hex.outputPeak.exchange(0.0f));
    updateMidiHighlight();

    if (changed || (++frame % 8) == 0)
    {
        const auto text = explanation(now.settings);
        const auto song = hex.hostTempo.load() ? juce::String(hex.shownBpm.load(), 1) : juce::String();
        if (text != shownText || song != shownTempo)
        {
            shownText = text;
            shownTempo = song;
            tempo.setVisible(song.isEmpty());
            repaint(236, 650, 520, 80);
        }
    }
    if ((frame % 8) == 0 || shownPreset.isEmpty())      // comparing every value takes a moment
    {
        const auto name = hex.presets.getCurrentName();
        const bool modified = hex.presets.isModified();
        if (name != shownPreset || modified != shownModified)
        {
            shownPreset = name;
            shownModified = modified;
            presetBox.setText(modified ? name + " *" : name, juce::dontSendNotification);
            deletePreset.setEnabled(!hex.presets.isFactory(name));
        }
        undo.setEnabled(hex.undoManager.canUndo());
        redo.setEnabled(hex.undoManager.canRedo());
    }
}

void Panel::rebuildPresetList()
{
    auto& pm = hex.presets;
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
    const auto current = hex.presets.getCurrentName();
    saveDialog = std::make_unique<juce::AlertWindow>("Save Preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    saveDialog->setLookAndFeel(&getLookAndFeel());
    saveDialog->addTextEditor("name", hex.presets.isFactory(current) ? current + " (edit)" : current);
    saveDialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    saveDialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    saveDialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<Panel>(this)](int result)
        {
            if (safe == nullptr || safe->saveDialog == nullptr)
                return;
            const auto name = safe->saveDialog->getTextEditorContents("name");
            if (result == 1 && !safe->hex.presets.saveUserPreset(name))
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
    auto& learn = hex.midiLearn;
    const int cc = learn.getCCFor(paramID);
    const bool learningThis = learn.getLearningParam() == paramID;
    juce::PopupMenu menu;
    if (auto* p = hex.state.getParameter(paramID))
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
            auto& ml = safe->hex.midiLearn;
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
    auto& learn = hex.midiLearn;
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
    const bool learning = hex.midiLearn.getLearningParam() == highlightParam;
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
    const int cc = hex.midiLearn.getCCFor(highlightParam);
    g.drawText(learning ? juce::String("MOVE A MIDI CONTROL") : "MIDI CC " + juce::String(cc), badge, juce::Justification::centred, false);
}
} // namespace hexui

// ===========================================================================
HexEditor::HexEditor(HexAudioProcessor& p)
    : AudioProcessorEditor(p), hex(p), panel(p)
{
    lookAndFeel.applyTheme(arcaneTheme());
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(750, 573, 2000, 1528);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio((double)hexui::Panel::designWidth / hexui::Panel::designHeight);
    const int w = juce::jlimit(750, 2000, (int)p.state.state.getProperty("uiWidth", 1000));
    setSize(w, juce::roundToInt(w * (double)hexui::Panel::designHeight / hexui::Panel::designWidth));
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

HexEditor::~HexEditor()
{
    setLookAndFeel(nullptr);
}

void HexEditor::paint(juce::Graphics& g)
{
    useTheme(arcaneTheme());
    g.fillAll(bg);
}

void HexEditor::resized()
{
    using hexui::Panel;
    const float scale = juce::jmin((float)getWidth() / Panel::designWidth, (float)getHeight() / Panel::designHeight);
    const float ox = ((float)getWidth() - Panel::designWidth * scale) * 0.5f;
    const float oy = ((float)getHeight() - Panel::designHeight * scale) * 0.5f;
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale).translated(ox, oy));
    hex.state.state.setProperty("uiWidth", getWidth(), nullptr);
}
