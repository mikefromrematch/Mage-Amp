#include "omen/OmenEditor.h"

using namespace mage::ui;
using namespace mage::ui::colours;
using namespace mage::omen;

namespace omenui
{
juce::Colour typeColour(Type t)
{
    const auto& th = arcaneTheme();
    switch (t)
    {
        case Type::riser:  return th.cyan;
        case Type::drop:   return th.violet;
        case Type::impact: return th.pink;
        case Type::arp:    return juce::Colour(0xff6dffc0);
        case Type::swallow: return juce::Colour(0xffff5a5a);
        case Type::braam: return juce::Colour(0xffffb03a);
        case Type::machine: return juce::Colour(0xffa8bccf);
        case Type::atmosphere: break;
    }
    return th.blue;
}

void drawTypeGlyph(juce::Graphics& g, Type t, juce::Rectangle<float> r, juce::Colour colour)
{
    juce::Path p;
    const auto at = [&](float x, float y) { return juce::Point<float>(r.getX() + x * r.getWidth(), r.getY() + y * r.getHeight()); };
    const float w = juce::jmax(1.4f, r.getHeight() * 0.09f);
    g.setColour(colour);
    switch (t)
    {
        case Type::riser:
            p.startNewSubPath(at(0.02f, 0.92f));
            p.quadraticTo(at(0.70f, 0.85f), at(0.96f, 0.06f));
            p.lineTo(at(0.96f, 0.92f));
            p.closeSubPath();
            g.setColour(colour.withMultipliedAlpha(0.3f));
            g.fillPath(p);
            g.setColour(colour);
            break;
        case Type::drop:
            p.startNewSubPath(at(0.05f, 0.08f));
            p.cubicTo(at(0.30f, 0.12f), at(0.28f, 0.88f), at(0.95f, 0.90f));
            p.startNewSubPath(at(0.74f, 0.70f));
            p.lineTo(at(0.95f, 0.90f));
            p.lineTo(at(0.72f, 1.02f));
            break;
        case Type::impact:
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float)i * juce::MathConstants<float>::pi / 4.0f + 0.2f, in = 0.14f, out = i % 2 ? 0.34f : 0.50f;
                p.startNewSubPath(at(0.5f + in * std::cos(a), 0.5f + in * std::sin(a)));
                p.lineTo(at(0.5f + out * std::cos(a), 0.5f + out * std::sin(a)));
            }
            break;
        case Type::arp:
            for (int i = 0; i < 5; ++i)
            {
                const float x = 0.02f + 0.20f * (float)i, y = 0.88f - 0.18f * (float)i;
                p.startNewSubPath(at(x, y));
                p.lineTo(at(x + 0.13f, y));
            }
            break;
        case Type::swallow:
            // Two rows of teeth, about to close.
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i <= 6; ++i)
                {
                    const float y = row == 0 ? (i % 2 ? 0.44f : 0.10f) : (i % 2 ? 0.56f : 0.90f), x = 0.04f + 0.92f * (float)i / 6.0f;
                    i == 0 ? p.startNewSubPath(at(x, y)) : p.lineTo(at(x, y));
                }
            break;
        case Type::braam:
            // A horn, and what comes out of it.
            p.startNewSubPath(at(0.02f, 0.44f));
            p.quadraticTo(at(0.40f, 0.42f), at(0.56f, 0.12f));
            p.lineTo(at(0.56f, 0.88f));
            p.quadraticTo(at(0.40f, 0.58f), at(0.02f, 0.56f));
            p.closeSubPath();
            for (int i = 0; i < 2; ++i)
            {
                const float x = 0.70f + 0.16f * (float)i, h = 0.20f + 0.16f * (float)i;
                p.startNewSubPath(at(x, 0.5f - h));
                p.quadraticTo(at(x + 0.12f, 0.5f), at(x, 0.5f + h));
            }
            break;
        case Type::machine:
        {
            const auto c = r.getCentre();
            const float big = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
            constexpr int teeth = 8;
            for (int i = 0; i < teeth * 4; ++i)
            {
                const float a = ((float)i - 0.5f) / (teeth * 4) * juce::MathConstants<float>::twoPi, q = i % 4 < 2 ? big : big * 0.74f;
                const auto pt = c + juce::Point<float>(std::cos(a) * q, std::sin(a) * q);
                i == 0 ? p.startNewSubPath(pt) : p.lineTo(pt);
            }
            p.closeSubPath();
            p.addEllipse(juce::Rectangle<float>(big * 0.6f, big * 0.6f).withCentre(c));
            break;
        }
        case Type::atmosphere:
            for (int i = 0; i < 3; ++i)
            {
                const float y = 0.22f + 0.28f * (float)i;
                p.startNewSubPath(at(0.02f, y));
                p.cubicTo(at(0.25f, y - 0.24f), at(0.35f, y + 0.24f), at(0.52f, y));
                p.cubicTo(at(0.68f, y - 0.24f), at(0.80f, y + 0.20f), at(0.98f, y - 0.04f));
            }
            break;
    }
    g.strokePath(p, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ===========================================================================
PadButton::PadButton(OmenAudioProcessor& p, int index) : processor(p), pad(index)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Click to play (an atmosphere, or anything set to HOLD, keeps going until you click it again). Right-click to select without playing. MIDI note "
               + noteName(firstNote + pad));
    refresh(true);
}

void PadButton::mouseDown(const juce::MouseEvent& e)
{
    if (onSelect)
        onSelect();
    if (e.mods.isPopupMenu())
        return;
    if (sustained && processor.padView[(size_t)pad].held.load())
        processor.releasePad(pad);
    else
        processor.playPad(pad);
}

void PadButton::refresh(bool updateName)
{
    const auto& view = processor.padView[(size_t)pad];
    const float newProgress = view.progress.load();
    const float newGlow = juce::jlimit(0.0f, 1.0f, juce::jmax(view.level.load() * 4.0f, glow * 0.85f));
    const bool newHeld = view.held.load();
    bool dirty = std::abs(newProgress - progress) > 0.002f || std::abs(newGlow - glow) > 0.01f || newHeld != held;
    progress = newProgress;
    glow = newGlow;
    held = newHeld;
    if (updateName)
    {
        const auto newName = processor.padName(pad);
        const auto settings = processor.readSettings().pads[(size_t)pad];
        auto newKind = juce::String(typeName(settings.type)).toUpperCase();
        if (hasShape(settings.type))
            newKind << "  " << juce::String(shapeName(settings.shape)).toUpperCase();
        if (settings.type == Type::swallow && settings.clip == nullptr)
            newKind = "DROP AUDIO HERE";
        dirty = dirty || newName != name || settings.type != type || newKind != kind;
        name = newName;
        type = settings.type;
        kind = newKind;
        sustained = holdsOn(settings);
    }
    if (dirty)
        repaint();
}

void PadButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& t = currentTheme();
    const auto r = getLocalBounds().toFloat().reduced(3.0f);
    const auto c = typeColour(type);
    const bool playing = progress >= 0.0f;

    if (selected || glow > 0.02f)
    {
        g.setColour(c.withAlpha(selected ? 0.16f + 0.25f * glow : 0.25f * glow));
        g.fillRoundedRectangle(r.expanded(3.0f), 14.0f);
    }
    juce::ColourGradient face(t.faceTop.interpolatedWith(c, 0.10f + 0.35f * glow), r.getX(), r.getY(),
                              t.faceBottom.interpolatedWith(c, 0.03f + 0.12f * glow), r.getX(), r.getBottom(), false);
    g.setGradientFill(face);
    g.fillRoundedRectangle(r, 12.0f);
    g.setColour(c.withAlpha(selected ? 1.0f : isMouseOver() ? 0.75f : 0.38f));
    g.drawRoundedRectangle(r, 12.0f, selected ? 2.0f : 1.2f);

    if (dropTarget)
    {
        g.setColour(typeColour(Type::swallow).withAlpha(0.22f));
        g.fillRoundedRectangle(r, 12.0f);
        g.setColour(typeColour(Type::swallow));
        g.drawRoundedRectangle(r, 12.0f, 3.0f);
    }

    auto in = r.reduced(14.0f, 11.0f);
    auto top = in.removeFromTop(38.0f);
    drawTypeGlyph(g, type, top.removeFromLeft(44.0f), c.withAlpha(playing || selected ? 1.0f : 0.8f));
    g.setFont(font(11.0f, true, 0.08f));
    g.setColour(muted);
    g.drawText(juce::String(pad + 1) + "  " + noteName(firstNote + pad), top, juce::Justification::topRight, false);

    auto bar = in.removeFromBottom(4.0f);
    g.setColour(c.withAlpha(0.14f));
    g.fillRoundedRectangle(bar, 2.0f);
    if (playing)
    {
        g.setColour(c);
        g.fillRoundedRectangle(bar.withWidth(juce::jmax(4.0f, bar.getWidth() * progress)), 2.0f);
    }
    in.removeFromBottom(7.0f);
    g.setFont(font(9.5f, true, 0.18f));
    g.setColour(c.withAlpha(0.85f));
    g.drawText(kind, in.removeFromBottom(13.0f), juce::Justification::centredLeft, false);
    g.setFont(font(15.0f, true, 0.02f));
    g.setColour(ivory);
    g.drawFittedText(name, in.removeFromBottom(21.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
}

// ===========================================================================
WaveView::WaveView(OmenAudioProcessor& p) : Thread("Omen waveform"), processor(p)
{
    startThread(juce::Thread::Priority::low);
}

WaveView::~WaveView()
{
    signalThreadShouldExit();
    ++jobVersion;          // drops a render in progress
    notify();
    stopThread(4000);
}

void WaveView::setPad(int p)
{
    pad = p;
    signature.clear();
    progress = -1.0f;
    refresh();
}

void WaveView::refresh()
{
    // What the picture depends on.
    const auto s = processor.readSettings();
    const auto t = processor.currentTransport();
    const auto& k = s.pads[(size_t)pad];
    juce::String now;
    now << pad << ' ' << (int)k.type << ' ' << k.length << ' ' << k.tune << ' ' << k.variation << ' ' << s.key << ' '
        << juce::String(t.bpm, 1) << ' ' << t.beatsPerBar << ' ' << s.spaceSize << ' ' << s.spaceTone << ' ' << s.outputDb
        << ' ' << s.chaos << ' ' << s.doom;
    for (float v : k.macro) now << ' ' << v;
    for (float v : { k.drive, k.filterHz, k.space, k.width, k.levelDb, k.sub, k.subSeconds }) now << ' ' << v;
    for (int v : { k.arpSynth, k.arpPattern, k.arpChord, k.arpRate, (int)k.shape }) now << ' ' << v;
    for (float v : { k.ring, k.ringTone, k.reson, k.shift, k.crush, k.wobble }) now << ' ' << v;
    for (int v : { k.resonTune, k.wobbleRate, (int)k.wobbleTarget }) now << ' ' << v;
    now << ' ' << (juce::int64)(juce::pointer_sized_int)k.clip;

    const auto ms = juce::Time::getMillisecondCounter();
    if (now != signature)
    {
        const bool atOnce = signature.isEmpty();
        signature = now;
        changedAt = atOnce ? ms - 1000 : ms;
        waiting = true;
    }
    if (waiting && ms - changedAt > 120)     // let a knob settle first
    {
        waiting = false;
        const juce::ScopedLock sl(lock);
        jobSettings = s;
        jobTransport = t;
        jobPad = pad;
        wantedVersion = ++jobVersion;
        notify();
    }
    {
        const juce::ScopedLock sl(lock);
        if (hasNew)
        {
            hasNew = false;
            shown = std::move(ready);
            shownVersion = shown.version;
            repaint();
        }
    }
    const float p = processor.padView[(size_t)pad].progress.load();
    if (std::abs(p - progress) > 0.0005f)
    {
        progress = p;
        repaint();
    }
}

void WaveView::run()
{
    int done = 0;
    while (!threadShouldExit())
    {
        if (jobVersion.load() == done)
        {
            wait(-1);
            continue;
        }
        Settings s;
        Transport t;
        int which, version;
        {
            const juce::ScopedLock sl(lock);
            s = jobSettings;
            t = jobTransport;
            which = jobPad;
            version = jobVersion.load();
        }
        const auto take = renderTake(s, t, which, 44100.0, [&] { return threadShouldExit() || jobVersion.load() != version; });
        if (take.audio.getNumSamples() == 0)
            continue;
        done = version;

        // Show LENGTH plus whatever of the tail can be heard (-46 dB), in 2-sample-wide columns.
        const int total = take.audio.getNumSamples();
        int last = total;
        while (last > 1 && std::abs(take.audio.getSample(0, last - 1)) < 0.005f)
            --last;
        last = juce::jmin(total, juce::jmax(last, (int)(take.peakSeconds * take.sampleRate)));
        Picture pic;
        pic.version = version;
        pic.seconds = juce::jmax(0.25, juce::jmax(take.peakSeconds, last / take.sampleRate));
        pic.peakSeconds = take.peakSeconds;
        constexpr int columns = 700;
        pic.peaks.resize(columns, 0.0f);
        for (int c = 0; c < columns; ++c)
        {
            const int a = (int)(pic.seconds * take.sampleRate * c / columns), b = (int)(pic.seconds * take.sampleRate * (c + 1) / columns);
            if (a < total)
                pic.peaks[(size_t)c] = take.audio.getMagnitude(a, juce::jmax(1, juce::jmin(b, total) - a));
        }
        const juce::ScopedLock sl(lock);
        ready = std::move(pic);
        hasNew = true;
    }
}

void WaveView::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto& t = currentTheme();
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(t.screen);
    g.fillRoundedRectangle(r, 10.0f);
    const auto settings = processor.readSettings();
    const auto transport = processor.currentTransport();
    const auto& k = settings.pads[(size_t)pad];
    const auto c = typeColour(k.type);

    if (k.type == Type::swallow && k.clip == nullptr)
    {
        g.setColour(ivory);
        g.setFont(font(16.0f, true, 0.06f));
        g.drawText("DROP AUDIO HERE", r.withTrimmedBottom(r.getHeight() * 0.5f), juce::Justification::centredBottom, false);
        g.setColour(muted);
        g.setFont(font(12.0f, false, 0.02f));
        g.drawFittedText("A guitar chord, a scream, a snare, the last bar of your song. Omen turns it into this pad's sound.",
                         r.withTrimmedTop(r.getHeight() * 0.5f + 4.0f).reduced(30.0f, 0.0f).toNearestInt(), juce::Justification::centredTop, 2, 0.9f);
    }
    else if (!shown.peaks.empty())
    {
        const auto in = r.reduced(10.0f, 8.0f);
        const auto xAt = [&](double sec) { return in.getX() + (float)(sec / shown.seconds) * in.getWidth(); };

        // Beat grid, bar lines brighter.
        const double beat = 60.0 / transport.bpm;
        const int beats = (int)(shown.seconds / beat + 0.001);
        for (int i = 0; i <= beats && beats < 200; ++i)
        {
            const bool bar = std::abs(std::remainder((double)i, transport.beatsPerBar)) < 0.01;
            if (!bar && beats > 64)
                continue;
            g.setColour(dim.withAlpha(bar ? 0.75f : 0.28f));
            g.fillRect(xAt(i * beat), in.getY(), 1.0f, in.getHeight());
        }

        juce::Path wave;
        const float mid = in.getCentreY(), half = in.getHeight() * 0.5f;
        const int n = (int)shown.peaks.size();
        const auto y = [&](int i) { return std::pow(juce::jmin(1.0f, shown.peaks[(size_t)i]), 0.7f) * half + 0.6f; };
        wave.startNewSubPath(in.getX(), mid);
        for (int i = 0; i < n; ++i)      wave.lineTo(in.getX() + in.getWidth() * (float)i / (float)(n - 1), mid - y(i));
        for (int i = n - 1; i >= 0; --i) wave.lineTo(in.getX() + in.getWidth() * (float)i / (float)(n - 1), mid + y(i));
        wave.closeSubPath();
        juce::ColourGradient fill(c.withAlpha(0.95f), in.getX(), mid, (isHit(k) ? violet : pink).withAlpha(0.9f), in.getRight(), mid, false);
        if (holdsOn(k) || k.type == Type::drop)
            fill = juce::ColourGradient(c.withAlpha(0.95f), in.getX(), mid, cyan.withAlpha(0.75f), in.getRight(), mid, false);
        g.setGradientFill(fill);
        g.fillPath(wave);

        // Where LENGTH is up.
        if (!isHit(k))
        {
            const float x = xAt(shown.peakSeconds);
            g.setColour(ivory.withAlpha(0.85f));
            const float dash[] { 4.0f, 3.0f };
            g.drawDashedLine({ x, in.getY(), x, in.getBottom() }, dash, 2, 1.2f);
            const juce::String label = risesToPeak(k) ? "PEAK" : k.type == Type::drop ? "LANDS" : holdsOn(k) ? "LET GO" : "STOPS";
            g.setFont(font(9.5f, true, 0.14f));
            const bool leftSide = x > in.getX() + 60.0f;
            g.drawText(label, juce::Rectangle<float>(leftSide ? x - 58.0f : x + 6.0f, in.getY(), 52.0f, 12.0f),
                       leftSide ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
        }
        if (progress >= 0.0f && progress < 1.0f)
        {
            g.setColour(ivory);
            g.fillRect(xAt(progress * shown.peakSeconds) - 0.75f, in.getY(), 1.5f, in.getHeight());
        }
        g.setColour(muted);
        g.setFont(font(10.0f, true, 0.06f));
        g.drawText(juce::String(shown.seconds, 1) + " s", in, juce::Justification::bottomRight, false);
    }
    g.setColour(c.withAlpha(0.4f));
    g.drawRoundedRectangle(r, 10.0f, 1.2f);
}

// ===========================================================================
DragTile::DragTile(OmenAudioProcessor& p, const juce::String& t, std::function<int()> padToExport)
    : processor(p), text(t), which(std::move(padToExport))
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTooltip("Drag onto a track in your DAW (or the desktop) to export a WAV. Click to choose where to save it.");
}

void DragTile::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const bool hot = isMouseOver() || dragging;
    g.setColour(currentTheme().control.brighter(hot ? 0.10f : 0.0f));
    g.fillRoundedRectangle(r, 9.0f);
    const float dash[] { 5.0f, 4.0f };
    juce::Path outline, dashed;
    outline.addRoundedRectangle(r, 9.0f);
    juce::PathStrokeType(1.2f).createDashedStroke(dashed, outline, dash, 2);
    g.setColour((hot ? cyan : muted).withAlpha(0.8f));
    g.fillPath(dashed);
    // A little sheet with a wave, and an arrow out.
    auto in = r.reduced(6.0f);
    const bool tall = r.getHeight() > 60.0f;
    auto icon = tall ? in.removeFromTop(in.getHeight() * 0.48f).withSizeKeepingCentre(26.0f, 26.0f)
                     : in.removeFromLeft(26.0f).withSizeKeepingCentre(18.0f, 18.0f);
    juce::Path arrow;
    arrow.startNewSubPath(icon.getCentreX(), icon.getY());
    arrow.lineTo(icon.getCentreX(), icon.getY() + icon.getHeight() * 0.66f);
    arrow.startNewSubPath(icon.getCentreX() - icon.getWidth() * 0.26f, icon.getY() + icon.getHeight() * 0.40f);
    arrow.lineTo(icon.getCentreX(), icon.getY() + icon.getHeight() * 0.68f);
    arrow.lineTo(icon.getCentreX() + icon.getWidth() * 0.26f, icon.getY() + icon.getHeight() * 0.40f);
    arrow.startNewSubPath(icon.getX(), icon.getY() + icon.getHeight() * 0.70f);
    arrow.lineTo(icon.getX(), icon.getBottom());
    arrow.lineTo(icon.getRight(), icon.getBottom());
    arrow.lineTo(icon.getRight(), icon.getY() + icon.getHeight() * 0.70f);
    g.setColour(hot ? cyan : ivory.withAlpha(0.85f));
    g.strokePath(arrow, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setFont(font(10.0f, true, 0.10f));
    g.drawFittedText(text, in.toNearestInt(), juce::Justification::centred, 3, 0.8f);
}

