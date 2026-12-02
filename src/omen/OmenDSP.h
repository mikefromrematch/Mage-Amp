#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// MAGE Omen's sound engine: risers, drops, impacts, atmospheres and arps, all synthesised.
//
// Engine is a plain object with no plugin or UI in it. The plugin runs one on the audio
// thread; the waveform preview and the WAV export run their own copy with the same
// settings, so an exported file is the sound you heard. A pad sounds the same every
// time it's played: all randomness comes from its VARIATION number.
namespace mage::omen
{
constexpr int numPads = 8, numMacros = 6, numHits = 2;
enum class Type { riser, drop, impact, atmosphere, arp };   // saved by number: only add at the end
constexpr int numTypes = 5;

// Arp choices (also saved by number).
enum class ArpSynth { saws, pulse, glass, acid };
enum class ArpPattern { up, down, upDown, skip, pedal, random };
constexpr int arpStepsPerBeat[] = { 2, 3, 4, 6, 8 };          // 1/8, 1/8T, 1/16, 1/16T, 1/32
struct Chord { const char* name; int size; int notes[4]; };
constexpr Chord chords[] = { { "Minor", 3, { 0, 3, 7, 0 } },      { "Major", 3, { 0, 4, 7, 0 } },
                             { "Minor 7", 4, { 0, 3, 7, 10 } },   { "Sus 2", 3, { 0, 2, 7, 0 } },
                             { "Fifths", 2, { 0, 7, 0, 0 } },     { "Phrygian", 4, { 0, 1, 5, 7 } },
                             { "Diminished", 4, { 0, 3, 6, 9 } } };
constexpr int numChords = (int)(sizeof(chords) / sizeof(chords[0]));

struct PadSettings
{
    Type type = Type::riser;
    int length = 3;              // index into lengthInBeats
    int tune = 0;                // semitones on top of the key
    int variation = 1;
    std::array<float, numMacros> macro {};   // 0..1, meaning depends on the type
    float drive = 0.0f;          // 0..1
    float filterHz = 20000.0f;   // low-pass; 20 kHz is off
    float space = 0.2f;          // 0..1 reverb send
    float width = 1.0f;          // 0 mono .. 2
    float levelDb = 0.0f;
    float sub = 0.0f;            // drops and impacts: clean sub layer, 0 = off
    float subSeconds = 1.5f;     // how long it lasts after the hit or landing
    int arpSynth = 0, arpPattern = 0, arpChord = 0, arpRate = 2;
};

struct Settings
{
    std::array<PadSettings, numPads> pads;
    int key = 4;                              // 0 = C .. 11 = B
    float spaceSize = 0.5f, spaceTone = 0.5f;
    float outputDb = 0.0f;
    int buildPad = 0;                         // Build and hit: the pad that plays first ...
    std::array<int, numHits> hitPads { 4, 2 };   // ... and the ones that land on its peak (-1 = off)
};

struct Transport
{
    double bpm = 120.0;
    double beatsPerBar = 4.0;
};

constexpr int numLengths = 6;
inline double lengthInBeats(int index, double beatsPerBar)
{
    switch (index)
    {
        case 0:  return 1.0;
        case 1:  return 2.0;
        case 2:  return beatsPerBar;
        case 3:  return beatsPerBar * 2.0;
        case 4:  return beatsPerBar * 4.0;
        default: return beatsPerBar * 8.0;
    }
}

constexpr double pi = 3.14159265358979323846, twoPi = 2.0 * pi;
inline double noteHz(double midi) { return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0); }
inline double dbGain(double db) { return std::pow(10.0, db / 20.0); }
inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double clamp01(double v) { return std::min(1.0, std::max(0.0, v)); }

// ---------------------------------------------------------------------------
struct Random
{
    uint32_t s = 1;
    void seed(uint32_t v)
    {
        s = v * 2654435761u + 0x9e3779b9u;
        if (s == 0) s = 1;
        for (int i = 0; i < 8; ++i) next();
    }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() { return next() * (1.0 / 4294967296.0); }        // 0..1
    double bi()  { return uni() * 2.0 - 1.0; }                     // -1..1
    double range(double a, double b) { return a + (b - a) * uni(); }
};

// A slow random wander, -1..1.
struct Wander
{
    double a = 0.0, b = 0.0, t = 1.0;
    void start(Random& r) { a = r.bi(); b = r.bi(); t = r.uni(); }
    double tick(Random& r, double inc)
    {
        t += inc;
        while (t >= 1.0) { t -= 1.0; a = b; b = r.bi(); }
        return mix(a, b, 0.5 - 0.5 * std::cos(pi * t));
    }
};

struct Svf   // topology-preserving state-variable filter
{
    double a1 = 1, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0, lp = 0, bp = 0, hp = 0;
    void reset() { ic1 = ic2 = 0; }
    void set(double hz, double q, double sr)
    {
        const double g = std::tan(pi * std::min(std::max(hz, 10.0), sr * 0.47) / sr);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void tick(double x)
    {
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        lp = v2;
        bp = v1 * k;             // unity gain at the centre
        hp = x - bp - v2;
    }
};

struct OnePole
{
    double c = 1.0, z = 0.0;
    void set(double hz, double sr) { c = 1.0 - std::exp(-twoPi * std::min(hz, sr * 0.45) / sr); }
    double lp(double x) { z += c * (x - z); return z; }
    double hp(double x) { return x - lp(x); }
};

struct Pink   // Paul Kellet's filter, roughly unit level, moved to suit the sample rate
{
    double p[3] { 0.99765, 0.96300, 0.57000 }, g[3] { 0.0990460, 0.2965164, 1.0526913 }, z[3] {};
    void prepare(double sr)
    {
        const Pink at44;
        for (int i = 0; i < 3; ++i)
        {
            p[i] = std::pow(at44.p[i], 44100.0 / sr);
            g[i] = at44.g[i] * (1.0 - p[i]) / (1.0 - at44.p[i]);
        }
    }
    double tick(double w)
    {
        double sum = w * 0.1848;
        for (int i = 0; i < 3; ++i)
        {
            z[i] = p[i] * z[i] + w * g[i];
            sum += z[i];
        }
        return sum * 0.3;
    }
};

struct Saw   // polyBLEP
{
    double phase = 0.0;
    double tick(double inc)
    {
        phase += inc;
        if (phase >= 1.0) phase -= 1.0;
        double v = 2.0 * phase - 1.0;
        if (phase < inc)             { const double t = phase / inc;         v -= t + t - t * t - 1.0; }
        else if (phase > 1.0 - inc)  { const double t = (phase - 1.0) / inc; v -= t * t + t + t + 1.0; }
        return v;
    }
};

struct Partial   // a ringing sine: rotates, and shrinks by its own decay
{
    double re = 0, im = 0, c = 1, s = 0;
    void set(double hz, double sr, double decaySeconds, double phase, double level)
    {
        const double w = twoPi * hz / sr, r = decaySeconds > 0.0 ? std::exp(-1.0 / (decaySeconds * sr)) : 1.0;
        c = r * std::cos(w);
        s = r * std::sin(w);
        re = level * std::cos(phase);
        im = level * std::sin(phase);
    }
    double tick()
    {
        const double n = re * c - im * s;
        im = re * s + im * c;
        re = n;
        return im;
    }
};

// tanh with first-order antiderivative anti-aliasing (no latency to speak of).
struct Shaper
{
    double x1 = 0.0;
    static double F(double x) { const double a = std::abs(x); return a + std::log1p(std::exp(-2.0 * a)) - 0.69314718055994531; }
    double tick(double x)
    {
        const double d = x - x1;
        const double y = std::abs(d) > 1.0e-4 ? (F(x) - F(x1)) / d : std::tanh(0.5 * (x + x1));
        x1 = x;
        return y;
    }
};

// ---------------------------------------------------------------------------
// One playing sound.
class Voice
{
public:
    bool active() const { return on; }
    int padIndex() const { return pad; }
    bool isHeld() const { return held && on; }
    bool isLatched() const { return isHeld() && !letGoAtLength; }
    double progress() const { return lenBeats > 0.0 ? clamp01(pos / lenBeats) : 0.0; }
    double loudness() const { return on ? level : 0.0; }

