#pragma once
#include "familiar/FamiliarTracker.h"

// The Familiar's voice: a synth with four layers that plays whatever the tracker hears.
// No JUCE, and no allocation once prepared.
namespace mage::familiar
{
enum Layer { sub, growl, strings, haunt, numLayers };

// Where a layer plays, against the guitar (saved by number: only add to the end).
constexpr int intervals[] = { -24, -12, 0, 7, 12, 19, 24 };
constexpr int numIntervals = 7;

struct LayerSettings { bool on = true; float level = 0.7f, tone = 0.5f; int interval = 2; };

struct Settings
{
    std::array<LayerSettings, numLayers> layers;
    float leash = 0.8f;             // 0: every note exactly on pitch, 1: follows bends and vibrato all the way
    float hunger = 0.6f;            // how much picking harder opens it up
    float glideMs = 5.0f, lingerMs = 80.0f;
    float drive = 0.3f;
    float wakeDb = -50.0f;          // the guitar has to be louder than this
    float guitar = 1.0f, familiar = 0.5f;       // gains
    bool mix = false;               // hold the guitar back so the synth starts exactly with the pick
};

inline double mixOf(double a, double b, double t) { return a + (b - a) * t; }

struct Saw
{
    double phase = 0.0;
    double tick(double inc)
    {
        phase += inc;
        if (phase >= 1.0) phase -= 1.0;
        double v = 2.0 * phase - 1.0;
        if (phase < inc)             { const double t = phase / inc; v -= t + t - t * t - 1.0; }
        else if (phase > 1.0 - inc)  { const double t = (phase - 1.0) / inc; v -= t * t + t + t + 1.0; }
        return v;
    }
};

struct Filter
{
    double g = 0.1, k = 1.4, a = 0.8, s1 = 0.0, s2 = 0.0, lp = 0.0, bp = 0.0, hp = 0.0;
    void set(double hz, double q, double sr)
    {
        g = std::tan(pi * std::min(hz, sr * 0.45) / sr);
        k = 1.0 / q;
        a = 1.0 / (1.0 + g * (g + k));
    }
    void tick(double x)
    {
        hp = (x - (g + k) * s1 - s2) * a;
        bp = g * hp + s1;
        s1 = g * hp + bp;
        lp = g * bp + s2;
        s2 = g * bp + lp;
    }
    void clear() { s1 = s2 = lp = bp = hp = 0.0; }
};

class Engine
{
public:
    // How far MIX holds everything back: long enough for the tracker's last look at a new note.
    static int latencyFor(double sampleRate) { return (int)std::lround(0.064 * sampleRate); }

    void prepare(double sampleRate, int lowestNote)
    {
        sr = sampleRate;
        tracker.prepare(sr, lowestNote);
        delay = latencyFor(sr);
        for (auto* b : { &heldL, &heldR, &heldLevel, &heldBend }) b->assign((size_t)delay, 0.0f);
        reset();
    }

    void reset()
    {
        tracker.reset();
        for (auto* b : { &heldL, &heldR, &heldLevel, &heldBend }) std::fill(b->begin(), b->end(), 0.0f);
        at = 0;
        time = 0;
        first = last = 0;
        pitch = target = 40.0;
        note = -1;
        chord = false;
        level = body = bite = burst = swell = ping = fifth = bent = fed = 0.0;
        strength = 0.6;
        waiting = false;
        fresh = true;
        quiet = true;
        for (auto& f : filters) f.clear();
        for (auto& f : partialPhase) f = 0.0;
        for (int i = 0; i < numSaws; ++i) saws[i].phase = std::fmod(i * 0.381966, 1.0);
        subPhase = lfo = growlPhase = 0.0;
        rng = 0x2545f491u;
        dcL = dcR = dcInL = dcInR = 0.0;
        wasMix = -1;
        sinceControl = 0;
    }