juce::String DragTile::fileNameFor(const OmenAudioProcessor& p, int pad)
{
    const auto s = p.readSettings();
    const auto name = pad == buildTake ? p.padName(s.buildPad).removeCharacters("*").trim() + " Build and Hit"
                                       : p.padName(pad).removeCharacters("*").trim();
    static const char* keys[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double bpm = p.currentTransport().bpm;
    const bool whole = std::abs(bpm - std::round(bpm)) < 0.005;
    return juce::File::createLegalFileName("Omen " + name + " " + (whole ? juce::String(juce::roundToInt(bpm)) : juce::String(bpm, 2))
                                           + "bpm " + keys[juce::jlimit(0, 11, s.key)] + ".wav");
}

juce::File DragTile::exportTo(const OmenAudioProcessor& p, int pad, const juce::File& file)
{
    const double rate = p.getSampleRate() >= 22050.0 ? p.getSampleRate() : 48000.0;
    return writeWav(renderTake(p.readSettings(), p.currentTransport(), pad, rate), file) ? file : juce::File();
}

static void exportFailed()
{
    juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
        "Couldn't save the WAV", "Check that there's free space and that the folder can be written to."), nullptr);
}

void DragTile::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || e.mods.isPopupMenu())
        return;
    dragging = true;
    const int pad = which();
    // Never overwrite an earlier render: a session may be using it.
    const auto file = exportTo(processor, pad, renderFolder().getNonexistentChildFile(
        juce::File(fileNameFor(processor, pad)).getFileNameWithoutExtension(), ".wav"));
    if (file == juce::File())
    {
        dragging = false;
        exportFailed();
        return;
    }
    juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false, this,
        [safe = juce::Component::SafePointer<DragTile>(this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}

void DragTile::mouseUp(const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    const int pad = which();
    renderFolder().createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save as WAV", renderFolder().getChildFile(fileNameFor(processor, pad)), "*.wav");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<DragTile>(this), pad](const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe != nullptr && file != juce::File() && exportTo(safe->processor, pad, file.withFileExtension("wav")) == juce::File())
                exportFailed();
        });
}

// ===========================================================================
ConjureButton::ConjureButton()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Makes a new version of this pad's sound and plays it. The type, length and tune stay, and so does "
               "anything you lock. Undo brings the old sound back.");
}

void ConjureButton::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || !onClick)
        return;
    glow = 1.0f;
    repaint();
    onClick();
}

void ConjureButton::refresh()
{
    if (glow > 0.0f)
    {
        glow = juce::jmax(0.0f, glow - 0.06f);
        repaint();
    }
}

void ConjureButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    const float lift = juce::jmax(glow, isMouseOver() ? 0.35f : 0.0f);
    g.setGradientFill(juce::ColourGradient(violet.withAlpha(0.22f + 0.35f * lift), r.getX(), r.getBottom(),
                                           pink.withAlpha(0.28f + 0.40f * lift), r.getRight(), r.getY(), false));
    g.fillRoundedRectangle(r, 10.0f);
    g.setGradientFill(juce::ColourGradient(violet, r.getX(), r.getBottom(), pink, r.getRight(), r.getY(), false));
    g.drawRoundedRectangle(r, 10.0f, 1.5f);
    const auto words = r.removeFromBottom(22.0f).withTrimmedBottom(4.0f);
    drawLogo(g, Logo::omenSigil, r.withTrimmedTop(5.0f).withSizeKeepingCentre(50.0f, 46.0f));
    g.setColour(ivory);
    g.setFont(font(10.5f, true, 0.12f));
    g.drawText("CONJURE", words, juce::Justification::centred, false);
}

StrengthTile::StrengthTile(juce::AudioProcessorValueTreeState& s)
    : attachment(*s.getParameter("conjure"), [this](float v) { value = juce::roundToInt(v); repaint(); })
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("How far CONJURE strays from the sound. SUBTLE: a close relative. BOLD: clearly different. "
               "WILD: anything goes, and arps may change chord. Click to switch.");
    attachment.sendInitialUpdate();
}

void StrengthTile::mouseDown(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu())
        attachment.setValueAsCompleteGesture((float)((value + 1) % 3));
}

void StrengthTile::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(currentTheme().control.brighter(isMouseOver() ? 0.12f : 0.0f));
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(pink.withAlpha(isMouseOver() ? 0.8f : 0.45f));
    g.drawRoundedRectangle(r, 6.0f, 1.0f);
    // One to three dots, then the name.
    static const char* names[] = { "SUBTLE", "BOLD", "WILD" };
    for (int i = 0; i < 3; ++i)
    {
        g.setColour(i <= value ? pink : dim);
        g.fillEllipse(r.getX() + 7.0f + (float)i * 6.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
    }
    g.setColour(ivory);
    g.setFont(font(9.5f, true, 0.06f));
    g.drawText(names[juce::jlimit(0, 2, value)], r.withTrimmedLeft(25.0f).withTrimmedRight(2.0f), juce::Justification::centred, false);
}

LockButton::LockButton(const juce::String& open, const juce::String& closed) : openTip(open), lockedTip(closed)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setLocked(true);
    setLocked(false);
}

void LockButton::setLocked(bool l)
{
    if (locked == l)
        return;
    locked = l;
    setTooltip(locked ? lockedTip : openTip);
    repaint();
}

void LockButton::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    setLocked(!locked);
    if (onChange)
        onChange(locked);
}

void LockButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre(10.0f, 13.0f);
    g.setColour(locked ? pink : isMouseOver() ? ivory : muted.withAlpha(0.5f));
    const auto body = r.withTrimmedTop(6.0f);
    juce::Path shackle;
    const float left = r.getX() + 2.2f, right = r.getRight() - 2.2f, top = r.getY() + (locked ? 0.8f : -0.8f);
    shackle.startNewSubPath(left, body.getY());
    shackle.lineTo(left, top + 3.0f);
    shackle.cubicTo(left, top - 0.6f, right, top - 0.6f, right, top + 3.0f);
    if (locked)
        shackle.lineTo(right, body.getY());
    g.strokePath(shackle, juce::PathStrokeType(1.5f));
    if (locked)
        g.fillRoundedRectangle(body, 1.8f);
    else
        g.drawRoundedRectangle(body.reduced(0.6f), 1.6f, 1.2f);
}

ProphecyButton::ProphecyButton()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Makes a whole transition that belongs together, and plays it: a build, the hit it lands on, a drop under that and a "
               "tail. Close a part's padlock to keep it. Uses the strength next to CONJURE. Undo brings the old pads back.");
}

void ProphecyButton::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || !onClick)
        return;
    glow = 1.0f;
    repaint();
    onClick();
}

void ProphecyButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    const float lift = juce::jmax(glow, isMouseOver() ? 0.35f : 0.0f);
    g.setGradientFill(juce::ColourGradient(violet.withAlpha(0.24f + 0.35f * lift), r.getX(), r.getBottom(),
                                           pink.withAlpha(0.24f + 0.40f * lift), r.getRight(), r.getY(), false));
    g.fillRoundedRectangle(r, 10.0f);
    g.setGradientFill(juce::ColourGradient(violet, r.getX(), r.getBottom(), pink, r.getRight(), r.getY(), false));
    g.drawRoundedRectangle(r, 10.0f, 1.5f);
    // An eye, half closed, that opens on a click.
    const auto eye = juce::Rectangle<float>(r.getX() + 14.0f, r.getY(), 34.0f, r.getHeight()).withSizeKeepingCentre(34.0f, 14.0f + 8.0f * lift);
    juce::Path lids;
    lids.startNewSubPath(eye.getX(), eye.getCentreY());
    lids.quadraticTo(eye.getCentreX(), eye.getY() - eye.getHeight() * 0.5f, eye.getRight(), eye.getCentreY());
    lids.quadraticTo(eye.getCentreX(), eye.getBottom() + eye.getHeight() * 0.5f, eye.getX(), eye.getCentreY());
    g.setColour(ivory);
    g.strokePath(lids, juce::PathStrokeType(1.7f));
    g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f + 3.0f * lift).withCentre(eye.getCentre()));
    g.setFont(font(13.0f, true, 0.16f));
    g.drawText("PROPHECY", r.withTrimmedLeft(52.0f).withTrimmedRight(6.0f), juce::Justification::centred, false);
}

TapeButton::TapeButton()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Everything Omen is playing slows to a stop, like a tape losing power. MIDI note " + noteName(tapeNote));
}

void TapeButton::refresh(bool dying)
{
    // The reels run down along with the sound.
    if (dying && !active) spin = 0.5f;
    if (!dying && !active) return;
    active = dying;
    angle += spin;
    spin = dying ? juce::jmax(0.03f, spin * 0.965f) : 0.0f;
    repaint();
}

void TapeButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const bool hot = active || isMouseOver();
    const auto c = typeColour(Type::swallow);
    g.setColour(currentTheme().control.interpolatedWith(c, active ? 0.35f : hot ? 0.14f : 0.05f));
    g.fillRoundedRectangle(r, 9.0f);
    g.setColour(c.withAlpha(hot ? 1.0f : 0.55f));
    g.drawRoundedRectangle(r, 9.0f, 1.3f);
    for (const float side : { -1.0f, 1.0f })
    {
        const juce::Point<float> centre { r.getCentreX() + side * 17.0f, r.getY() + 19.0f };
        g.setColour(ivory.withAlpha(0.9f));
        g.drawEllipse(juce::Rectangle<float>(22.0f, 22.0f).withCentre(centre), 1.5f);
        for (int i = 0; i < 3; ++i)
        {
            const float a = angle + (float)i * juce::MathConstants<float>::twoPi / 3.0f;
            g.drawLine({ centre, centre.getPointOnCircumference(8.0f, a) }, 1.5f);
        }
    }
    g.setFont(font(10.5f, true, 0.10f));
    g.drawText("TAPE DEATH", r.withTrimmedTop(32.0f), juce::Justification::centred, false);
}

static const char* audioFiles = "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a;*.ogg;*.caf";

SwallowTile::SwallowTile()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("The audio this pad plays. Drop a file on the pad, or click to choose one. Omen uses the first 12 seconds after any silence, "
               "and keeps a copy in your session.");
}

void SwallowTile::mouseUp(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || !onFile || !getLocalBounds().contains(e.getPosition()))
        return;
    chooser = std::make_unique<juce::FileChooser>("Swallow a sound", juce::File(), audioFiles);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<SwallowTile>(this)](const juce::FileChooser& fc)
        {
            if (const auto file = fc.getResult(); safe != nullptr && file != juce::File())
                safe->onFile(file);
        });
}