    // Two subs on the same note can cancel each other out, so the engine lets one
    // through at a time (see Engine::renderChunk).
    double subStrength() const { return on ? subEnv * subAmt * gain * fade : 0.0; }
    void letSubThrough(bool yes) { subOpen = yes; }

    void start(int padIdx, const PadSettings& p, int key, double velocity, double sampleRate, const Transport& t, bool timed)
    {
        *this = Voice();
        on = held = true;
        letGoAtLength = timed;
        pad = padIdx;
        type = p.type;
        sr = sampleRate;
        noiseScale = std::sqrt(sr / 44100.0);
        lenBeats = lengthInBeats(p.length, t.beatsPerBar);
        vel = 0.25 + 0.75 * clamp01(velocity);
        rng.seed((uint32_t)p.variation * 7919u + (uint32_t)type * 104729u);
        for (int i = 0; i < numMacros; ++i) m[i] = p.macro[(size_t)i];
        root = key + p.tune;
        gain = typeTrim(type) * dbGain(p.levelDb) * vel;
        width = p.width;
        driveAmt = p.drive;
        cutoff = p.filterHz;
        send = p.space;
        subAmt = p.sub;
        subSeconds = p.subSeconds;
        subGlide = 1.0 - std::exp(-1.0 / (0.012 * sr));
        for (auto& f : pink) f.prepare(sr);
        for (auto& f : sideHp) f.set(130.0, sr);
        for (auto& w : wander) w.start(rng);
        setUp();
        control(p, key, t, true);
    }

    void release() { held = false; }
    void fadeOut(double seconds)
    {
        if (on && (fadeStep <= 0.0 || 1.0 / (seconds * sr) > fadeStep))
            fadeStep = 1.0 / std::max(1.0, seconds * sr);
        held = false;
    }

    // Adds n samples to the dry pair and to the reverb send.
    void render(float* L, float* R, float* sendL, float* sendR, int n, const PadSettings& p, int key, const Transport& t)
    {
        now = &p;
        const double inc = t.bpm / (60.0 * sr);
        for (int i = 0; i < n && on; ++i)
        {
            if (--untilControl < 0)
            {
                untilControl = controlStep - 1;
                control(p, key, t, false);
            }
            double l = 0.0, r = 0.0;
            switch (type)
            {
                case Type::riser:      riser(l, r); break;
                case Type::drop:       drop(l, r, inc); break;
                case Type::impact:     impact(l, r); break;
                case Type::atmosphere: atmosphere(l, r); break;
                case Type::arp:        arp(l, r, t); break;
            }
            pos += inc;
            time += 1.0 / sr;

            // Drive, filter, width, level.
            if (driveAmt > 0.0005)
            {
                const double g = 1.0 + driveAmt * driveAmt * 40.0, w = std::min(1.0, driveAmt * 10.0);
                const double comp = 0.55 / std::tanh(0.55 * g);
                l = mix(l, shape[0].tick(l * g) * comp, w);
                r = mix(r, shape[1].tick(r * g) * comp, w);
            }
            if (filterOn)
            {
                tone[0].tick(l); l = tone[0].lp;
                tone[1].tick(r); r = tone[1].lp;
            }
            const double mid = 0.5 * (l + r);
            const double side = sideHp[0].hp(0.5 * (l - r)) * width;   // lows stay in the middle
            double g = gain * fade * swell;
            if (fadeStep > 0.0)
            {
                fade -= fadeStep;
                if (fade <= 0.0) { on = false; break; }
            }
            l = (mid + side) * g;
            r = (mid - side) * g;
            subGate += subGlide * ((subOpen ? 1.0 : 0.0) - subGate);
            const double low = subSine * subEnv * subAmt * subGate * g;      // skips drive, filter, width and reverb
            level += 0.002 * (std::max(std::abs(l), std::abs(r)) - level);
            L[i] += (float)(l + low);
            R[i] += (float)(r + low);
            sendL[i] += (float)(l * send);
            sendR[i] += (float)(r * send);
        }
    }

private:
    static constexpr int controlStep = 16;
    static constexpr int maxSaws = 10, maxPartials = 20;

    // Leaves room for a riser, a drop and an impact to pile up without hitting the ceiling.
    static double typeTrim(Type t)
    {
        switch (t)
        {
            case Type::riser:  return 0.50;
            case Type::drop:   return 0.50;
            case Type::impact: return 0.60;
            case Type::arp:    return 0.50;
            case Type::atmosphere: break;
        }
        return 0.36;
    }

    double noise() { return rng.bi() * noiseScale; }   // same loudness at any sample rate

    double smooth(double& v, double target, bool jump)
    {
        v = jump ? target : v + 0.03 * (target - v);
        return v;
    }