    // `listen` is what to follow; L and R are the guitar, replaced by guitar and familiar together.
    // R may be null.
    void process(const float* listen, float* L, float* R, int n, const Settings& s)
    {
        tracker.wake = std::pow(10.0, s.wakeDb / 20.0);
        if (wasMix != (int)s.mix)
        {
            if (wasMix >= 0) { first = last = 0; note = -1; level = 0.0; for (auto* b : { &heldL, &heldR, &heldLevel, &heldBend }) std::fill(b->begin(), b->end(), 0.0f); }
            wasMix = (int)s.mix;
        }
        for (int i = 0; i < n; ++i)
        {
            if (tracker.tick(listen[i])) hear(s.mix);
            double gl = L[i], gr = R != nullptr ? R[i] : L[i], heard = tracker.level, bend = tracker.bend;
            // How loud the guitar is against how loud it gets, so the synth doesn't care about the interface's gain.
            const double loud = std::max(tracker.loudest, tracker.wake * 4.0);
            heard = heard < tracker.wake * 0.5 ? 0.0 : heard / loud;
            if (s.mix)
            {
                const auto swap = [this](std::vector<float>& b, double& v) { const float was = b[(size_t)at]; b[(size_t)at] = (float)v; v = was; };
                swap(heldL, gl); swap(heldR, gr); swap(heldLevel, heard); swap(heldBend, bend);
                if (++at >= delay) at = 0;
                while (first != last && events[(size_t)(first % numEvents)].time + delay <= time) { begin(events[(size_t)(first % numEvents)]); ++first; }
            }
            ++time;
            if (--sinceControl <= 0) { sinceControl = 16; control(s); }
            double l = 0.0, r = 0.0;
            voice(heard, bend, s, l, r);
            guitarNow += (s.guitar - guitarNow) * smooth;
            familiarNow += (s.familiar - familiarNow) * smooth;
            if (fresh) { guitarNow = s.guitar; familiarNow = s.familiar; fresh = false; }
            if (R != nullptr)
            {
                L[i] = (float)(gl * guitarNow + l * familiarNow);
                R[i] = (float)(gr * guitarNow + r * familiarNow);
            }
            else
                L[i] = (float)(gl * guitarNow + (l + r) * 0.5 * familiarNow);
        }
    }

    // For the window.
    int heardNote() const   { return tracker.level > tracker.wake * 0.5 ? tracker.now.note : -1; }
    bool heardChord() const { return tracker.now.chord; }
    double heardSure() const { return tracker.now.sure; }
    double energy() const   { return level; }
    int picks() const       { return pickCount; }

private:
    static constexpr int numSaws = 24, numEvents = 64, numPartials = 7;
    struct Event { long long time = 0; int note = -1; bool chord = false, pick = true; double strength = 0.6; };

    void hear(bool mix)
    {
        if (tracker.onset) ++pickCount;
        if (mix)
        {
            if (tracker.onset)
            {
                started = last;
                push({ time - (long long)(0.001 * sr), -1, false, true, 0.6 });
                hasStarted = true;
            }
            if (!tracker.changed) return;
            // A note's answers are written over each other until it's time to play it.
            if (hasStarted && started >= first && tracker.msSinceOnset() < 62.0)
            {
                auto& e = events[(size_t)(started % numEvents)];
                e.note = tracker.now.note;
                e.chord = tracker.now.chord;
                e.strength = hit();
            }
            else
                push({ time - (long long)(0.045 * sr), tracker.now.note, tracker.now.chord, tracker.msSinceOnset() < 62.0, hit() });
            return;
        }
        // LIVE: the pick is heard at once, the note when it's known.
        if (tracker.onset)
        {
            burst = 1.0;
            waiting = true;
        }
        if (tracker.changed)
            begin({ time, tracker.now.note, tracker.now.chord, waiting, hit() });
    }

    double hit() const { return std::min(1.0, tracker.peakLevel() / std::max(tracker.loudest, tracker.wake * 4.0)); }

    void push(const Event& e)
    {
        if (last - first >= numEvents) return;
        events[(size_t)(last % numEvents)] = e;
        ++last;
    }