void SwallowTile::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const auto c = typeColour(Type::swallow);
    g.setColour(currentTheme().control.brighter(isMouseOver() ? 0.12f : 0.0f));
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(c.withAlpha(isMouseOver() ? 0.9f : 0.5f));
    g.drawRoundedRectangle(r, 8.0f, 1.2f);
    g.setColour(name.isEmpty() ? muted : ivory);
    g.setFont(font(12.0f, true, 0.03f));
    g.drawFittedText(name.isEmpty() ? "CHOOSE A FILE..." : name, r.reduced(10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

// ===========================================================================
PageTabs::PageTabs() : accent(arcaneTheme().cyan)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("SOUND: what this pad is made of. WARP: ring modulation, a resonator, frequency shift, crush and wobble.");
}

void PageTabs::mouseDown(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu() && onChange)
        onChange(e.x >= getWidth() / 2 ? 1 : 0);
}

void PageTabs::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(currentTheme().control);
    g.fillRoundedRectangle(r, 8.0f);
    for (int i = 0; i < 2; ++i)
    {
        auto half = r.withWidth(r.getWidth() * 0.5f).translated(i * r.getWidth() * 0.5f, 0.0f).reduced(2.5f);
        if (i == page)
        {
            g.setColour(accent.withAlpha(0.24f));
            g.fillRoundedRectangle(half, 6.0f);
        }
        if (i == 1 && lit)
        {
            g.setColour(pink);
            g.fillEllipse(half.getRight() - 8.0f, half.getY() + 3.0f, 5.0f, 5.0f);
        }
        g.setColour(i == page ? accent.brighter(0.2f) : muted);
        g.setFont(font(10.5f, true, 0.08f));
        g.drawText(i == 0 ? "SOUND" : "WARP", half, juce::Justification::centred, false);
    }
    g.setColour(accent.withAlpha(isMouseOver() ? 0.9f : 0.5f));
    g.drawRoundedRectangle(r, 8.0f, 1.2f);
}

// ===========================================================================
static constexpr int firstOwnItem = 1000;        // menu IDs: built-in sounds from 1, the user's from here

PadControls::PadControls(OmenAudioProcessor& p, int index)
    : processor(p), pad(index),
      type(p.state, padID(index, "Type"), arcaneTheme().cyan),
      length(p.state, padID(index, "Length"), arcaneTheme().cyan),
      shape(p.state, padID(index, "Shape"), arcaneTheme().cyan),
      tune(p.state, padID(index, "Tune"), "TUNE", arcaneTheme().cyan),
      variation(p.state, padID(index, "Variation"), "VARY", arcaneTheme().cyan),
      drive(p.state, padID(index, "Drive"), "DRIVE"),
      filter(p.state, padID(index, "Filter"), "FILTER"),
      space(p.state, padID(index, "Space"), "SPACE"),
      width(p.state, padID(index, "Width"), "WIDTH"),
      level(p.state, padID(index, "Level"), "LEVEL"),
      sub(p.state, padID(index, "Sub"), "SUB"),
      subLength(p.state, padID(index, "SubLength"), "SUB LENGTH"),
      ring(p.state, padID(index, "Ring"), "RING"),
      ringTone(p.state, padID(index, "RingTone"), "RING TONE"),
      reson(p.state, padID(index, "Reson"), "RESON"),
      resonTune(p.state, padID(index, "ResonTune"), "RESON TUNE"),
      shift(p.state, padID(index, "Shift"), "SHIFT"),
      crush(p.state, padID(index, "Crush"), "CRUSH"),
      wobble(p.state, padID(index, "Wobble"), "WOBBLE"),
      wobbleTarget(p.state, padID(index, "WobbleTarget"), arcaneTheme().cyan)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &soundBox, &saveSound, &deleteSound, &type, &length, &tune, &variation, &drive, &filter, &space, &width, &level, &sub, &subLength })
        addAndMakeVisible(c);
    addChildComponent(shape);
    addChildComponent(swallow);
    type.setSameSizeText(true);
    length.setSameSizeText(true);
    addAndMakeVisible(tabs);
    tabs.onChange = [this](int page) { showPage(page == 1); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &ring, &ringTone, &reson, &resonTune, &shift, &crush, &wobble, &wobbleRate, &wobbleTarget })
        addChildComponent(c);
    ring.getSlider().setTooltip("Multiplies the sound by a tone, for metallic, robotic and broken-radio sounds");
    ringTone.getSlider().setTooltip("The tone RING uses. Low: a fast tremble. High: bells and robots");
    reson.getSlider().setTooltip("Rings the sound through a metal tube, tuned to the key");
    resonTune.getSlider().setTooltip("The tube's note, in semitones from the key");
    shift.getSlider().setTooltip("Slides every frequency up or down by the same amount, which puts them out of tune with each other. "
                                 "Double-click for off.");
    for (auto* k : { &shift, &resonTune }) k->getSlider().getProperties().set("fromMiddle", true);
    crush.getSlider().setTooltip("Fewer bits and a lower sample rate, like an old sampler or a dying radio");
    wobble.getSlider().setTooltip("Moves the pitch, filter or volume in time with the song. Whatever rises peaks at full strength.");
    wobbleTarget.setTooltip("What the wobble moves");
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p.state.getParameter(padID(pad, "WobbleRate"))))
        wobbleRate.addItemList(c->choices, 1);
    wobbleRate.setJustificationType(juce::Justification::centred);
    wobbleRate.setTooltip("How long each wobble takes");
    wobbleRateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, padID(pad, "WobbleRate"), wobbleRate);
    warpPage = (bool)p.state.state.getProperty("warpPage", false);
    for (int m = 0; m < numMacros; ++m)
    {
        macros[(size_t)m] = std::make_unique<Knob>(p.state, macroID(pad, m), "");
        addAndMakeVisible(*macros[(size_t)m]);
    }

    soundBox.setJustificationType(juce::Justification::centred);
    soundBox.setTooltip("Put a built-in sound or one of yours on this pad");
    soundBox.onAboutToShow = [this] { processor.rescanOwnSounds(); rebuildSoundList(); };
    soundBox.onChange = [this]
    {
        const int id = soundBox.getSelectedId(), mine = id - firstOwnItem;
        if (juce::isPositiveAndBelow(mine, (int)listedOwn.size()))
            processor.loadOwnSound(pad, listedOwn[(size_t)mine]);
        else if (id > 0)
            processor.loadSound(pad, id - 1);
        shownName.clear();
    };
    saveSound.onClick = [this] { if (onSaveSound) onSaveSound(); };
    deleteSound.onClick = [this] { if (onDeleteSound) onDeleteSound(); };
    rebuildSoundList();
    type.setTooltip("What kind of sound this pad makes");
    shape.setTooltip("Rise: builds to a peak. Hit: strikes and dies away over LENGTH. Hold: lasts as long as you hold it. "
                     "Die: slows to a stop over LENGTH, like a tape losing power.");
    swallow.onFile = [this](const juce::File& f) { if (onSwallow) onSwallow(f); };
    length.setTooltip("Locked to the tempo. Riser: time to the peak. Drop: time to land. "
                      "Arp: how long it builds. "
                      "Atmosphere: sets the fades, and the length when exported. Impacts ignore it (use TAIL).");
    sub.getSlider().setTooltip("Adds clean sub bass on the key note. It skips the drive, filter and reverb and stays mono.");
    subLength.getSlider().setTooltip("How long the sub lasts after the hit, or after the drop lands");
    static const std::pair<const char*, const char*> arpParams[] = {
        { "ArpSynth", "The synth" }, { "ArpPattern", "The order the notes play in" },
        { "ArpChord", "The notes, built on the key" }, { "ArpRate", "The speed it starts at (see SPEED UP)" } };
    for (size_t i = 0; i < arpBoxes.size(); ++i)
    {
        const auto id = padID(pad, arpParams[i].first);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p.state.getParameter(id)))
            arpBoxes[i].addItemList(c->choices, 1);
        arpBoxes[i].setJustificationType(juce::Justification::centred);
        arpBoxes[i].setTooltip(arpParams[i].second);
        addChildComponent(arpBoxes[i]);
        arpAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, id, arpBoxes[i]));
    }
    for (int i = 0; i < numLocks; ++i)        // added last, so they sit on top of their controls
    {
        addAndMakeVisible(locks[(size_t)i]);
        locks[(size_t)i].onChange = [this, i](bool on) { processor.setLocked(pad, i, on); };
    }
    tune.setTooltip("Semitones above or below the key");
    variation.setTooltip("Same settings, different take: changes the random details of the sound");
    drive.getSlider().setTooltip("Distortion");
    filter.getSlider().setTooltip("Rolls off the highs");
    space.getSlider().setTooltip("How much goes to the shared reverb");
    width.getSlider().setTooltip("Stereo width. The lows always stay in the middle.");
    level.getSlider().setTooltip("This pad's volume");

    if (auto* param = p.state.getParameter(padID(pad, "Type")))
    {
        typeWatcher = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) { showType((Type)juce::roundToInt(v), shownShape); });
        typeWatcher->sendInitialUpdate();
    }
    if (auto* param = p.state.getParameter(padID(pad, "Shape")))
    {
        shapeWatcher = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) { showType(shownType, (Shape)juce::roundToInt(v)); });
        shapeWatcher->sendInitialUpdate();
    }
    refresh();
}

void PadControls::rebuildSoundList()
{
    soundBox.clear(juce::dontSendNotification);
    shownName.clear();
    auto* root = soundBox.getRootMenu();
    for (int t = 0; t < numTypes; ++t)
    {
        juce::PopupMenu menu;
        for (size_t i = 0; i < sounds().size(); ++i)
            if ((int)sounds()[i].settings.type == t)
                menu.addItem((int)i + 1, sounds()[i].name);
        root->addSubMenu(pluralName((Type)t), menu);
    }
    listedOwn.clear();
    juce::PopupMenu mine;
    const auto& own = processor.ownSounds();
    for (size_t i = 0; i < own.size(); ++i)
    {
        if (i == 0 || own[i].type != own[i - 1].type)
            mine.addSectionHeader(juce::String(pluralName(own[i].type)).toUpperCase());
        mine.addItem(firstOwnItem + (int)i, own[i].name);
        listedOwn.push_back(own[i].name);
    }
    root->addSeparator();
    root->addSubMenu("Your sounds", mine, !own.empty());
    refresh();                                   // clearing the list cleared the name too
}