    // Random but fixed choices for this sound.
    void setUp()
    {
        for (int i = 0; i < maxSaws; ++i)
        {
            saws[i].phase = rng.uni();
            detune[i] = rng.bi();
            const double pan = maxSaws > 1 ? -1.0 + 2.0 * (double)((i * 7) % maxSaws) / (maxSaws - 1) : 0.0;
            sawL[i] = std::cos((pan + 1.0) * pi * 0.25);
            sawR[i] = std::sin((pan + 1.0) * pi * 0.25);
        }
        for (int i = 0; i < maxPartials; ++i)
        {
            // Struck-metal ratios: roughly those of a thick plate, shaken by the variation.
            ratio[i] = std::pow(1.0 + i * 0.83, 1.28) * (1.0 + 0.06 * rng.bi());
            const double pan = rng.bi() * 0.85;
            partL[i] = std::cos((pan + 1.0) * pi * 0.25);
            partR[i] = std::sin((pan + 1.0) * pi * 0.25);
            partPhase[i] = rng.uni() * twoPi;
            partDecay[i] = rng.range(0.35, 1.0);
        }
        if (type == Type::riser)
        {
            const double base = noteHz(60 + root);
            for (int i = 0; i < maxPartials; ++i)
                partials[i].set(std::min(base * 0.9 * ratio[i], sr * 0.4), sr, 0.0, partPhase[i], 1.0 / (1.0 + 0.12 * i));
        }
        else if (type == Type::impact)
        {
            tailSeconds = 0.35 * std::pow(2.0, m[3] * 4.4);                       // 0.35 .. 7.4 s to fall 60 dB
            const double scale = std::pow(2.0, 0.6 - 1.8 * m[4]);                 // bigger = lower
            const double base = 230.0 * scale * std::pow(2.0, rng.bi() * 0.12);
            for (int i = 0; i < maxPartials; ++i)
                partials[i].set(std::min(base * ratio[i], sr * 0.42), sr,
                                tailSeconds / 6.9 * partDecay[i] * 1.5 / (1.0 + 0.10 * i), partPhase[i],
                                std::pow(1.0 + i, -0.45));
            burstAt[0] = 0.0;
            burstAt[1] = rng.range(0.007, 0.014);
            burstAt[2] = rng.range(0.018, 0.032);
        }
    }

    // Every 16 samples: follow the knobs and move the filters.
    void control(const PadSettings& p, int key, const Transport& t, bool jump)
    {
        for (int i = 0; i < numMacros; ++i) smooth(m[i], p.macro[(size_t)i], jump);
        smooth(root, key + p.tune, jump);
        smooth(gain, typeTrim(type) * dbGain(p.levelDb) * vel, jump);
        smooth(width, p.width, jump);
        smooth(driveAmt, p.drive, jump);
        smooth(cutoff, p.filterHz, jump);
        smooth(send, p.space, jump);
        smooth(subAmt, p.sub, jump);
        subSeconds = p.subSeconds;
        filterOn = cutoff < 19900.0;
        if (filterOn)
            for (auto& f : tone) f.set(cutoff, 0.75, sr);

        const double dt = controlStep / sr;
        switch (type)
        {
            case Type::riser:      controlRiser(t); break;
            case Type::drop:       controlDrop(); break;
            case Type::impact:     controlImpact(); break;
            case Type::atmosphere: controlAtmosphere(p, t, dt); break;
            case Type::arp:        controlArp(p); break;
        }
    }

    // ---- Riser: CLIMB, TONE, BRIGHT, STUTTER, REVERSE, SWELL ----
    void controlRiser(const Transport&)
    {
        const double p = progress();
        const double fEnd = 1300.0 * std::pow(2.0, m[2] * 3.6);
        const double fc = 160.0 * std::pow(fEnd / 160.0, std::pow(p, 0.85));
        for (int c = 0; c < 2; ++c)
        {
            filt[c].set(fc, 1.6, sr);
            filt[2 + c].set(std::min(fc * 1.6, 18000.0), 0.8, sr);
            filt[4 + c].set(mix(1500.0, 5000.0, m[2]), 0.6, sr);
        }
        // The pitch climbs into the key note and arrives exactly at the peak.
        const double hz = noteHz(60 + root - 36.0 * m[0] * std::pow(1.0 - p, 1.15));
        const double spread = 16.0;
        for (int i = 0; i < maxSaws; ++i)
            sawInc[i] = hz * (i % 5 == 4 ? 0.5 : i % 5 == 3 ? 2.0 : 1.0) * std::pow(2.0, detune[i] * spread / 1200.0) / sr;
    }

    void riser(double& l, double& r)
    {
        if (pos >= lenBeats - 1.0e-9)
        {
            // Past the peak: gone in a few milliseconds (the reverb carries on).
            if (fadeStep <= 0.0)
                fadeStep = 1.0 / (0.004 * sr);
        }
        const double p = progress();
        const double k = 2.2 + 5.5 * m[5];
        const double env = (std::exp(k * p) - 1.0) / (std::exp(k) - 1.0);

        double nl = noise(), nr = noise();
        filt[0].tick(nl); filt[1].tick(nr);
        nl = filt[0].lp * 0.55 + filt[0].bp * 0.8;
        nr = filt[1].lp * 0.55 + filt[1].bp * 0.8;

        double tl = 0.0, tr = 0.0;
        for (int i = 0; i < maxSaws; ++i)
        {
            const double s = saws[i].tick(sawInc[i]);
            tl += s * sawL[i];
            tr += s * sawR[i];
        }
        filt[2].tick(tl * 0.20); filt[3].tick(tr * 0.20);
        // Detuned voices drift in and out of step. Even that out so the swell alone sets the
        // loudness and the peak really is the loudest point.
        tl = filt[2].lp;
        tr = filt[3].lp;
        toneMs += (1.0 - std::exp(-1.0 / (0.03 * sr))) * (0.5 * (tl * tl + tr * tr) - toneMs);
        const double even = 0.26 / std::sqrt(std::max(toneMs, 0.002));
        tl *= even;
        tr *= even;
        const double toneAmt = std::sin(m[1] * pi * 0.5), noiseAmt = std::cos(m[1] * pi * 0.5);
        l = nl * noiseAmt * 1.1 + tl * toneAmt * 1.2;
        r = nr * noiseAmt * 1.1 + tr * toneAmt * 1.2;
        l *= env;
        r *= env;

        // A struck metal sound played backwards, rushing in at the end.
        if (m[4] > 0.001)
        {
            double ml = 0.0, mr = 0.0;
            for (int i = 0; i < maxPartials; ++i)
            {
                const double s = partials[i].tick();
                ml += s * partL[i];
                mr += s * partR[i];
            }
            filt[4].tick(noise()); filt[5].tick(noise());
            const double back = env * env * env * m[4];
            l += (ml * 0.10 + filt[4].hp * 0.45) * back;
            r += (mr * 0.10 + filt[5].hp * 0.45) * back;
        }

        // Tempo-locked gate: 1/8s, then 1/16s, then 1/32s, counted back from the peak
        // (the last step stays open, so the peak is never cut).
        const double left = std::max(0.0, lenBeats - pos);
        const double rate = p < 0.5 ? 2.0 : p < 0.75 ? 4.0 : 8.0;
        const double x = left * rate - std::floor(left * rate);
        gate += std::min(1.0, 1.0 / (0.0015 * sr)) * ((x > 0.45 || left * rate < 1.0 ? 1.0 : 0.0) - gate);
        const double g = 1.0 - m[3] * (1.0 - gate);
        l *= g * 0.95;
        r *= g * 0.95;
    }