    void begin(const Event& e)
    {
        waiting = false;
        if (e.note < 0) { if (e.pick) bite = std::max(bite, 0.5); return; }       // a scrape with no note in it
        const bool asleep = level < 0.002 || note < 0;
        note = e.note;
        chord = e.chord;
        target = note;
        if (asleep) { pitch = target; fifth = chord ? 1.0 : 0.0; swell = 0.0; }
        if (e.pick)
        {
            strength = e.strength;
            bite = 1.0;
            ping = 1.0;
            swell *= 0.55;
        }
    }

    double random() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (double)rng / 2147483648.0 - 1.0; }
    static double fold(double hz) { while (hz < 29.0) hz *= 2.0; return hz; }

    void control(const Settings& s)
    {
        const double dt = 16.0 / sr;
        smooth = 1.0 - std::exp(-1.0 / (0.012 * sr));
        const double ease = fed > 0.0 ? 1.0 - std::exp(-dt / 0.02) : 1.0;
        fed = 1.0;
        for (int i = 0; i < numLayers; ++i)
        {
            const auto& y = s.layers[(size_t)i];
            levels[i] += ease * ((y.on ? y.level * y.level : 0.0) - levels[i]);
            tones[i] += ease * (y.tone - tones[i]);
        }
        drive += ease * (s.drive - drive);
        hunger += ease * (s.hunger - hunger);
        glide = s.glideMs < 1.0f ? 1.0 : 1.0 - std::exp(-dt / (s.glideMs * 0.0004));
        rise = 1.0 - std::exp(-1.0 / (0.004 * sr));
        fall = 1.0 - std::exp(-1.0 / (std::max(15.0f, s.lingerMs) * 0.001 * 0.5 * sr));
        pitch += glide * (target - pitch);
        fifth += (1.0 - std::exp(-dt / 0.01)) * ((chord ? 1.0 : 0.0) - fifth);
        bite *= std::exp(-dt / 0.16);
        burst *= std::exp(-dt / 0.022);
        ping *= std::exp(-dt / mixOf(0.9, 0.35, tones[haunt]));
        lfo += dt * 0.31;
        lfo -= std::floor(lfo);
        growlPhase += dt * 27.0;
        growlPhase -= std::floor(growlPhase);

        const double hard = mixOf(0.75, strength, hunger), open = std::min(1.0, body), p = pitch + bent;
        const auto inc = [&](int layer, double extra) { return noteHz(p + intervals[s.layers[(size_t)layer].interval] + extra) / sr; };
        {
            const double base = intervals[s.layers[sub].interval] + target, up = fold(noteHz(base)) / noteHz(base);
            subInc = inc(sub, 0.0) * up;
        }
        // GROWL: seven saws, with a throat.
        static constexpr double spread[7] = { -0.125, -0.08, -0.035, 0.0, 0.04, 0.085, 0.12 };
        for (int i = 0; i < 7; ++i) sawInc[i] = inc(growl, spread[i] + (i == 1 || i == 5 ? 12.0 : 0.0));
        sawInc[7] = inc(growl, 7.02 - 0.05);
        sawInc[8] = inc(growl, 7.02 + 0.05);
        const double throat = std::sin(2.0 * pi * growlPhase);
        const double cut = 90.0 * std::pow(2.0, 1.2 + 3.6 * tones[growl] + 2.0 * (hard - 0.5) * hunger + open * 0.7 + 1.5 * bite * mixOf(0.4, hard, hunger)
                                                  + 0.35 * tones[growl] * throat);
        for (int c = 0; c < 2; ++c)
        {
            filters[c].set(std::min(cut, 14000.0), 1.5, sr);
            filters[2 + c].set(std::min(cut * 1.8, 16000.0), 0.7, sr);
        }
        throatGain = 1.0 - 0.25 * tones[growl] * (0.5 - 0.5 * throat);
        // STRINGS: an ensemble of saws that drift against each other.
        for (int i = 0; i < 6; ++i)
            sawInc[9 + i] = inc(strings, 0.09 * std::sin(2.0 * pi * (lfo * (1.0 + 0.37 * i) + i * 0.17)) + (i - 2.5) * 0.035 + (i >= 4 ? 12.0 : 0.0));
        for (int i = 0; i < 2; ++i) sawInc[15 + i] = inc(strings, 7.02 + (i == 0 ? -0.07 : 0.07));
        for (int c = 0; c < 2; ++c)
        {
            filters[4 + c].set(900.0 * std::pow(2.0, 0.8 * hard + 1.6 * swell), 0.7, sr);
            filters[6 + c].set(180.0, 0.7, sr);
        }
        swellRise = 1.0 - std::exp(-dt / (0.02 * std::pow(60.0, tones[strings])));          // 20 ms .. 1.2 s
        swell += swellRise * ((level > 0.01 ? 1.0 : 0.0) - swell);
        // HAUNT: struck metal. METAL bends its partials away from a string's.
        static constexpr double pure[numPartials] = { 1, 2, 3, 4, 5, 6, 8 }, metal[numPartials] = { 1, 2.76, 5.40, 3.53, 8.93, 6.71, 11.34 };
        for (int i = 0; i < numPartials; ++i)
        {
            const double ratio = std::pow(pure[i], 1.0 - tones[haunt]) * std::pow(metal[i], tones[haunt]);
            partialInc[i] = inc(haunt, 0.0) * ratio;
            partialGain[i] = partialInc[i] < 0.4 ? std::pow(ping, 0.25 * i) / (1.0 + 0.55 * i) : 0.0;
        }
        filters[8].set(mixOf(300.0, 1100.0, tones[growl]), 1.2, sr);
        // Distorted DRIVE gets no louder, just thicker.
        pushed = std::pow(10.0, drive * 30.0 / 20.0);
        unpushed = std::pow(10.0, -(22.0 * drive - 8.0 * drive * drive) / 20.0);
        leash = s.leash;
        if (level < 1.0e-5 && burst < 1.0e-4) { if (!quiet) { for (auto& f : filters) f.clear(); quiet = true; } }
        else quiet = false;
    }