juce::Component& PadControls::lockable(int which)
{
    switch (which)
    {
        case lockDrive:     return drive;
        case lockFilter:    return filter;
        case lockSpace:     return space;
        case lockWidth:     return width;
        case lockLevel:     return level;
        case lockSub:       return sub;
        case lockSubLength: return subLength;
        case lockRing:      return ring;
        case lockRingTone:  return ringTone;
        case lockReson:     return reson;
        case lockResonTune: return resonTune;
        case lockShift:     return shift;
        case lockCrush:     return crush;
        case lockWobble:    return wobble;
        case lockWobbleRate:   return wobbleRate;
        case lockWobbleTarget: return wobbleTarget;
        default: break;
    }
    if (which >= lockArpSynth && which <= lockArpRate)
        return arpBoxes[(size_t)(which - lockArpSynth)];
    return *macros[(size_t)(which - lockMacro)];
}

bool PadControls::showsSub() const
{
    PadSettings s;
    s.type = shownType;
    s.shape = shownShape;
    return hasSub(s);
}

void PadControls::showPage(bool warp)
{
    warpPage = warp;
    processor.state.state.setProperty("warpPage", warp, nullptr);
    showType(shownType, shownShape);
    refresh();
}

void PadControls::paint(juce::Graphics& g)
{
    if (!warpPage)
        return;
    useThemeOf(*this);
    g.setFont(font(10.0f, true, 0.18f));
    g.setColour(muted);
    g.drawText("EVERY", wobbleRate.getBounds().translated(0, -24).withHeight(16), juce::Justification::centred, false);
    g.drawText("WOBBLES THE", wobbleTarget.getBounds().translated(0, -24).withHeight(16), juce::Justification::centred, false);
}

void PadControls::showType(Type t, Shape s)
{
    shownType = t;
    shownShape = s;
    const auto c = typeColour(t);
    for (int m = 0; m < numMacros; ++m)
    {
        macros[(size_t)m]->setCaption(macroInfo(t, m).name);
        macros[(size_t)m]->setAccent(c);
        macros[(size_t)m]->getSlider().setTooltip(macroInfo(t, m).tip);
    }
    for (auto* k : { &drive, &filter, &space, &width, &level })
        k->setAccent(c.interpolatedWith(arcaneTheme().ivory, 0.35f));
    type.setAccent(c);
    length.setAccent(c);
    length.setAlpha(t == Type::impact ? 0.45f : 1.0f);
    for (auto* k : { &sub, &subLength })
    {
        k->setAccent(c);
        k->setVisible(showsSub() && !warpPage);
    }
    for (auto& m : macros)
        m->setVisible(!warpPage);
    for (auto* k : { &drive, &filter, &space, &width })
        k->setVisible(!warpPage);
    for (auto* k : { &ring, &ringTone, &reson, &resonTune, &shift, &crush, &wobble })
    {
        k->setAccent(c);
        k->setVisible(warpPage);
    }
    wobbleRate.setVisible(warpPage);
    wobbleTarget.setVisible(warpPage);
    wobbleTarget.setAccent(c);
    tabs.setAccent(c);
    for (auto& b : arpBoxes)
        b.setVisible(t == Type::arp);
    shape.setAccent(c);
    shape.setVisible(hasShape(t));
    swallow.setVisible(t == Type::swallow);
    resized();
    if (onLayoutChanged)
        onLayoutChanged();
    repaint();
}

void PadControls::resized()
{
    if (getWidth() == 0)
        return;
    soundBox.setBounds(20, 18, 152, 36);
    saveSound.setBounds(175, 18, 32, 36);
    deleteSound.setBounds(208, 18, 32, 36);
    type.setBounds(247, 20, getWidth() - 247 - 20, 32);
    length.setBounds(20, 68, 336, 30);
    tabs.setBounds(366, 66, 118, 34);
    variation.setBounds(getWidth() - 20 - 106, 64, 106, 38);
    tune.setBounds(getWidth() - 20 - 106 - 8 - 106, 64, 106, 38);
    const int w = (getWidth() - 40) / numMacros;
    for (int m = 0; m < numMacros; ++m)
        macros[(size_t)m]->setBounds(20 + m * w + (w - 104) / 2, 272, 104, 118);
    // Drops and hits have the two sub knobs in front of the shared ones.
    std::vector<Knob*> row { &drive, &filter, &space, &width, &level };
    if (showsSub())
        row.insert(row.begin(), { &sub, &subLength });
    const int w2 = (getWidth() - 40) / (int)row.size();
    for (int i = 0; i < (int)row.size(); ++i)
        row[(size_t)i]->setBounds(20 + i * w2 + (w2 - 92) / 2, 406, 92, 100);

    Knob* const warps[] { &ring, &ringTone, &reson, &resonTune, &shift, &crush };
    for (int i = 0; i < 6; ++i)
        warps[i]->setBounds(macros[(size_t)i]->getBounds());
    wobble.setBounds(26, 406, 92, 100);
    wobbleRate.setBounds(142, 444, 120, 32);
    wobbleTarget.setBounds(290, 444, 260, 32);
    if (warpPage)
        level.setBounds(getWidth() - 20 - 120, 406, 92, 100);

    const int boxW = (getWidth() - 40 - 92 - 3 * 10) / 4;
    for (int i = 0; i < (int)arpBoxes.size(); ++i)
        arpBoxes[(size_t)i].setBounds(20 + i * (boxW + 10), 112, boxW, 30);

    // Swallowed sounds: the shape, then the audio.
    const int rowW = getWidth() - 40 - 92;
    shape.setBounds(20, 112, 300, 30);
    swallow.setBounds(332, 110, rowW - 312, 34);

    for (int i = 0; i < numLocks; ++i)
    {
        const auto& control = lockable(i);
        const auto b = control.getBounds();
        const bool box = (i >= lockArpSynth && i <= lockArpRate) || i == lockWobbleRate;
        locks[(size_t)i].setBounds(box ? juce::Rectangle<int>(b.getX() + 2, b.getY() + 4, 20, 22)
                                       : i == lockWobbleTarget ? juce::Rectangle<int>(b.getRight() - 22, b.getY() - 26, 22, 22)
                                                               : juce::Rectangle<int>(b.getRight() - 20, b.getY(), 22, 22));
        locks[(size_t)i].setVisible(control.isVisible());
    }
}

juce::Rectangle<int> PadControls::waveArea() const
{
    const int top = shownType == Type::arp || hasShape(shownType) ? 150 : 114;
    return { 20, top, getWidth() - 40 - 92, 260 - top };
}

void PadControls::refresh()
{
    const auto locked = processor.locksFor(pad);
    for (int i = 0; i < numLocks; ++i)
        locks[(size_t)i].setLocked(mage::omen::isLocked(locked, i));
    deleteSound.setEnabled(processor.ownSoundOn(pad) != nullptr);
    const auto now = processor.readSettings().pads[(size_t)pad];
    tabs.show(warpPage ? 1 : 0, now.ring > 0.0f || now.reson > 0.0f || now.crush > 0.0f || now.wobble > 0.0f || std::abs(now.shift) > 0.02f);
    if (shownType == Type::swallow)
        swallow.showClip(processor.clipName(pad));
    const auto name = processor.padName(pad);
    if (name != shownName && !soundBox.isPopupActive())
    {
        shownName = name;
        soundBox.setText(name, juce::dontSendNotification);
    }
}

std::vector<std::pair<juce::Component*, juce::String>> PadControls::learnables()
{
    std::vector<std::pair<juce::Component*, juce::String>> all {
        { &type, padID(pad, "Type") }, { &length, padID(pad, "Length") }, { &tune, padID(pad, "Tune") },
        { &variation, padID(pad, "Variation") }, { &drive, padID(pad, "Drive") }, { &filter, padID(pad, "Filter") },
        { &space, padID(pad, "Space") }, { &width, padID(pad, "Width") }, { &level, padID(pad, "Level") } };
    for (int m = 0; m < numMacros; ++m)
        all.push_back({ macros[(size_t)m].get(), macroID(pad, m) });
    all.push_back({ &sub, padID(pad, "Sub") });
    all.push_back({ &subLength, padID(pad, "SubLength") });
    all.push_back({ &shape, padID(pad, "Shape") });
    const std::pair<juce::Component*, const char*> warps[] {
        { &ring, "Ring" }, { &ringTone, "RingTone" }, { &reson, "Reson" }, { &resonTune, "ResonTune" }, { &shift, "Shift" },
        { &crush, "Crush" }, { &wobble, "Wobble" }, { &wobbleRate, "WobbleRate" }, { &wobbleTarget, "WobbleTarget" } };
    for (const auto& [control, what] : warps)
        all.push_back({ control, padID(pad, what) });
    return all;
}

// ===========================================================================
void Panel::BuildButton::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    const bool hot = isMouseOver() || progress >= 0.0f;
    juce::ColourGradient fill(cyan.withAlpha(hot ? 0.34f : 0.20f), r.getX(), r.getBottom(), pink.withAlpha(hot ? 0.50f : 0.30f), r.getRight(), r.getY(), false);
    g.setGradientFill(fill);
    g.fillRoundedRectangle(r, 12.0f);
    if (progress >= 0.0f)
    {
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(r.withWidth(r.getWidth() * progress).toNearestInt());
        g.setColour(pink.withAlpha(0.45f));
        g.fillRoundedRectangle(r, 12.0f);
    }
    g.setGradientFill(juce::ColourGradient(cyan, r.getX(), r.getY(), pink, r.getRight(), r.getY(), false));
    g.drawRoundedRectangle(r, 12.0f, 1.8f);
    auto in = r.reduced(14.0f, 10.0f);
    auto icon = in.removeFromTop(in.getHeight() * 0.52f).withSizeKeepingCentre(78.0f, 30.0f);
    drawTypeGlyph(g, Type::riser, icon.removeFromLeft(44.0f), ivory);
    drawTypeGlyph(g, Type::impact, icon.removeFromRight(30.0f), ivory);
    g.setColour(ivory);
    g.setFont(font(14.0f, true, 0.16f));
    g.drawText("BUILD & HIT", in, juce::Justification::centred, false);
}