    // Holds, then eases to nothing over the sub's length.
    double subFade(double seconds) const
    {
        const double x = 1.0 - seconds / std::max(0.05, subSeconds);
        return x <= 0.0 ? 0.0 : x * std::sqrt(x);
    }

    // ---- Drop: HEIGHT, CURVE, GRIT, PUNCH, TAIL, RUMBLE ----
    void controlDrop()
    {
        const double wob = wander[0].tick(rng, 14.0 * controlStep / sr);
        rumble = 0.6 + 0.4 * wob;
        filt[0].set(85.0, 0.9, sr);
        filt[1].set(85.0, 0.9, sr);
        filt[2].set(2400.0, 0.8, sr);
    }

    void drop(double& l, double& r, double)
    {
        const double p = progress();
        const double k = 0.5 + 7.0 * m[1];                   // higher = falls away sooner
        const double shapeNow = (std::exp(-k * p) - std::exp(-k)) / (1.0 - std::exp(-k));
        const double hz = noteHz(24 + root + 48.0 * m[0] * shapeNow) * (1.0 + 3.0 * m[3] * std::exp(-time / 0.012));
        phase += hz / sr;
        if (phase >= 1.0) phase -= 1.0;
        const double s = std::sin(twoPi * phase);
        const double g = 1.0 + m[2] * 9.0;
        double sub = std::tanh(s * g) / std::tanh(g) * mix(1.0, 0.78, m[2]) + 0.22 * m[2] * std::sin(2.0 * twoPi * phase);

        const double reach = std::min(1.0, 110.0 / hz);      // the sub comes in as the fall gets low
        double loud = std::min(1.0, time / 0.002);
        if (pos >= lenBeats)
        {
            const double t60 = 0.12 * std::pow(2.0, m[4] * 5.5);          // 0.12 .. 5.4 s
            tailAmp *= std::exp(-6.9 / (t60 * sr));
            // The sub holds the landing note for its own length.
            subEnv = subFade(landed) * reach;
            landed += 1.0 / sr;
            if (tailAmp < 3.0e-5 && (subAmt < 0.001 || subEnv <= 0.0)) on = false;
        }
        else
            subEnv = std::min(1.0, time / 0.004) * reach;
        subSine = s * 0.8;      // same sine as the drop itself, so the two always add up
        loud *= tailAmp;

        filt[0].tick(noise()); filt[1].tick(noise());
        const double rum = m[5] * rumble * 3.2 * std::min(1.0, time / 0.05);
        filt[2].tick(noise());
        const double click = m[3] * filt[2].bp * 1.1 * std::exp(-time / 0.007);
        l = (sub * 0.72 + filt[0].lp * rum) * loud + click;
        r = (sub * 0.72 + filt[1].lp * rum) * loud + click;
    }

    // ---- Impact: WEIGHT, CRACK, METAL, TAIL, SIZE, DEBRIS ----
    void controlImpact()
    {
        const double lift = std::pow(2.0, 0.5 - 1.5 * m[4]);
        for (int c = 0; c < 2; ++c)
        {
            filt[c].set(150.0 * lift + 60.0, 0.7, sr);            // boom
            filt[2 + c].set(2300.0 * lift, 0.7, sr);              // crack
        }
        if (time <= 0.0)
            for (int c = 0; c < 3; ++c) filt[4 + c].set(1500.0 + 1400.0 * c, 6.0, sr);
    }

    void impact(double& l, double& r)
    {
        const double tau = tailSeconds / 6.9;                     // seconds per 8.7 dB of the tail
        const double attack = std::min(1.0, time / 0.0008);

        // Body: a fast fall onto the key note.
        const double f = noteHz(24 + root) * (1.0 + (3.0 + 4.0 * m[4]) * std::exp(-time / 0.026));
        phase += f / sr;
        if (phase >= 1.0) phase -= 1.0;
        const double bodyTau = mix(0.07, 0.24, m[4]) + 0.35 * tau;
        const double body = std::sin(twoPi * phase);
        subSine = body * 0.7;
        subEnv = std::min(1.0, time / 0.004) * subFade(time);
        double s = std::tanh(1.7 * body) * std::exp(-time / bodyTau) * m[0] * 0.85;

        filt[0].tick(noise()); filt[1].tick(noise());
        const double boom = m[0] * 1.5 * std::exp(-time / (0.06 + tau * 0.9));
        l = s + filt[0].lp * boom;
        r = s + filt[1].lp * boom;

        if (m[1] > 0.001)
        {
            double e = 0.22 * std::exp(-time / 0.07);
            for (double at : burstAt)
                if (time >= at) e += 0.75 * std::exp(-(time - at) / 0.0065);
            filt[2].tick(noise()); filt[3].tick(noise());
            const double c = e * m[1] * 0.75;
            l += (filt[2].bp + 0.35 * filt[2].hp) * c;
            r += (filt[3].bp + 0.35 * filt[3].hp) * c;
        }
        if (m[2] > 0.001)
        {
            double ml = 0.0, mr = 0.0;
            for (int i = 0; i < maxPartials; ++i)
            {
                const double q = partials[i].tick();
                ml += q * partL[i];
                mr += q * partR[i];
            }
            l += ml * m[2] * 0.22;
            r += mr * m[2] * 0.22;
        }
        if (m[5] > 0.001)
        {
            // Bits of wreckage landing after the hit.
            for (int c = 0; c < 3; ++c)
            {
                double x = 0.0;
                if (time > 0.03 && rng.uni() < 26.0 / sr * std::exp(-time / (0.12 + tau * 1.6)))
                {
                    filt[4 + c].set(700.0 * std::pow(2.0, rng.range(0.0, 3.0)), rng.range(4.0, 14.0), sr);
                    debrisPan[c] = rng.bi() * 0.9;
                    x = rng.range(6.0, 26.0);
                }
                filt[4 + c].tick(x);
                const double d = filt[4 + c].bp * m[5] * 1.6 * std::exp(-time / (0.2 + tau * 2.0));
                l += d * (1.0 - debrisPan[c]) * 0.5;
                r += d * (1.0 + debrisPan[c]) * 0.5;
            }
        }
        l *= attack;
        r *= attack;
        if (time > 0.5 + tailSeconds * 1.6 && (subAmt < 0.001 || subEnv <= 0.0) && fadeStep <= 0.0)
            fadeStep = 1.0 / (0.1 * sr);
    }