    void voice(double heard, double bend, const Settings& s, double& outL, double& outR)
    {
        // The synth breathes with the string.
        double to = note < 0 ? 0.0 : std::min(1.0, heard * 2.2);
        to = std::pow(to, mixOf(0.35, 0.9, hunger));
        if (heard <= 0.0) to = 0.0;
        if (waiting && !s.mix) to *= 0.5;       // the old note, until the new one is known
        level += (to > level ? rise : fall) * (to - level);
        body += 0.002 * (level - body);
        bent += (1.0 - std::exp(-1.0 / (0.008 * sr))) * (bend * leash - bent);
        if (quiet) return;

        double l = 0.0, r = 0.0;
        if (levels[growl] > 1.0e-5)
        {
            double a = 0.0, b = 0.0;
            for (int i = 0; i < 9; ++i)
            {
                const double pan = i < 7 ? 0.5 + 0.13 * (i - 3) : i == 7 ? 0.25 : 0.75;
                const double v = saws[i].tick(sawInc[i]) * (i < 7 ? 1.0 : 0.9 * fifth);
                a += v * (1.0 - pan);
                b += v * pan;
            }
            filters[0].tick(a * 0.30);
            filters[1].tick(b * 0.30);
            filters[2].tick(std::tanh(2.4 * filters[0].lp));
            filters[3].tick(std::tanh(2.4 * filters[1].lp));
            const double g = levels[growl] * throatGain * 0.75;
            l += filters[2].lp * g;
            r += filters[3].lp * g;
        }
        if (levels[strings] > 1.0e-5)
        {
            double a = 0.0, b = 0.0;
            for (int i = 0; i < 8; ++i)
            {
                const double v = saws[9 + i].tick(sawInc[9 + i]) * (i < 4 ? 1.0 : i < 6 ? 0.5 : 0.8 * fifth), pan = (i & 1) != 0 ? 0.85 : 0.15;
                a += v * (1.0 - pan);
                b += v * pan;
            }
            filters[4].tick(a * 0.30);
            filters[5].tick(b * 0.30);
            filters[6].tick(filters[4].lp);
            filters[7].tick(filters[5].lp);
            const double g = levels[strings] * swell * 1.9;
            l += filters[6].hp * g;
            r += filters[7].hp * g;
        }
        if (levels[haunt] > 1.0e-5)
        {
            double a = 0.0, b = 0.0;
            for (int i = 0; i < numPartials; ++i)
            {
                auto& ph = partialPhase[i];
                ph += partialInc[i];
                if (ph >= 1.0) ph -= 1.0;
                const double v = std::sin(2.0 * pi * ph) * partialGain[i];
                ((i & 1) != 0 ? a : b) += v;
                ((i & 1) != 0 ? b : a) += v * 0.4;
            }
            const double g = levels[haunt] * 0.42 * (0.25 + 0.75 * ping);
            l += a * g;
            r += b * g;
        }
        l *= level;
        r *= level;
        // In LIVE a breath of noise covers the few milliseconds before the note is known.
        if (burst > 1.0e-4 && !s.mix)
        {
            filters[8].tick(random());
            const double v = filters[8].bp * burst * (levels[growl] * 0.55 + levels[strings] * 0.1) * std::min(1.0, heard * 2.0);
            l += v;
            r += v;
        }
        l = std::tanh(l * pushed) * unpushed;
        r = std::tanh(r * pushed) * unpushed;
        // Whatever the drive leaves below hearing.
        const double dl = l - dcInL + 0.9995 * dcL, dr = r - dcInR + 0.9995 * dcR;
        dcInL = l; dcInR = r; dcL = dl; dcR = dr;

        // The sub stays clean, steady and in the middle.
        double low = 0.0;
        if (levels[sub] > 1.0e-5)
        {
            subPhase += subInc;
            if (subPhase >= 1.0) subPhase -= 1.0;
            const double x = std::sin(2.0 * pi * subPhase), w = 1.0 + 5.0 * tones[sub] * tones[sub];
            low = std::tanh(x * w) / std::tanh(w) * mixOf(1.0, 0.72, tones[sub]) * levels[sub] * level * 0.8;
        }
        outL = dl + low;
        outR = dr + low;
    }