// ===========================================================================
DoomPad::DoomPad(juce::AudioProcessorValueTreeState& s)
    : chaosAttachment(*s.getParameter("chaos"), [this](float v) { chaos = v; repaint(); }, s.undoManager),
      doomAttachment(*s.getParameter("doom"), [this](float v) { doom = v; repaint(); }, s.undoManager)
{
    chaosAttachment.sendInitialUpdate();
    doomAttachment.sendInitialUpdate();
    setTooltip("Drag to change everything Omen plays. Right: wilder. Up: heavier and darker. Double-click: back to normal.");
    setMouseCursor(juce::MouseCursor::CrosshairCursor);
}

void DoomPad::moveTo(juce::Point<float> at)
{
    const auto f = field();
    chaosAttachment.setValueAsPartOfGesture(juce::jlimit(0.0f, 1.0f, (at.x - f.getX()) / f.getWidth()));
    doomAttachment.setValueAsPartOfGesture(juce::jlimit(0.0f, 1.0f, (f.getBottom() - at.y) / f.getHeight()));
}

void DoomPad::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || dragging)
        return;
    dragging = true;
    chaosAttachment.beginGesture();
    doomAttachment.beginGesture();
    if (e.getNumberOfClicks() < 2)
    {
        moveTo(e.position);
        return;
    }
    // Double-click: back to calm.
    chaosAttachment.setValueAsPartOfGesture(0.0f);
    doomAttachment.setValueAsPartOfGesture(0.0f);
    mouseUp(e);
}

void DoomPad::mouseDrag(const juce::MouseEvent& e) { if (dragging) moveTo(e.position); }

void DoomPad::mouseUp(const juce::MouseEvent&)
{
    if (!dragging)
        return;
    dragging = false;
    chaosAttachment.endGesture();
    doomAttachment.endGesture();
    repaint();
}

void DoomPad::refresh(float loudness)
{
    const float target = juce::jlimit(0.0f, 1.0f, loudness * 1.4f), was = glow;
    glow += (target > glow ? 0.6f : 0.12f) * (target - glow);
    if (chaos > 0.001f || std::abs(glow - was) > 0.002f)
    {
        time += 1.0f / 30.0f;
        repaint();
    }
}

void DoomPad::paint(juce::Graphics& g)
{
    useThemeOf(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.0f), f = field();
    const juce::Colour red(0xffff4a4a);
    const auto mood = cyan.interpolatedWith(pink, chaos).interpolatedWith(red, doom * 0.8f);
    juce::Path frame;
    frame.addRoundedRectangle(r, 10.0f);
    {
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(frame);
        g.setColour(juce::Colour(0xff05060c));
        g.fillRect(r);
        juce::ColourGradient heat(red.withAlpha(0.10f + 0.28f * doom), r.getCentreX(), r.getY(), juce::Colours::transparentBlack, r.getCentreX(), r.getBottom(), false);
        g.setGradientFill(heat);
        g.fillRect(r);
        juce::ColourGradient side(pink.withAlpha(0.08f + 0.24f * chaos), r.getRight(), r.getCentreY(), juce::Colours::transparentBlack, r.getX(), r.getCentreY(), false);
        g.setGradientFill(side);
        g.fillRect(r);

        // A grid that buckles with chaos and sags towards the puck with doom.
        const juce::Point<float> puck { f.getX() + chaos * f.getWidth(), f.getBottom() - doom * f.getHeight() };
        const auto bend = [&](float x, float y)
        {
            juce::Point<float> p { f.getX() + x * f.getWidth(), f.getY() + y * f.getHeight() };
            p.x += chaos * 5.0f * std::sin(y * 9.0f + time * 3.1f + x * 4.0f);
            p.y += chaos * 5.0f * std::sin(x * 8.0f - time * 2.3f + y * 5.0f);
            const auto d = puck - p;
            return p + d * (0.55f * doom * std::exp(-(d.x * d.x + d.y * d.y) / 1100.0f));
        };
        juce::Path grid;
        constexpr int lines = 8, steps = 24;
        for (int k = 0; k <= lines; ++k)
            for (int way = 0; way < 2; ++way)
                for (int i = 0; i <= steps; ++i)
                {
                    const float a = (float)k / lines, b = (float)i / steps;
                    const auto p = way == 0 ? bend(a, b) : bend(b, a);
                    i == 0 ? grid.startNewSubPath(p) : grid.lineTo(p);
                }
        g.setColour(mood.withAlpha(0.20f + 0.25f * glow));
        g.strokePath(grid, juce::PathStrokeType(1.0f));

        g.setFont(font(9.0f, true, 0.18f));
        g.setColour(ivory.withAlpha(0.35f + 0.4f * (1.0f - juce::jmax(chaos, doom))));
        g.drawText("CALM", f.reduced(14.0f, 3.0f), juce::Justification::bottomLeft, false);
        g.setColour(ivory.withAlpha(0.55f + 0.45f * chaos));
        g.drawText("CHAOS", f.reduced(5.0f, 3.0f), juce::Justification::bottomRight, false);
        g.setColour(ivory.withAlpha(0.55f + 0.45f * doom));
        g.drawText("DOOM", f.reduced(5.0f, 3.0f), juce::Justification::topLeft, false);

        const float size = 7.0f + 2.0f * glow, halo = 20.0f + 16.0f * glow + (dragging ? 6.0f : 0.0f);
        g.setGradientFill(juce::ColourGradient(mood.withAlpha(0.55f), puck, mood.withAlpha(0.0f), puck.translated(halo, 0.0f), true));
        g.fillEllipse(juce::Rectangle<float>(halo * 2.0f, halo * 2.0f).withCentre(puck));
        g.setColour(juce::Colour(0xff05060c));
        g.fillEllipse(juce::Rectangle<float>(size * 2.0f, size * 2.0f).withCentre(puck));
        g.setColour(ivory);
        g.drawEllipse(juce::Rectangle<float>(size * 2.0f, size * 2.0f).withCentre(puck), 2.0f);
        g.setColour(mood);
        g.fillEllipse(juce::Rectangle<float>(size * 0.9f, size * 0.9f).withCentre(puck));
    }
    g.setColour(mood.withAlpha(isMouseOver() || dragging ? 0.9f : 0.45f));
    g.strokePath(frame, juce::PathStrokeType(1.2f));
}

Panel::Panel(OmenAudioProcessor& p, bool isStandalone)
    : processor(p), standalone(isStandalone), wave(p),
      exportPad(p, "DRAG\nTO DAW", [this] { return selected; }),
      exportBuild(p, "DRAG TO DAW", [] { return buildTake; }),
      strength(p.state),
      doomPad(p.state),
      key(p.state, "key", "KEY", arcaneTheme().cyan),
      tempo(p.state, "tempo", "TEMPO", arcaneTheme().cyan),
      spaceSize(p.state, "spaceSize", "SIZE", arcaneTheme().blue),
      spaceTone(p.state, "spaceTone", "TONE", arcaneTheme().blue),
      output(p.state, "output", "OUTPUT", arcaneTheme().ivory),
      meter(true, arcaneTheme().cyan, arcaneTheme().pink)
{
    useTheme(getTheme());
    for (int i = 0; i < numPads; ++i)
    {
        pads[(size_t)i] = std::make_unique<PadButton>(p, i);
        pads[(size_t)i]->onSelect = [this, i] { selectPad(i); };
        addAndMakeVisible(*pads[(size_t)i]);
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &wave, &conjure, &strength, &exportPad, &exportBuild, &build, &prophecy, &tape, &doomPad, &stop, &buildPad, &key, &tempo, &spaceSize, &spaceTone, &output, &meter,
             &presetBox, &prevPreset, &nextPreset, &savePreset, &deletePreset, &undo, &redo })
        addAndMakeVisible(c);

    conjure.onClick = [this] { processor.conjurePad(selected); };
    build.setTooltip("Plays the build pad; the hit pads land exactly on its peak. MIDI note " + noteName(buildNote));
    build.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    build.onClick = [this] { processor.playBuild(); };
    prophecy.onClick = [this] { processor.prophesy(); };
    tape.onClick = [this] { processor.playTapeDeath(); };
    stop.setTooltip("Stop everything, reverb included");
    stop.onClick = [this] { processor.stopAll(); };
    key.setTooltip("The song's key. Risers climb into it, drops land on it, atmospheres sit on it. Kits don't change it.");
    tempo.setTooltip("Tempo. In a DAW this follows the song.");
    spaceSize.getSlider().setTooltip("Reverb size and length (shared by all pads)");
    spaceTone.getSlider().setTooltip("Reverb from dark to bright");
    output.getSlider().setTooltip("Overall volume");

    const auto attachBox = [&](juce::ComboBox& box, const juce::String& id, const juce::String& tip)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p.state.getParameter(id)))
            for (int i = 0; i < c->choices.size(); ++i)
                box.addItem(c->choices[i].replace("Pad ", ""), i + 1);       // there's only room for the number
        box.setJustificationType(juce::Justification::centred);
        box.setTooltip(tip);
        addAndMakeVisible(box);
        comboAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, id, box));
    };
    attachBox(buildPad, "buildPad", "The pad that builds. Its LENGTH sets when the hits land.");
    for (int h = 0; h < numHits; ++h)
        attachBox(hits[(size_t)h], hitID(h), h == 0 ? "A pad that lands on the peak (PROPHECY puts the impact here)"
                                               : h == 1 ? "A pad that lands on the peak (PROPHECY puts the sub drop here)"
                                                        : "A pad that lands on the peak (PROPHECY puts the tail here)");
    attachBox(stutter, "stutter", "Chops the end of the build into repeats that get faster and faster. Choose how long before the end it starts.");
    attachBox(silence, "silence", "Dead silence just before the hits, reverb and all. The build peaks where the silence starts.");
    attachBox(tapeLength, "tapeLength", "How long tape death takes to stop, from this button or in Build & Hit (8 seconds at most)");
    attachBox(tapeBuild, "tapeBuild", "Tape death in Build & Hit. Into Hit: the build slows to a stop just as the hits land. "
                                      "On Hit: the hits land, then everything slows to a stop. The box under TAPE DEATH sets how long it takes.");
    for (int role = 0; role < numRoles; ++role)
    {
        static const char* parts[numRoles] = { "build", "impact", "drop", "tail" };
        const juce::String part { parts[role] };
        auto& k = keep[(size_t)role];
        k = std::make_unique<LockButton>("Click to keep this " + part + " when you use PROPHECY",
                                         "PROPHECY leaves the " + part + " alone. Click to let it change.");
        k->onChange = [this, role](bool on) { processor.setPartKept(role, on); };
        addAndMakeVisible(*k);
    }

    presetBox.setJustificationType(juce::Justification::centred);
    presetBox.setTooltip("Kits: all eight pads, the space and Build & Hit");
    presetBox.onAboutToShow = [this] { rebuildPresetList(); };
    presetBox.onChange = [this]
    {
        if (const int id = presetBox.getSelectedId(); id > 0)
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
            "Delete kit", "Delete \"" + name + "\"? This cannot be undone.", "Delete", "Cancel", this);
        const juce::Component::SafePointer<Panel> safe(this);       // made out here, because Microsoft's compiler gets `this` wrong in the capture
        juce::AlertWindow::showAsync(options, [safe, name](int result)
        {
            if (safe != nullptr && result == 1)
                safe->processor.presets.deleteUserPreset(name);
        });
    };
    undo.onClick = [this] { processor.undoManager.undo(); };
    redo.onClick = [this] { processor.undoManager.redo(); };
    rebuildPresetList();
    selected = -1;
    selectPad(juce::jlimit(0, numPads - 1, (int)p.state.state.getProperty("selectedPad", 0)));
    setWantsKeyboardFocus(standalone);
    refresh();
}