    // ---- Atmosphere: DRONE, CHOIR, WIND, TENSION, MOTION, DARK ----
    void controlAtmosphere(const PadSettings&, const Transport& t, double dt)
    {
        const double speed = 0.05 + 0.75 * m[4] * m[4];                       // wanders per second
        double w[8];
        for (int i = 0; i < 8; ++i) w[i] = wander[i].tick(rng, speed * (0.7 + 0.13 * i) * dt);
        const double depth = 0.15 + 0.85 * m[4];
        const double dark = std::pow(2.0, -4.2 * m[5]);

        static constexpr double semitones[maxSaws] = { 0, 0, 12, 7, 0, 12, 12, 19, 24, 12 };   // 0-5 drone, 6-9 choir
        for (int i = 0; i < maxSaws; ++i)
        {
            const double cents = i < 6 ? detune[i] * 9.0 : detune[i] * 11.0 + 10.0 * std::sin(twoPi * (4.6 + 0.3 * i) * time) * 0.8;
            sawInc[i] = noteHz(36 + root + semitones[i]) * std::pow(2.0, cents / 1200.0) / sr;
        }
        for (int c = 0; c < 2; ++c)
        {
            filt[c].set(std::max(90.0, 2600.0 * dark * std::pow(2.0, depth * 1.3 * w[c])), 0.9, sr);
            // Vowels: "oo" to "ah" and back.
            const double v = clamp01(0.5 + 0.5 * depth * w[2 + c] - 0.25 * m[5]);
            filt[2 + c * 3].set(mix(330.0, 720.0, v), 7.0, sr);
            filt[3 + c * 3].set(mix(800.0, 1180.0, v), 9.0, sr);
            filt[4 + c * 3].set(mix(2300.0, 2800.0, v), 10.0, sr);
            filt[8 + c].set(430.0 * std::pow(2.0, 1.5 * w[4 + c]) * std::pow(2.0, 1.2 - 1.8 * m[5]), 5.0, sr);
            filt[10 + c].set(1100.0 * std::pow(2.0, 1.2 * w[5 - c]) * std::pow(2.0, 1.2 - 2.0 * m[5]), 3.0, sr);
        }
        gust = 0.55 + 0.45 * depth * w[6];
        choirAir = 0.5 * std::pow(2.0, -2.0 * m[5]);

        // Semitone and tritone rubs that breathe in and out.
        static constexpr double rub[6] = { 24, 25, 30, 37, 31, 42 };
        for (int i = 0; i < 6; ++i)
        {
            rubInc[i] = noteHz(36 + root + rub[i]) * std::pow(2.0, detune[i] * 7.0 / 1200.0) / sr;
            const double breathe = std::sin(twoPi * (0.07 + 0.05 * i * (0.4 + m[4])) * time + partPhase[i]);
            rubAmp[i] = (0.55 + 0.45 * breathe) * std::pow(0.8, i) * (i > 2 ? std::pow(2.0, -2.0 * m[5]) : 1.0);
        }

        // Fades in over a quarter of LENGTH while held, and out again when let go.
        const double fadeSeconds = std::min(20.0, std::max(0.08, lenBeats * 0.25 * 60.0 / t.bpm));
        ampStep = (held ? 1.0 : -1.0) / (fadeSeconds * sr);
    }

    void atmosphere(double& l, double& r)
    {
        if (letGoAtLength && pos >= lenBeats) held = false;
        amp = clamp01(amp + ampStep);
        if (!held && amp <= 0.0) { on = false; return; }
        const double env = amp * amp * (3.0 - 2.0 * amp);

        double dl = 0.0, dr = 0.0, cl = 0.0, cr = 0.0;
        for (int i = 0; i < 6; ++i)
        {
            const double s = saws[i].tick(sawInc[i]);
            dl += s * sawL[i];
            dr += s * sawR[i];
        }
        filt[0].tick(dl * 0.28); filt[1].tick(dr * 0.28);
        l = filt[0].lp * m[0];
        r = filt[1].lp * m[0];

        if (m[1] > 0.001)
        {
            for (int i = 6; i < maxSaws; ++i)
            {
                const double s = saws[i].tick(sawInc[i]);
                cl += s * sawL[i];
                cr += s * sawR[i];
            }
            cl = cl * 0.5 + noise() * 0.10;
            cr = cr * 0.5 + noise() * 0.10;
            for (int k = 0; k < 3; ++k) { filt[2 + k].tick(cl); filt[5 + k].tick(cr); }
            l += (filt[2].bp + 0.6 * filt[3].bp + choirAir * filt[4].bp) * m[1] * 0.95;
            r += (filt[5].bp + 0.6 * filt[6].bp + choirAir * filt[7].bp) * m[1] * 0.95;
        }
        if (m[2] > 0.001)
        {
            const double wl = pink[0].tick(noise()), wr = pink[1].tick(noise());
            filt[8].tick(wl); filt[9].tick(wr); filt[10].tick(wl); filt[11].tick(wr);
            l += (filt[8].bp * 3.0 + filt[10].bp * 1.3) * gust * m[2] * 0.9;
            r += (filt[9].bp * 3.0 + filt[11].bp * 1.3) * gust * m[2] * 0.9;
        }
        if (m[3] > 0.001)
        {
            for (int i = 0; i < 6; ++i)
            {
                rubPhase[i] += rubInc[i];
                if (rubPhase[i] >= 1.0) rubPhase[i] -= 1.0;
                const double q = std::sin(twoPi * rubPhase[i]);
                const double s = (q + 0.18 * q * q * q) * rubAmp[i] * m[3] * 0.16;
                l += s * partL[i];
                r += s * partR[i];
            }
        }
        l *= env;
        r *= env;
    }

    // ---- Arp: BUILD, BRIGHT, CLIMB, SPEED UP, PLUCK, SPREAD ----
    static constexpr int maxNotes = 12, ticksPerBeat = 96;
    struct Note
    {
        bool on = false;
        double phase[3] {}, inc[3] {}, time = 0.0, length = 0.1, tau = 0.1, env = 0.0, velocity = 1.0, hz = 100.0, gl = 0.7, gr = 0.7;
        Saw saw[3];
        Svf f[2];
    };