    double sr = 48000.0;
    Tracker tracker;
    std::vector<float> heldL, heldR, heldLevel, heldBend;
    std::array<Event, numEvents> events;
    long long time = 0, first = 0, last = 0, started = 0;
    bool hasStarted = false, chord = false, waiting = false, fresh = true, quiet = true;
    int delay = 1, at = 0, note = -1, wasMix = -1, sinceControl = 0, pickCount = 0;
    double pitch = 40.0, target = 40.0, level = 0.0, body = 0.0, bite = 0.0, burst = 0.0, swell = 0.0, ping = 0.0, fifth = 0.0,
           bent = 0.0, fed = 0.0, strength = 0.6, drive = 0.3, hunger = 0.6, leash = 0.8, glide = 1.0, rise = 0.01, fall = 0.001,
           smooth = 0.002, guitarNow = 1.0, familiarNow = 0.5, throatGain = 1.0, swellRise = 0.01, pushed = 1.0, unpushed = 1.0,
           subInc = 0.001, subPhase = 0.0, lfo = 0.0, growlPhase = 0.0, dcL = 0.0, dcR = 0.0, dcInL = 0.0, dcInR = 0.0;
    double levels[numLayers] {}, tones[numLayers] {}, sawInc[numSaws] {}, partialInc[numPartials] {}, partialGain[numPartials] {}, partialPhase[numPartials] {};
    Saw saws[numSaws];
    Filter filters[9];
    unsigned rng = 0x2545f491u;
};
} // namespace mage::familiar