void Panel::selectPad(int pad)
{
    if (pad == selected)
        return;
    selected = pad;
    processor.state.state.setProperty("selectedPad", pad, nullptr);
    for (int i = 0; i < numPads; ++i)
        pads[(size_t)i]->setSelected(i == pad);
    learnables.clear();
    controls = std::make_unique<PadControls>(processor, pad);
    addAndMakeVisible(*controls);
    controls->setBounds(controlArea());
    controls->toBack();
    controls->onLayoutChanged = [this] { placeWave(); };
    controls->onSaveSound = [this, pad] { saveSoundDialog(pad); };
    controls->onDeleteSound = [this, pad] { deleteSoundDialog(pad); };
    controls->onSwallow = [this, pad](const juce::File& f) { swallowFile(pad, f); };
    placeWave();
    wave.setPad(pad);
    collectLearnables();
    repaint();
}

int Panel::padUnder(int x, int y) const
{
    for (int i = 0; i < numPads; ++i)
        if (pads[(size_t)i]->getBounds().contains(x, y))
            return i;
    return selected;
}

void Panel::showDropTarget(int pad)
{
    for (int i = 0; i < numPads; ++i)
        pads[(size_t)i]->setDropTarget(i == pad);
}

bool Panel::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File::createFileWithoutCheckingPath(f).hasFileExtension(juce::String(audioFiles).removeCharacters("*.")))
            return true;
    return false;
}

void Panel::fileDragMove(const juce::StringArray&, int x, int y) { showDropTarget(padUnder(x, y)); }

void Panel::filesDropped(const juce::StringArray& files, int x, int y)
{
    showDropTarget(-1);
    for (const auto& f : files)
        if (isInterestedInFileDrag({ f }))
        {
            const int pad = padUnder(x, y);
            selectPad(pad);
            swallowFile(pad, juce::File(f));
            return;
        }
}

void Panel::swallowFile(int pad, const juce::File& file)
{
    if (const auto problem = processor.swallowFile(pad, file); problem.isNotEmpty())
        juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
            "Couldn't swallow that", problem), nullptr);
}

void Panel::placeWave()
{
    if (controls != nullptr && controls->getWidth() > 0)
        wave.setBounds(controls->waveArea() + controls->getPosition());
}

void Panel::collectLearnables()
{
    for (auto* c : std::initializer_list<juce::Component*> { &key, &spaceSize, &spaceTone, &output, &doomPad })
        c->removeMouseListener(this);
    learnables = controls->learnables();
    learnables.push_back({ &key, "key" });
    learnables.push_back({ &spaceSize, "spaceSize" });
    learnables.push_back({ &spaceTone, "spaceTone" });
    learnables.push_back({ &output, "output" });
    learnables.push_back({ &doomPad, "chaos" });        // right-clicking it offers both
    learnables.push_back({ &doomPad, "doom" });
    for (auto& [control, id] : learnables)
        control->addMouseListener(this, true);
}

void Panel::resized()
{
    undo.setBounds(330, 37, 38, 38);
    redo.setBounds(372, 37, 38, 38);
    prevPreset.setBounds(432, 36, 40, 40);
    presetBox.setBounds(478, 36, 230, 40);
    nextPreset.setBounds(714, 36, 40, 40);
    savePreset.setBounds(766, 36, 40, 40);
    deletePreset.setBounds(812, 36, 40, 40);
    key.setBounds(880, 35, 122, 42);
    tempo.setBounds(1012, 35, 130, 42);

    const auto pa = padArea();
    const int gap = 12, pw = (pa.getWidth() - gap) / 2, ph = (pa.getHeight() - 3 * gap) / 4;
    for (int i = 0; i < numPads; ++i)
        pads[(size_t)i]->setBounds(pa.getX() + (i % 2) * (pw + gap), pa.getY() + (i / 2) * (ph + gap), pw, ph);

    const auto ca = controlArea();
    if (controls != nullptr)
        controls->setBounds(ca);
    placeWave();
    const int cx = ca.getRight() - 20 - 80, cy = ca.getY() + 114;
    conjure.setBounds(cx, cy, 80, 76);
    strength.setBounds(cx, cy + 80, 80, 20);
    exportPad.setBounds(cx, cy + 106, 80, 40);

    const auto ba = buildArea();
    build.setBounds(ba.getX() + 16, ba.getY() + 16, 190, 98);
    prophecy.setBounds(ba.getX() + 16, ba.getY() + 122, 190, 48);
    const int bx = ba.getX() + 224, by = ba.getY() + 34, bw = 80;
    buildPad.setBounds(bx, by, bw, 32);
    for (int h = 0; h < numHits; ++h)
        hits[(size_t)h].setBounds(bx + bw + 26 + h * (bw + 8), by, bw, 32);
    for (int role = 0; role < numRoles; ++role)
    {
        const auto b = (role == roleBuild ? buildPad : hits[(size_t)(role - 1)]).getBounds();
        keep[(size_t)role]->setBounds(b.getX() + 1, b.getY() + 5, 20, 22);
    }
    stutter.setBounds(bx, ba.getY() + 94, 114, 32);
    tapeBuild.setBounds(bx + 124, ba.getY() + 94, 114, 32);
    silence.setBounds(bx + 248, ba.getY() + 94, 114, 32);
    exportBuild.setBounds(bx, ba.getBottom() - 16 - 30, 362, 30);
    const int sx = ba.getRight() - 16 - 116;
    tape.setBounds(sx, ba.getY() + 16, 116, 58);
    tapeLength.setBounds(sx, ba.getY() + 80, 116, 30);
    stop.setBounds(sx, ba.getY() + 122, 116, 48);

    const auto sa = spaceArea();
    spaceSize.setBounds(sa.getX() + 12, sa.getY() + 28, 72, 74);
    spaceTone.setBounds(sa.getX() + 88, sa.getY() + 28, 72, 74);
    output.setBounds(sa.getX() + 12, sa.getY() + 104, 72, 74);
    meter.setBounds(sa.getX() + 117, sa.getY() + 108, 14, 66);
    doomPad.setBounds(doomArea().reduced(13));
}

void Panel::paint(juce::Graphics& g)
{
    useTheme(getTheme());
    const auto& t = getTheme();
    g.fillAll(bg);
    juce::ColourGradient aura(cyan.withAlpha(0.06f), 0.0f, 0.0f, pink.withAlpha(0.08f), (float)designWidth, (float)designHeight, false);
    aura.addColour(0.5, violet.withAlpha(0.06f));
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
    drawLogo(g, Logo::omenSigil, { 136.0f, 29.0f, 56.0f, 54.0f });
    g.setColour(ivory);
    g.setFont(font(22.0f, true, 0.3f));
    g.drawText("OMEN", juce::Rectangle<float>(198.0f, 30.0f, 130.0f, 30.0f), juce::Justification::centredLeft, false);
    g.setColour(muted);
    g.setFont(font(9.5f, true, 0.2f));
    g.drawText("CINEMATIC FX", juce::Rectangle<float>(199.0f, 60.0f, 130.0f, 14.0f), juce::Justification::centredLeft, false);

    if (shownTempo.isNotEmpty())
    {
        const auto r = tempo.getBounds().toFloat().reduced(1.0f);
        g.setColour(dim.withAlpha(0.7f));
        g.drawRoundedRectangle(r, 7.0f, 1.0f);
        g.setColour(muted);
        g.setFont(font(9.2f, true, 0.14f));
        g.drawText("SONG TEMPO", r.withHeight(20.0f).translated(0.0f, 2.0f), juce::Justification::centred, false);
        g.setColour(ivory);
        g.setFont(font(15.0f, true));
        g.drawText(shownTempo, r.withTrimmedTop(18.0f), juce::Justification::centred, false);
    }

    const auto type = processor.readSettings().pads[(size_t)juce::jmax(0, selected)].type;
    drawPanel(g, controlArea().toFloat(), typeColour(type), 16.0f);
    drawPanel(g, buildArea().toFloat(), pink, 16.0f);
    drawPanel(g, doomArea().toFloat(), violet, 16.0f);
    drawPanel(g, spaceArea().toFloat(), blue, 16.0f);

    // Line between a sound's own knobs and the ones every type shares.
    const auto ca = controlArea().toFloat();
    g.setColour(t.divider);
    g.fillRect(ca.getX() + 24.0f, ca.getY() + 398.0f, ca.getWidth() - 48.0f, 1.0f);

    const auto ba = buildArea();
    g.setFont(font(10.0f, true, 0.18f));
    g.setColour(muted);
    const auto label = [&](const juce::String& s, int x, int w, int y)
    { g.drawText(s, juce::Rectangle<int>(x, ba.getY() + y, w, 16), juce::Justification::centred, false); };
    label("BUILD PAD", buildPad.getX() - 10, 100, 16);
    label("THEN LAND ON PADS", hits[0].getX(), hits[2].getRight() - hits[0].getX(), 16);
    label("STUTTER", stutter.getX(), stutter.getWidth(), 76);
    label("TAPE DEATH", tapeBuild.getX(), tapeBuild.getWidth(), 76);
    label("SILENCE", silence.getX(), silence.getWidth(), 76);
    g.setColour(pink);
    const float ax = (float)buildPad.getRight() + 7.0f, ay = (float)buildPad.getBounds().getCentreY();
    g.drawArrow({ ax, ay, ax + 13.0f, ay }, 1.6f, 7.0f, 6.0f);

    const auto sa = spaceArea();
    g.setColour(blue);
    g.setFont(font(11.0f, true, 0.24f));
    g.drawText("SPACE", juce::Rectangle<int>(sa.getX(), sa.getY() + 13, sa.getWidth(), 14), juce::Justification::centred, false);
}