    void startNote(const PadSettings& p, double stepSeconds)
    {
        const double at = clamp01((double)nextTick / (lenBeats * ticksPerBeat));
        const auto& chord = chords[(size_t)std::min(std::max(p.arpChord, 0), numChords - 1)];
        const int span = chord.size * 2 + 1;      // two octaves and the top note
        const int k = stepCount;
        int d = 0;
        switch ((ArpPattern)p.arpPattern)
        {
            case ArpPattern::up:     d = k % span; break;
            case ArpPattern::down:   d = span - 1 - k % span; break;
            case ArpPattern::upDown: { const int c = 2 * (span - 1), q = k % c; d = q < span ? q : c - q; break; }
            case ArpPattern::skip:   { const int q = k % (2 * (span - 2)); d = q / 2 + (q & 1) * 2; break; }
            case ArpPattern::pedal:  d = (k & 1) ? 1 + (k / 2) % (span - 1) : 0; break;
            case ArpPattern::random: d = (int)(rng.uni() * span) % span; break;
        }
        // CLIMB walks the whole figure up the chord, as far as three octaves by the end.
        d += (int)std::floor(m[2] * 3.0 * chord.size * at + 1.0e-6);
        const double hz = noteHz(48 + root + chord.notes[d % chord.size] + 12 * (d / chord.size));

        auto& n = notes[(size_t)noteIndex];
        noteIndex = (noteIndex + 1) % maxNotes;
        n = Note();
        n.on = true;
        n.hz = hz;
        n.velocity = nextTick % ticksPerBeat == 0 ? 1.0 : 0.8;
        n.length = stepSeconds * 0.92;
        const bool glass = (ArpSynth)p.arpSynth == ArpSynth::glass;
        n.tau = std::max(0.02, stepSeconds * 2.5 * std::pow(0.10, m[4])) * (glass ? 2.5 : 1.0);
        if (glass) n.length = 1.0e9;              // rings on
        const double pan = (stepCount & 1 ? 1.0 : -1.0) * m[5] * 0.75;
        n.gl = std::cos((pan + 1.0) * pi * 0.25);
        n.gr = std::sin((pan + 1.0) * pi * 0.25);
        static constexpr double side[3] = { 0.0, -1.0, 1.0 };
        for (int i = 0; i < 3; ++i)
        {
            n.inc[i] = hz * std::pow(2.0, side[i] * (4.0 + 20.0 * m[5]) / 1200.0) / sr;
            n.saw[i].phase = 0.27 * i;
        }
        ++stepCount;
    }

    void controlArp(const PadSettings& p)
    {
        const double at = progress(), open = mix(1.0, at, m[0]);
        const auto synth = (ArpSynth)p.arpSynth;
        for (auto& n : notes)
        {
            if (!n.on) continue;
            const double snap = std::exp(-n.time / std::max(0.03, n.tau * 0.8));
            const double top = 260.0 * std::pow(2.0, 5.6 * m[1] * open);
            const double fc = synth == ArpSynth::acid ? top * 0.45 * std::pow(2.0, 2.8 * snap)
                                                      : std::max(n.hz * 0.8, top) * std::pow(2.0, 1.2 * snap);
            n.f[0].set(std::min(fc, 18000.0), synth == ArpSynth::acid ? 6.0 : 0.9, sr);
            n.f[1].set(std::min(fc, 18000.0), synth == ArpSynth::acid ? 1.0 : 0.6, sr);
        }
    }

    void arp(double& l, double& r, const Transport& t)
    {
        const auto& p = *now;
        const double end = lenBeats * ticksPerBeat;
        if (pos * ticksPerBeat >= nextTick - 1.0e-6 && nextTick < end - 1.0e-6)
        {
            // SPEED UP doubles the rate part way through, and again nearer the peak. Each
            // step splits exactly in two, so the notes never leave the grid.
            int perBeat = arpStepsPerBeat[(size_t)std::min(std::max(p.arpRate, 0), 4)];
            const double at = nextTick / end, a = m[3];
            if (a > 0.02 && at >= 1.0 - 0.6 * a && perBeat <= 8) perBeat *= 2;
            if (a > 0.40 && at >= 1.0 - 0.3 * a && perBeat <= 8) perBeat *= 2;
            const int ticks = ticksPerBeat / perBeat;
            startNote(p, ticks / (double)ticksPerBeat * 60.0 / t.bpm);
            controlArp(p);
            nextTick += ticks;
        }
        if (pos >= lenBeats - 1.0e-9 && fadeStep <= 0.0)
            fadeStep = 1.0 / (0.004 * sr);

        const auto synth = (ArpSynth)p.arpSynth;
        for (auto& n : notes)
        {
            if (!n.on) continue;
            double e = std::min(1.0, n.time / 0.0015) * std::exp(-n.time / n.tau);
            if (n.time > n.length) e *= std::exp(-(n.time - n.length) / 0.012);
            if (n.time > 0.01 && e < 2.0e-4) { n.on = false; continue; }
            double x = 0.0;
            switch (synth)
            {
                case ArpSynth::saws:
                    x = (n.saw[0].tick(n.inc[0]) + n.saw[1].tick(n.inc[1]) + n.saw[2].tick(n.inc[2])) * 0.42;
                    break;
                case ArpSynth::pulse:
                {
                    // Pulse from two saws, with a square an octave down.
                    n.saw[1].phase = n.saw[0].phase + 0.30 + 0.12 * std::sin(twoPi * 0.4 * time);
                    if (n.saw[1].phase >= 1.0) n.saw[1].phase -= 1.0;
                    const double a = n.saw[0].tick(n.inc[0]), b = n.saw[1].tick(n.inc[0]);
                    n.phase[0] += 0.5 * n.inc[0];
                    if (n.phase[0] >= 1.0) n.phase[0] -= 1.0;
                    x = (a - b) * 0.55 + 0.35 * std::tanh(3.0 * std::sin(twoPi * n.phase[0]));
                    break;
                }
                case ArpSynth::glass:
                {
                    // Two-operator FM bell.
                    for (int i = 0; i < 2; ++i)
                    {
                        n.phase[i] += n.inc[0] * (i == 0 ? 1.0 : 3.5);
                        if (n.phase[i] >= 1.0) n.phase[i] -= std::floor(n.phase[i]);
                    }
                    const double depth = (0.3 + 2.6 * m[1]) * std::exp(-n.time / (n.tau * 0.5)) * std::min(1.0, 2400.0 / (n.hz * 2.0));
                    x = std::sin(twoPi * n.phase[0] + depth * std::sin(twoPi * n.phase[1])) * 0.4;
                    break;
                }
                case ArpSynth::acid:
                    x = n.saw[0].tick(n.inc[0]) * 0.8;
                    break;
            }
            n.f[0].tick(x);
            x = n.f[0].lp;
            if (synth == ArpSynth::acid) { n.f[1].tick(std::tanh(1.8 * x)); x = n.f[1].lp * 0.75; }
            x *= e * n.velocity;
            l += x * n.gl;
            r += x * n.gr;
            n.time += 1.0 / sr;
        }
        const double k = 3.2;
        swell = mix(1.0, (std::exp(k * progress()) - 1.0) / (std::exp(k) - 1.0) * 0.94 + 0.06, m[0]);
    }