void Panel::refresh()
{
    const bool slow = ++tick % 5 == 1;       // names and the modified marker don't need 30 Hz
    for (auto& p : pads)
        p->refresh(slow);
    wave.refresh();
    conjure.refresh();
    prophecy.refresh();
    tape.refresh(processor.tapeDying.load());
    build.setProgress(processor.buildProgress.load());
    meter.setLevel(processor.outputPeak.load());
    doomPad.refresh(processor.outputPeak.load());
    if (slow)
    {
        controls->refresh();
        const auto kept = processor.keptParts();
        for (int role = 0; role < numRoles; ++role)
            keep[(size_t)role]->setLocked(mage::omen::isLocked(kept, role));
        const auto name = processor.presets.getCurrentName();
        const bool modified = processor.presets.isModified();
        if (name != shownPreset || modified != shownModified)
        {
            shownPreset = name;
            shownModified = modified;
            presetBox.setText(modified ? name + " *" : name, juce::dontSendNotification);
            deletePreset.setEnabled(!processor.presets.isFactory(name));
        }
        undo.setEnabled(processor.undoManager.canUndo());
        redo.setEnabled(processor.undoManager.canRedo());

        // With a host, its tempo is shown in place of the control.
        const auto hostText = processor.hasHostTempo() ? juce::String(processor.currentTransport().bpm, 1) : juce::String();
        if (hostText != shownTempo)
        {
            shownTempo = hostText;
            tempo.setVisible(hostText.isEmpty());
            repaint(tempo.getBounds());
        }
    }
    updateMidiHighlight();
}

// Standalone app: the computer keyboard plays the pads.
bool Panel::keyStateChanged(bool)
{
    if (!standalone)
        return false;
    bool used = false;
    for (int i = 0; i < (int)keyDown.size(); ++i)
    {
        const int code = i < numPads ? '1' + i : i == numPads ? juce::KeyPress::spaceKey : i == numPads + 1 ? (int)juce::KeyPress::escapeKey : (int)'T';
        const bool down = juce::KeyPress::isKeyCurrentlyDown(code);
        if (down == keyDown[(size_t)i])
            continue;
        keyDown[(size_t)i] = down;
        used = true;
        if (i < numPads)
        {
            if (down) { selectPad(i); processor.playPad(i); }
            else      processor.releasePad(i);
        }
        else if (down)
            i == numPads ? processor.playBuild() : i == numPads + 1 ? processor.stopAll() : processor.playTapeDeath();
    }
    return used;
}

bool Panel::keyPressed(const juce::KeyPress& k)
{
    // Claimed here so macOS doesn't beep; keyStateChanged does the work.
    const int c = k.getKeyCode();
    return standalone && !k.getModifiers().isCommandDown()
        && ((c >= '1' && c < '1' + numPads) || c == juce::KeyPress::spaceKey || c == juce::KeyPress::escapeKey || c == 'T' || c == 't');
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
            presetBox.addSectionHeading("YOURS");
        }
        presetBox.addItem(names[n], n + 1);
    }
    presetBox.setSelectedId(pm.getCurrentIndex() + 1, juce::dontSendNotification);
}

void Panel::askForName(const juce::String& title, const juce::String& question, const juce::String& suggestion,
                       std::function<void(Panel&, const juce::String&)> onSave)
{
    saveDialog = std::make_unique<juce::AlertWindow>(title, question, juce::MessageBoxIconType::NoIcon, this);
    saveDialog->setLookAndFeel(&getLookAndFeel());
    saveDialog->addTextEditor("name", suggestion);
    saveDialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    saveDialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    saveDialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<Panel>(this), save = std::move(onSave)](int result)
        {
            if (safe == nullptr || safe->saveDialog == nullptr)
                return;
            const auto name = safe->saveDialog->getTextEditorContents("name");
            if (result == 1)
                save(*safe, name);
            juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->saveDialog.reset(); });
        }), false);
}

void Panel::savePresetDialog()
{
    const auto current = processor.presets.getCurrentName();
    askForName("Save Kit", "Name your kit:", processor.presets.isFactory(current) ? current + " (edit)" : current,
        [](Panel& panel, const juce::String& name)
        {
            if (!panel.processor.presets.saveUserPreset(name))
                juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
                    "Couldn't save the kit", "Choose a name that isn't empty and isn't a built-in kit's name."), nullptr);
        });
}

void Panel::saveSoundDialog(int pad)
{
    auto suggestion = processor.padName(pad).upToLastOccurrenceOf(" *", false, false);
    if (OmenAudioProcessor::cleanSoundName(suggestion).isEmpty())
        suggestion << " (edit)";                // a built-in sound's name
    askForName("Save Sound", "Name your sound:", suggestion, [pad](Panel& panel, const juce::String& typed)
    {
        const auto save = [safe = juce::Component::SafePointer<Panel>(&panel), pad, typed]
        {
            if (safe != nullptr && !safe->processor.saveOwnSound(pad, typed))
                juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::WarningIcon,
                    "Couldn't save the sound", "Choose a name that isn't empty and isn't a built-in sound's name."), nullptr);
        };
        // Saving over the pad's own sound is an update. Anything else with that name gets a warning.
        auto& p = panel.processor;
        p.rescanOwnSounds();
        const auto* existing = p.findOwnSound(OmenAudioProcessor::cleanSoundName(typed));
        if (existing == nullptr || existing == p.ownSoundOn(pad))
        {
            save();
            return;
        }
        juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,
            "Replace sound", "You already have a sound called \"" + existing->name + "\". Replace it?", "Replace", "Cancel", &panel),
            [save](int result) { if (result == 1) save(); });
    });
}

void Panel::deleteSoundDialog(int pad)
{
    const auto* sound = processor.ownSoundOn(pad);
    if (sound == nullptr)
        return;
    juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,
        "Delete sound", "Delete \"" + sound->name + "\" from your list? This cannot be undone. Pads and kits that use it keep it.",
        "Delete", "Cancel", this),
        [safe = juce::Component::SafePointer<Panel>(this), name = sound->name](int result)
        {
            if (safe != nullptr && result == 1)
                safe->processor.deleteOwnSound(name);
        });
}

// ---------------------------------------------------------------------------
// MIDI Learn (same as the other MAGE plugins: right-click a control).
void Panel::mouseDown(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu())
        return;
    for (auto* c = e.originalComponent; c != nullptr && c != this; c = c->getParentComponent())
        for (auto& [control, id] : learnables)
            if (control == c)
            {
                if (c == &doomPad) showDoomMenu();
                else               showMidiMenu(*control, id);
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

// The doom pad is two controls in one.
void Panel::showDoomMenu()
{
    auto& learn = processor.midiLearn;
    static const juce::String ids[2] { "chaos", "doom" }, names[2] { "CHAOS (left - right)", "DOOM (up - down)" };
    juce::PopupMenu menu;
    for (int i = 0; i < 2; ++i)
    {
        const int cc = learn.getCCFor(ids[i]);
        menu.addSectionHeader(names[i] + (cc >= 0 ? "  -  MIDI CC " + juce::String(cc) : juce::String()));
        if (learn.getLearningParam() == ids[i])
            menu.addItem(1, "Cancel MIDI Learn");
        else
            menu.addItem(2 + i, cc >= 0 ? "Re-learn MIDI" : "MIDI Learn");
        menu.addItem(4 + i, "Clear MIDI", cc >= 0);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&doomPad),
        [safe = juce::Component::SafePointer<Panel>(this)](int result)
        {
            if (safe == nullptr || result == 0)
                return;
            auto& ml = safe->processor.midiLearn;
            if (result == 1)     ml.cancelLearning();
            else if (result < 4) ml.startLearning(ids[result - 2]);
            else                 { ml.clear(ids[result - 4]); ml.saveAsDefault(); }
            safe->updateMidiHighlight();
        });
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
} // namespace omenui

// ===========================================================================
OmenEditor::OmenEditor(OmenAudioProcessor& p)
    : AudioProcessorEditor(p), omen(p), panel(p, p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
{
    using omenui::Panel;
    lookAndFeel.applyTheme(arcaneTheme());
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(panel);
    // Read first: setting the limits resizes the window, and that saves its size.
    const int w = juce::jlimit(826, 2360, (int)p.state.state.getProperty("uiWidth", 1180));
    setResizable(true, true);
    setResizeLimits(826, 595, 2360, 1700);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio((double)Panel::designWidth / Panel::designHeight);
    setSize(w, juce::roundToInt(w * (double)Panel::designHeight / Panel::designWidth));
    startTimerHz(30);
}

OmenEditor::~OmenEditor() { setLookAndFeel(nullptr); }

void OmenEditor::paint(juce::Graphics& g)
{
    useTheme(arcaneTheme());
    g.fillAll(bg);
}

void OmenEditor::resized()
{
    using omenui::Panel;
    const float scale = juce::jmin((float)getWidth() / Panel::designWidth, (float)getHeight() / Panel::designHeight);
    const float ox = ((float)getWidth() - Panel::designWidth * scale) * 0.5f;
    const float oy = ((float)getHeight() - Panel::designHeight * scale) * 0.5f;
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale).translated(ox, oy));
    omen.state.state.setProperty("uiWidth", getWidth(), nullptr);
}

void OmenEditor::timerCallback() { panel.refresh(); }