    // ---- state ----
    const PadSettings* now = nullptr;         // only valid while rendering
    std::array<Note, maxNotes> notes;
    int nextTick = 0, stepCount = 0, noteIndex = 0;
    double subSine = 0.0, subEnv = 0.0, subAmt = 0.0, subSeconds = 1.0, subGate = 1.0, subGlide = 0.001, landed = 0.0;
    bool subOpen = true;
    double swell = 1.0;                       // an arp's build; after the drive, which would flatten it
    bool on = false, held = false, letGoAtLength = false, filterOn = false;
    int pad = 0, untilControl = 0;
    Type type = Type::riser;
    double sr = 44100.0, noiseScale = 1.0, lenBeats = 4.0, pos = 0.0, time = 0.0, vel = 1.0;
    double m[numMacros] {}, root = 0.0, gain = 1.0, width = 1.0, driveAmt = 0.0, cutoff = 20000.0, send = 0.0;
    double fade = 1.0, fadeStep = 0.0, level = 0.0;
    Random rng;
    Saw saws[maxSaws];
    double sawInc[maxSaws] {}, sawL[maxSaws] {}, sawR[maxSaws] {}, detune[maxSaws] {};
    Partial partials[maxPartials];
    double ratio[maxPartials] {}, partL[maxPartials] {}, partR[maxPartials] {}, partPhase[maxPartials] {}, partDecay[maxPartials] {};
    Svf filt[12], tone[2];
    OnePole sideHp[1];
    Shaper shape[2];
    Pink pink[2];
    Wander wander[8];
    double toneMs = 0.0676, phase = 0.0, gate = 1.0, tailAmp = 1.0, rumble = 1.0, tailSeconds = 1.0, burstAt[3] {}, debrisPan[3] {};
    double amp = 0.0, ampStep = 0.0, gust = 1.0, choirAir = 0.5, rubInc[6] {}, rubAmp[6] {}, rubPhase[6] {};
};

// ---------------------------------------------------------------------------
// The shared SPACE: an eight-line feedback delay network, with the lows kept out.
class Reverb
{
public:
    void prepare(double sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < lines; ++i)
        {
            buf[i].assign((size_t)(baseMs[i] * 0.001 * maxScale * sr) + 64, 0.0f);
            write[i] = 0;
        }
        for (int i = 0; i < 6; ++i)
        {
            ap[i].assign((size_t)(apMs[i] * 0.001 * sr) + 1, 0.0f);
            apPos[i] = 0;
        }
        for (auto& h : inHp) { h = OnePole(); h.set(110.0, sr); }
        for (auto& d : damp) d = OnePole();
        scale = -1.0;
        lfo = 0.0;
        quiet = 0;
        idle = true;
    }

    void process(const float* inL, const float* inR, float* L, float* R, int n, double size, double toneAmt, bool choke)
    {
        double peak = 0.0;
        for (int i = 0; i < n; ++i) peak = std::max(peak, (double)std::max(std::abs(inL[i]), std::abs(inR[i])));
        if (peak > 1.0e-7) { idle = false; quiet = 0; }
        if (idle) { scale = -1.0; return; }

        const double target = 0.7 + 1.5 * size;
        if (scale < 0.0) scale = target;
        const double t60 = choke ? 0.25 : 0.6 * std::pow(2.0, size * 4.3);        // 0.6 .. 11.8 s
        double fb[lines];
        for (int k = 0; k < lines; ++k)
        {
            fb[k] = std::pow(10.0, -3.0 * baseMs[k] * 0.001 * scale / t60);
            damp[k].set(1400.0 * std::pow(2.0, toneAmt * 3.4), sr);
        }
        const double glide = 1.0 - std::exp(-1.0 / (0.25 * sr));
        double out = 0.0;
        for (int i = 0; i < n; ++i)
        {
            scale += glide * (target - scale);
            double x[2] = { inHp[0].hp(inL[i]), inHp[1].hp(inR[i]) };
            for (int c = 0; c < 2; ++c)
                for (int k = c * 3; k < c * 3 + 3; ++k)
                {
                    auto& b = ap[k];
                    const double d = b[apPos[k]];
                    const double v = x[c] + 0.62 * d;
                    b[apPos[k]] = (float)v;
                    x[c] = d - 0.62 * v;
                    if (++apPos[k] >= b.size()) apPos[k] = 0;
                }
            lfo += twoPi * 0.31 / sr;
            if (lfo > twoPi) lfo -= twoPi;
            double y[lines], sum = 0.0;
            for (int k = 0; k < lines; ++k)
            {
                if ((i & 15) == 0) wobble[k] = std::sin(lfo + k * 0.785) * 0.00022 * sr;
                const double d = baseMs[k] * 0.001 * scale * sr + wobble[k];
                double rp = (double)write[k] - d;
                const double len = (double)buf[k].size();
                while (rp < 0.0) rp += len;
                const size_t i0 = std::min((size_t)rp, buf[k].size() - 1), i1 = i0 + 1 < buf[k].size() ? i0 + 1 : 0;
                y[k] = damp[k].lp(mix(buf[k][i0], buf[k][i1], rp - std::floor(rp))) * fb[k];
                sum += y[k];
            }
            sum *= 2.0 / lines;
            double ol = 0.0, orr = 0.0;
            for (int k = 0; k < lines; ++k)
            {
                buf[k][write[k]] = (float)(y[k] - sum + x[k & 1] * 0.5);
                if (++write[k] >= buf[k].size()) write[k] = 0;
                (k & 1 ? orr : ol) += (k & 2 ? -y[k] : y[k]);
            }
            L[i] += (float)(ol * 2.0);
            R[i] += (float)(orr * 2.0);
            out = std::max(out, std::max(std::abs(ol), std::abs(orr)));
        }
        if (peak <= 1.0e-7 && out < 1.0e-5) { quiet += n; if (quiet > (int)(0.4 * sr)) clear(); }
        else quiet = 0;
    }
    bool isIdle() const { return idle; }

private:
    void clear()
    {
        for (auto& b : buf) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : ap) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& d : damp) d.z = 0.0;
        for (auto& h : inHp) h.z = 0.0;
        lfo = 0.0;          // so the next sound starts from the same place every time
        idle = true;
    }
    static constexpr int lines = 8;
    static constexpr double maxScale = 2.3;
    static constexpr double baseMs[lines] = { 29.7, 37.1, 41.3, 43.7, 53.9, 61.7, 71.3, 83.9 };
    static constexpr double apMs[6] = { 5.1, 7.9, 12.7, 5.5, 8.3, 12.1 };
    double sr = 44100.0, scale = -1.0, lfo = 0.0, wobble[lines] {};
    std::vector<float> buf[lines], ap[6];
    size_t write[lines] {}, apPos[6] {};
    OnePole damp[lines], inHp[2];
    int quiet = 0;
    bool idle = true;
};

// ---------------------------------------------------------------------------
class Engine
{
public:
    void prepare(double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (auto& v : voices) v = Voice();
        subOwner = 999;
        sendL.assign((size_t)std::max(1, maxBlock), 0.0f);
        sendR.assign((size_t)std::max(1, maxBlock), 0.0f);
        reverb.prepare(sr);
        buildPos = -1.0;
        choke = false;
        outGain = -1.0;
    }

    // With `timed`, an atmosphere lets go by itself after its LENGTH (the others always end by themselves).
    void trigger(int pad, double velocity, const Settings& s, const Transport& t, bool timed = false)
    {
        if (pad < 0 || pad >= numPads) return;
        choke = false;
        Voice* best = nullptr;
        for (auto& v : voices)
        {
            if (v.active() && v.padIndex() == pad) v.fadeOut(0.02);
            if (best == nullptr || (best->active() && (!v.active() || v.loudness() < best->loudness()))) best = &v;
        }
        best->start(pad, s.pads[(size_t)pad], s.key, velocity, sr, t, timed);
    }

    void release(int pad)
    {
        for (auto& v : voices)
            if (v.active() && v.padIndex() == pad) v.release();
    }

    // Plays the build pad now; the hit pads land on the exact sample its length is up.
    void startBuild(double velocity, const Settings& s, const Transport& t)
    {
        buildPos = 0.0;
        buildLength = lengthInBeats(s.pads[(size_t)s.buildPad].length, t.beatsPerBar);
        buildVelocity = velocity;
        trigger(s.buildPad, velocity, s, t, true);
    }
    bool isBuilding() const { return buildPos >= 0.0; }
    double buildProgress() const { return buildPos < 0.0 ? -1.0 : clamp01(buildPos / buildLength); }

    void stop(double fadeSeconds, bool reverbToo)
    {
        buildPos = -1.0;
        for (auto& v : voices) v.fadeOut(fadeSeconds);
        choke = choke || reverbToo;
    }

    // Replaces L/R with n samples (n may be any size).
    void render(float* L, float* R, int n, const Settings& s, const Transport& t)
    {
        const double inc = t.bpm / (60.0 * sr);
        int done = 0;
        while (done < n)
        {
            int chunk = std::min({ n - done, (int)sendL.size(), 64 });   // short, so the subs hand over smoothly
            if (buildPos >= 0.0)
            {
                const int until = (int)std::min(1.0e9, std::ceil((buildLength - buildPos) / inc - 1.0e-6));
                if (until <= 0)
                {
                    buildPos = -1.0;
                    for (int h : s.hitPads) trigger(h, buildVelocity, s, t, true);
                }
                else
                    chunk = std::min(chunk, until);
            }
            renderChunk(L + done, R + done, chunk, s, t);
            if (buildPos >= 0.0) buildPos += inc * chunk;
            done += chunk;
        }
    }

    bool padActive(int pad) const { return find(pad) != nullptr; }
    bool padHeld(int pad) const { const auto* v = find(pad); return v != nullptr && v->isHeld(); }
    // Held until it's let go, as opposed to playing once through.
    bool padLatched(int pad) const { const auto* v = find(pad); return v != nullptr && v->isLatched(); }
    double padProgress(int pad) const { const auto* v = find(pad); return v == nullptr ? -1.0 : v->progress(); }
    double padLevel(int pad) const { const auto* v = find(pad); return v == nullptr ? 0.0 : v->loudness(); }
    bool isSilent() const
    {
        for (auto& v : voices) if (v.active()) return false;
        return reverb.isIdle() && buildPos < 0.0;
    }

private:
    const Voice* find(int pad) const
    {
        const Voice* best = nullptr;
        for (auto& v : voices)
            if (v.active() && v.padIndex() == pad && (best == nullptr || v.isHeld())) best = &v;
        return best;
    }

    void renderChunk(float* L, float* R, int n, const Settings& s, const Transport& t)
    {
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        std::fill(sendL.begin(), sendL.begin() + n, 0.0f);
        std::fill(sendR.begin(), sendR.begin() + n, 0.0f);
        // One sub at a time: the strongest, staying put unless another clearly overtakes it
        // (an impact's sub hands over to the drop's as it lands).
        size_t best = voices.size();
        for (size_t i = 0; i < voices.size(); ++i)
            if (voices[i].subStrength() > 1.0e-5 && (best == voices.size() || voices[i].subStrength() > voices[best].subStrength()))
                best = i;
        if (best < voices.size() && (subOwner >= voices.size() || voices[best].subStrength() > 1.3 * voices[subOwner].subStrength()))
            subOwner = best;
        for (size_t i = 0; i < voices.size(); ++i)
            voices[i].letSubThrough(subOwner >= voices.size() || i == subOwner || voices[subOwner].subStrength() < 1.0e-5);
        for (auto& v : voices)
            if (v.active())
                v.render(L, R, sendL.data(), sendR.data(), n, s.pads[(size_t)v.padIndex()], s.key, t);
        reverb.process(sendL.data(), sendR.data(), L, R, n, s.spaceSize, s.spaceTone, choke);

        const double target = dbGain(s.outputDb);
        if (outGain < 0.0) outGain = target;
        const double glide = 1.0 - std::exp(-1.0 / (0.01 * sr));
        for (int i = 0; i < n; ++i)
        {
            outGain += glide * (target - outGain);
            L[i] = (float)ceiling(L[i] * outGain);
            R[i] = (float)ceiling(R[i] * outGain);
        }
    }

    // Untouched below -3 dBFS, then rounds over so stacked hits never clip.
    static double ceiling(double x)
    {
        const double a = std::abs(x);
        if (a <= 0.7) return x;
        const double y = 0.7 + 0.28 * std::tanh((a - 0.7) / 0.28);
        return x < 0.0 ? -y : y;
    }

    double sr = 44100.0;
    std::array<Voice, 16> voices;
    size_t subOwner = 999;
    Reverb reverb;
    std::vector<float> sendL, sendR;
    double buildPos = -1.0, buildLength = 1.0, buildVelocity = 1.0, outGain = -1.0;
    bool choke = false;
};
} // namespace mage::omen
