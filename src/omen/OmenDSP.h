#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// MAGE Omen's sound engine: risers, drops, impacts, atmospheres, arps and voices, all
// synthesised, and Swallow, which makes the same kinds of thing out of the user's own audio.
//
// Engine is a plain object with no plugin or UI in it. The plugin runs one on the audio
// thread; the waveform preview and the WAV export run their own copy with the same
// settings, so an exported file is the sound you heard. A pad sounds the same every
// time it's played: all randomness comes from its VARIATION number.
namespace mage::omen
{
constexpr int numPads = 8, numMacros = 6, numHits = 3;
enum class Type { riser, drop, impact, atmosphere, arp, voice, swallow };   // saved by number: only add at the end
constexpr int numTypes = 7;

// What a voice or a swallowed sound does with its LENGTH (saved by number).
enum class Shape { rise, hit, hold, die };
constexpr int numShapes = 4;

// A piece of the user's audio. It never changes once made, and must outlive every engine using it.
struct Clip
{
    std::vector<float> L, R;
    double sampleRate = 44100.0;
    double loudest = 0.0;        // where it's loudest, in samples
    int size() const { return (int)L.size(); }
};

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
    Shape shape = Shape::rise;   // voices and swallowed sounds
    const Clip* clip = nullptr;  // swallowed sounds: what to play
};

inline bool hasShape(Type t) { return t == Type::voice || t == Type::swallow; }
// What a pad does, whatever it's made of.
inline bool risesToPeak(const PadSettings& p) { return p.type == Type::riser || p.type == Type::arp || (hasShape(p.type) && p.shape == Shape::rise); }
inline bool holdsOn(const PadSettings& p)     { return p.type == Type::atmosphere || (hasShape(p.type) && p.shape == Shape::hold); }
inline bool isHit(const PadSettings& p)       { return p.type == Type::impact || (hasShape(p.type) && p.shape == Shape::hit); }
inline bool hasSub(const PadSettings& p)      { return p.type == Type::drop || isHit(p); }

struct Settings
{
    std::array<PadSettings, numPads> pads;
    int key = 4;                              // 0 = C .. 11 = B
    float spaceSize = 0.5f, spaceTone = 0.5f;
    float outputDb = 0.0f;
    int buildPad = 0;                         // Build and hit: the pad that plays first ...
    std::array<int, numHits> hitPads { 4, 2, -1 };   // ... and the ones that land on its peak (-1 = off)
    int silence = 0;                          // index into silenceInBeats: a gap before the hits
    int stutter = 0;                          // how long before the gap the build starts to stutter (see stutterInBeats)
    int tapeLength = 2;                       // how long TAPE DEATH takes (index into lengthInBeats)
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

constexpr int numSilences = 5, numStutters = 4;
constexpr double silenceInBeats[numSilences] = { 0.0, 0.25, 0.5, 1.0, 2.0 };
inline double stutterInBeats(int index, double beatsPerBar)
{
    return index <= 0 ? 0.0 : index == 1 ? 1.0 : index == 2 ? beatsPerBar : beatsPerBar * 2.0;
}

constexpr double pi = 3.14159265358979323846, twoPi = 2.0 * pi;
inline double noteHz(double midi) { return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0); }
inline double dbGain(double db) { return std::pow(10.0, db / 20.0); }
inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double clamp01(double v) { return std::min(1.0, std::max(0.0, v)); }
// The curve through b and c, t of the way between them.
inline double hermite(double a, double b, double c, double d, double t)
{
    const double c1 = 0.5 * (c - a), c2 = a - 2.5 * b + 2.0 * c - 0.5 * d, c3 = 0.5 * (d - a) + 1.5 * (b - c);
    return ((c3 * t + c2) * t + c1) * t + b;
}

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

    void start(int padIdx, const PadSettings& p, int key, double velocity, double sampleRate, const Transport& t, bool timed,
               double beatsShorter = 0.0)
    {
        *this = Voice();
        on = held = true;
        letGoAtLength = timed;
        pad = padIdx;
        type = p.type;
        sr = sampleRate;
        noiseScale = std::sqrt(sr / 44100.0);
        lenBeats = lengthInBeats(p.length, t.beatsPerBar) - beatsShorter;
        shape = p.shape;
        clip = p.clip;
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
                case Type::voice:      voice(l, r); break;
                case Type::swallow:    swallow(l, r); break;
            }
            pos += inc;
            time += 1.0 / sr;

            // Drive, filter, width, level.
            if (driveAmt > 0.0005)
            {
                const double g = 1.0 + driveAmt * driveAmt * 40.0, w = std::min(1.0, driveAmt * 10.0);
                const double comp = 0.55 / std::tanh(0.55 * g);
                l = mix(l, shaper[0].tick(l * g) * comp, w);
                r = mix(r, shaper[1].tick(r * g) * comp, w);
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
            case Type::voice:  return 0.50;
            case Type::swallow: return 0.50;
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
        else if (hasShape(type) && shape == Shape::hold)
            ampStep = 0.0;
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
            case Type::voice:      controlVoice(t, dt); break;
            case Type::swallow:    controlSwallow(p, t, dt); break;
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

    // ---- What voices and swallowed sounds share ----
    // The volume and the end of each shape. `surge` is how late a rise gets loud, or how soon a hit falls away.
    double shapeEnvelope(double surge)
    {
        const double p = progress();
        switch (shape)
        {
            case Shape::rise:
            {
                if (pos >= lenBeats - 1.0e-9 && fadeStep <= 0.0)
                    fadeStep = 1.0 / (0.004 * sr);
                const double k = 2.2 + 5.5 * surge;
                swell = (std::exp(k * p) - 1.0) / (std::exp(k) - 1.0);
                return 1.0;
            }
            case Shape::hit:
            {
                // A sub under the hit, on the key note.
                phase += noteHz(24 + root) * (1.0 + 4.0 * std::exp(-time / 0.026)) / sr;
                if (phase >= 1.0) phase -= 1.0;
                subSine = std::sin(twoPi * phase) * 0.7;
                subEnv = std::min(1.0, time / 0.004) * subFade(time);
                if (pos >= lenBeats && (subAmt < 0.001 || subEnv <= 0.0)) on = false;
                return std::exp(-(0.6 + 6.5 * surge) * p) * std::sqrt(std::max(0.0, 1.0 - p));
            }
            case Shape::hold:
                if (letGoAtLength && pos >= lenBeats) held = false;
                amp = clamp01(amp + ampStep);
                if (!held && amp <= 0.0) on = false;
                return amp * amp * (3.0 - 2.0 * amp);
            case Shape::die:
                break;
        }
        if (pos >= lenBeats - 1.0e-9) on = false;
        return std::min(1.0, time / 0.003) * std::min(1.0, tapeSpeed / 0.10);
    }

    void controlHold(const Transport& t)
    {
        if (shape != Shape::hold) return;
        const double fadeSeconds = std::min(20.0, std::max(0.08, lenBeats * 0.25 * 60.0 / t.bpm));
        ampStep = (held ? 1.0 : -1.0) / (fadeSeconds * sr);
    }

    // Evens out a sound that is loud in some places and quiet in others.
    void even(double& l, double& r, double target, double seconds, double floor)
    {
        toneMs += (1.0 - std::exp(-1.0 / (seconds * sr))) * (0.5 * (l * l + r * r) - toneMs);
        const double g = target / std::sqrt(std::max(toneMs, floor * floor));
        l *= g;
        r *= g;
    }

    // ---- Voice: CHOIR, GROWL, WHISPER, VOWEL, SIZE, CHANT ----
    static void vowel(double v, double (&hz)[4])
    {
        // "oo", "oh", "ah", "eh", "ee"
        static constexpr double f[5][4] = { { 325, 700, 2530, 3500 }, { 450, 800, 2730, 3500 }, { 720, 1120, 2650, 3500 },
                                            { 550, 1750, 2550, 3500 }, { 300, 2150, 2900, 3600 } };
        const double at = clamp01(v) * 4.0;
        const int i = std::min(3, (int)at);
        for (int k = 0; k < 4; ++k) hz[k] = f[i][k] * std::pow(f[i + 1][k] / f[i][k], at - i);
    }

    void controlVoice(const Transport& t, double dt)
    {
        const double p = progress();
        tapeSpeed = shape == Shape::die ? std::pow(std::max(0.0, 1.0 - p), 0.8) : 1.0;
        controlHold(t);

        double bend = 0.0;
        if (shape == Shape::rise) bend = -12.0 * std::pow(1.0 - p, 1.15);                 // an octave up into the key
        if (shape == Shape::hit)  bend = 2.5 * std::exp(-time / 0.05) - 5.0 * p * p;      // a shout: scoops down, then sags
        const double tape = std::max(tapeSpeed, 0.002);
        static constexpr int sings[maxSaws] = { 48, 48, 48, 48, 36, 36, 36, 60, 60, 55 };
        for (int i = 0; i < maxSaws; ++i)
        {
            const double cents = detune[i] * 14.0 + 16.0 * std::sin(twoPi * (4.7 + 0.23 * i) * time + partPhase[i]) * std::min(1.0, time * 2.0);
            sawInc[i] = noteHz(sings[i] + root + bend + cents * 0.01) * tape / sr;
            singerGain[i] = i < 4 ? 1.0 : i < 7 ? 0.25 + 1.1 * m[4] : i < 9 ? 0.9 * (1.0 - m[4]) : 0.45;
        }
        const double shake = wander[0].tick(rng, 22.0 * dt) * 0.35 + wander[1].tick(rng, 5.0 * dt) * 0.5;
        growlInc = noteHz(36 + root + bend + shake) * tape / sr;

        // VOWEL is where the mouth ends up; each shape gets there in its own way.
        double v = m[3];
        const double drift = wander[2].tick(rng, 0.35 * dt);
        if (shape == Shape::rise) v *= std::pow(p, 0.8);
        if (shape == Shape::hit)  v = mix(v, v * 0.4, std::sqrt(p));
        if (shape == Shape::hold) v += 0.16 * drift;
        v = mix(v, clamp01(v + syllableVowel), m[5]);
        const double scale = std::pow(2.0, 0.40 - 0.95 * m[4]) * std::pow(tape, 0.7);     // a bigger throat is a lower one
        double hz[4];
        for (int c = 0; c < 2; ++c)
        {
            vowel(v + (c == 0 ? -0.02 : 0.02), hz);
            filt[c * 4].set(hz[0] * scale, 6.0, sr);
            filt[c * 4 + 1].set(hz[1] * scale, 8.0, sr);
            filt[c * 4 + 2].set(hz[2] * scale, 9.0, sr);
            filt[c * 4 + 3].set(hz[3] * scale, 9.0, sr);
        }
        if (time <= 0.0)
        {
            rough.set(70.0, sr);
            for (int c = 0; c < 2; ++c) air[c].set(400.0, sr);
            for (int c = 0; c < 2; ++c) newWhisper(c);
        }
    }

    void newWhisper(int c)
    {
        // Each whispered syllable gets its own mouth shape, length and loudness.
        double hz[4];
        vowel(rng.uni(), hz);
        const double scale = std::pow(2.0, 0.75 - 0.80 * m[4]);
        filt[8 + c * 3].set(hz[0] * 1.2 * scale, 2.5, sr);
        filt[9 + c * 3].set(hz[1] * 1.3 * scale, 4.0, sr);
        filt[10 + c * 3].set(rng.range(3200.0, 6500.0) * std::sqrt(scale), 2.0, sr);
        whisperEnv[c] = rng.range(0.35, 1.0);
        whisperFall[c] = std::exp(-1.0 / (rng.range(0.035, 0.11) * sr));
        whisperNext[c] = rng.range(0.07, 0.24) * sr;
    }

    void voice(double& l, double& r)
    {
        const double env = shapeEnvelope(0.45);
        if (!on) return;

        // CHANT sings in half beats (quarters in the second half of a rise).
        const double rateNow = shape == Shape::rise && progress() >= 0.5 ? 4.0 : 2.0;
        const double beat = pos * rateNow, into = beat - std::floor(beat);
        if (const int index = (int)std::floor(beat) + (rateNow > 3.0 ? 100000 : 0); index != syllableIndex)
        {
            syllableIndex = index;
            syllableVowel = rng.range(-0.45, 0.35);
        }
        const double gateNow = clamp01(std::min(into / 0.10, (0.86 - into) / 0.16));
        syllable += std::min(1.0, 1.0 / (0.004 * sr)) * (gateNow - syllable);
        const double sung = mix(1.0, syllable, m[5]);

        double cl = 0.0, cr = 0.0;
        if (m[0] > 0.001)
        {
            for (int i = 0; i < maxSaws; ++i)
            {
                const double s = saws[i].tick(sawInc[i]) * singerGain[i];
                cl += s * sawL[i];
                cr += s * sawR[i];
            }
            cl = (cl * 0.42 + air[0].hp(noise()) * 0.10) * m[0];
            cr = (cr * 0.42 + air[1].hp(noise()) * 0.10) * m[0];
        }
        if (m[1] > 0.001)
        {
            // A throat: the true cords, the false ones flapping at a half and a third of the
            // pitch, and breath that comes through in bursts.
            growlPhase += growlInc;
            subPhase += growlInc * 0.5;
            thirdPhase += growlInc / 3.0;
            for (double* q : { &growlPhase, &subPhase, &thirdPhase }) if (*q >= 1.0) *q -= 1.0;
            const double open = growlPhase < 0.6 ? std::sin(pi * growlPhase / 0.6) : 0.0;
            const double flap = 0.45 + 0.35 * std::cos(twoPi * subPhase) + 0.30 * std::cos(twoPi * thirdPhase);
            const double breath = rough.lp(noise()) * 9.0;
            const double g = (open * open * 2.2 - 0.66) * flap * (1.0 + 0.6 * breath) + noise() * open * 0.45;
            const double x = std::tanh(2.4 * g) * m[1] * 1.5;
            cl += x;
            cr += x;
        }
        double vl = 0.0, vr = 0.0;
        static constexpr double gains[4] = { 1.0, 0.75, 0.42, 0.30 };
        for (int k = 0; k < 4; ++k)
        {
            filt[k].tick(cl);
            filt[4 + k].tick(cr);
            vl += filt[k].bp * gains[k];
            vr += filt[4 + k].bp * gains[k];
        }
        l = vl * sung;
        r = vr * sung;

        if (m[2] > 0.001)
        {
            double w[2];
            for (int c = 0; c < 2; ++c)
            {
                if (--whisperNext[c] <= 0.0) newWhisper(c);
                whisperEnv[c] *= whisperFall[c];
                const double n = noise();
                w[c] = 0.0;
                for (int k = 0; k < 3; ++k)
                {
                    filt[8 + c * 3 + k].tick(n);
                    w[c] += filt[8 + c * 3 + k].bp * (k == 2 ? 0.7 : 1.0);
                }
                w[c] *= (0.10 + whisperEnv[c]) * m[2] * 1.5 * std::sqrt(tapeSpeed);
            }
            l += w[0] + 0.25 * w[1];
            r += w[1] + 0.25 * w[0];
        }
        l *= env;
        r *= env;
    }

    // ---- Swallow: BEND, SMEAR, REVERSE, GIANT, BRIGHT, SURGE ----
    static double readClip(const std::vector<float>& x, double at)
    {
        const int n = (int)x.size();
        if (at < 0.0 || at >= n - 1) return 0.0;
        const int i = (int)at;
        return hermite(i > 0 ? x[(size_t)i - 1] : 0.0, x[(size_t)i], x[(size_t)i + 1], i + 2 < n ? x[(size_t)i + 2] : 0.0, at - i);
    }
    // Goes round and round, fading the end into the start.
    static void readLoop(const Clip& c, double at, double& l, double& r)
    {
        const double n = c.size(), join = std::min(0.03 * c.sampleRate, n * 0.25), loop = n - join;
        const double x = at < loop ? at : std::fmod(at, loop);
        l = readClip(c.L, x);
        r = readClip(c.R, x);
        if (at >= loop && x < join)
        {
            const double t = x / join;
            l = l * t + readClip(c.L, x + loop) * (1.0 - t);
            r = r * t + readClip(c.R, x + loop) * (1.0 - t);
        }
    }

    void controlSwallow(const PadSettings& p, const Transport& t, double dt)
    {
        smooth(clipTune, p.tune, time <= 0.0);
        controlHold(t);
        if (p.clip == nullptr) return;
        const double at = progress();
        const double wobble = wander[1].tick(rng, 7.0 * dt);
        flutter = 0.05 * m[5] * (0.6 * std::sin(twoPi * 0.9 * time) + 0.6 * wobble);
        tapeSpeed = shape == Shape::die ? std::max(0.0, (1.0 - std::pow(at, 1.0 + 3.0 * m[0])) * (1.0 + flutter)) : 1.0;

        double bend = 0.0;
        if (shape == Shape::rise) bend = -24.0 * m[0] * std::pow(1.0 - at, 1.15);
        if (shape == Shape::hit)  bend = -24.0 * m[0] * std::pow(at, 0.7);
        clipRate = p.clip->sampleRate / sr * std::pow(2.0, (clipTune + bend) / 12.0) * tapeSpeed;

        // Moves slowly through the whole clip while held.
        scan = 0.5 + 0.5 * wander[0].tick(rng, 0.22 * dt);

        double fc = 900.0 * std::pow(2.0, 4.6 * m[4]);
        if (shape == Shape::rise) fc = 180.0 * std::pow(fc / 180.0, std::pow(at, 0.7));
        if (shape == Shape::hit)  fc *= std::pow(2.0, -1.5 * at);
        if (shape == Shape::die)  fc *= std::max(0.05, std::sqrt(tapeSpeed));
        for (int c = 0; c < 2; ++c) filt[c].set(std::min(fc, 20000.0), 0.75, sr);
    }

    void startGrain(const Clip& c, double seconds, double centre, double scatter, double sideways, double detuneBy, bool backwards)
    {
        for (auto& g : grains)
            if (!g.on)
            {
                const double octave = rng.uni() < 0.5 * m[3] ? 0.5 : 1.0;                 // GIANT: an octave down
                g = Grain();
                g.on = true;
                g.inc = clipRate * octave * std::pow(2.0, detuneBy * rng.bi() / 12.0) * (backwards ? -1.0 : 1.0);
                g.dt = 1.0 / std::max(8.0, seconds * sr);
                // Centred on the spot it's meant to play. A blur stays inside the clip, so it doesn't
                // thin out at the ends; a clear sound may run off them.
                const double n = c.size(), reach = 0.5 * std::abs(g.inc) / g.dt, edge = std::min(0.5 * n, reach * std::min(1.0, 2.0 * m[1]));
                g.pos = std::min(n - edge, std::max(edge, centre + scatter * rng.bi() * n)) - 0.5 * g.inc / g.dt;
                const double pan = rng.bi() * sideways;
                g.gl = std::cos((pan + 1.0) * pi * 0.25) * 1.414;
                g.gr = std::sin((pan + 1.0) * pi * 0.25) * 1.414;
                return;
            }
    }

    void playGrains(const Clip& c, double& l, double& r)
    {
        for (auto& g : grains)
        {
            if (!g.on) continue;
            const double w = 0.5 - 0.5 * std::cos(twoPi * g.t);
            l += readClip(c.L, g.pos) * w * g.gl;
            r += readClip(c.R, g.pos) * w * g.gr;
            g.pos += g.inc;
            g.t += g.dt;
            if (g.t >= 1.0) g.on = false;
        }
    }

    void swallow(double& l, double& r)
    {
        const double env = shapeEnvelope(m[5]);
        const Clip* c = now->clip;
        if (c == nullptr || c->size() < 64) { on = false; return; }
        if (c != clip)                              // another sound was put on the pad: bow out
        {
            clip = c;
            fadeOut(0.01);
        }
        if (!on) return;
        const double n = c->size(), p = progress(), smear = m[1];

        // A cloud of short grains. They overlap about five deep.
        const bool cloudOnly = shape == Shape::rise || shape == Shape::hold;
        const double seconds = shape == Shape::hold ? 0.12 + 0.40 * smear : 0.07 + 0.25 * smear;
        double gl = 0.0, gr = 0.0;
        if (cloudOnly || smear > 0.001)
        {
            if (--untilGrain <= 0.0)
            {
                untilGrain += std::max(1.0, seconds * sr / 5.0) * (1.0 + 0.25 * smear * rng.bi());
                double centre = readAt, scatter = 0.02 * smear, detuneBy = 0.0;
                const bool backwards = rng.uni() < m[2];
                if (shape == Shape::rise)
                {
                    // All of it, stretched to LENGTH; backwards, its attack arrives on the peak.
                    centre = (backwards ? 1.0 - p : p) * n;
                    scatter = 0.10 * smear;
                }
                else if (shape == Shape::hold) { centre = scan * n; scatter = 0.03 + 0.20 * smear; detuneBy = 1.2 * m[0]; }
                else if (shape == Shape::hit)  { centre = c->loudest + 0.06 * c->sampleRate; scatter = 0.02 + 0.08 * smear; }
                startGrain(*c, seconds, centre, scatter, 0.2 + 0.7 * smear, detuneBy, backwards);
            }
            playGrains(*c, gl, gr);
            gl *= 0.45;
            gr *= 0.45;
        }
        if (cloudOnly)
        {
            even(gl, gr, 0.26, shape == Shape::rise ? 0.06 : 0.20, 0.02);
            l = gl;
            r = gr;
        }
        else
        {
            // The sound itself, with its own attack, and a copy an octave down for GIANT.
            double bl = 0.0, br = 0.0;
            if (shape == Shape::die)
            {
                readLoop(*c, readAt, l, r);
                if (m[3] > 0.001) readLoop(*c, readLow, bl, br);
            }
            else
            {
                l = readClip(c->L, readAt);
                r = readClip(c->R, readAt);
                if (m[3] > 0.001) { bl = readClip(c->L, readLow); br = readClip(c->R, readLow); }
            }
            readAt += clipRate;
            readLow += clipRate * 0.5;
            const double cloud = smear * (shape == Shape::hit ? std::min(1.0, time / 0.12) * 1.6 : 0.8);
            l = l * (1.0 - 0.35 * m[3]) + bl * m[3] * 1.1 + gl * cloud;
            r = r * (1.0 - 0.35 * m[3]) + br * m[3] * 1.1 + gr * cloud;
        }
        filt[0].tick(l);
        filt[1].tick(r);
        l = filt[0].lp * env;
        r = filt[1].lp * env;
    }

    // ---- state ----
    const PadSettings* now = nullptr;         // only valid while rendering
    std::array<Note, maxNotes> notes;
    int nextTick = 0, stepCount = 0, noteIndex = 0;
    double subSine = 0.0, subEnv = 0.0, subAmt = 0.0, subSeconds = 1.0, subGate = 1.0, subGlide = 0.001, landed = 0.0;
    bool subOpen = true;
    double swell = 1.0;                       // the build of an arp or a rise; after the drive, which would flatten it
    bool on = false, held = false, letGoAtLength = false, filterOn = false;
    int pad = 0, untilControl = 0;
    Type type = Type::riser;
    Shape shape = Shape::rise;
    const Clip* clip = nullptr;               // only compared and read while it's still the pad's clip
    double sr = 44100.0, noiseScale = 1.0, lenBeats = 4.0, pos = 0.0, time = 0.0, vel = 1.0;
    double m[numMacros] {}, root = 0.0, gain = 1.0, width = 1.0, driveAmt = 0.0, cutoff = 20000.0, send = 0.0;
    double fade = 1.0, fadeStep = 0.0, level = 0.0;
    Random rng;
    Saw saws[maxSaws];
    double sawInc[maxSaws] {}, sawL[maxSaws] {}, sawR[maxSaws] {}, detune[maxSaws] {};
    Partial partials[maxPartials];
    double ratio[maxPartials] {}, partL[maxPartials] {}, partR[maxPartials] {}, partPhase[maxPartials] {}, partDecay[maxPartials] {};
    Svf filt[16], tone[2];
    OnePole sideHp[1];
    Shaper shaper[2];
    Pink pink[2];
    Wander wander[8];
    double toneMs = 0.0676, phase = 0.0, gate = 1.0, tailAmp = 1.0, rumble = 1.0, tailSeconds = 1.0, burstAt[3] {}, debrisPan[3] {};
    double amp = 0.0, ampStep = 0.0, gust = 1.0, choirAir = 0.5, rubInc[6] {}, rubAmp[6] {}, rubPhase[6] {};

    // Voices.
    double tapeSpeed = 1.0, growlPhase = 0.0, growlInc = 0.0, subPhase = 0.0, thirdPhase = 0.0, singerGain[maxSaws] {};
    double syllable = 1.0, syllableVowel = 0.0, whisperEnv[2] {}, whisperFall[2] {}, whisperNext[2] {};
    int syllableIndex = -1;
    OnePole rough, air[2];
    // Swallowed sounds.
    static constexpr int maxGrains = 24;
    struct Grain { bool on = false; double pos = 0.0, inc = 1.0, t = 0.0, dt = 0.001, gl = 0.7, gr = 0.7; };
    std::array<Grain, maxGrains> grains;
    double clipTune = 0.0, clipRate = 1.0, readAt = 0.0, readLow = 0.0, untilGrain = 0.0, scan = 0.0, flutter = 0.0;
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

    void clear()
    {
        for (auto& b : buf) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : ap) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& d : damp) d.z = 0.0;
        for (auto& h : inHp) h.z = 0.0;
        lfo = 0.0;          // so the next sound starts from the same place every time
        idle = true;
    }

private:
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
        for (auto& b : slice) b.assign((size_t)(2.0 * sr) + 4, 0.0f);
        for (auto& b : tape) b.assign((size_t)((maxTapeSeconds * 0.5 + 0.2) * sr) + 8, 0.0f);
        tapeState = Tape::off;
        muted = cleared = false;
        muteGain = 1.0;
    }

    // With `timed`, an atmosphere lets go by itself after its LENGTH (the others always end by themselves).
    void trigger(int pad, double velocity, const Settings& s, const Transport& t, bool timed = false)
    {
        play(pad, velocity, s, t, timed, 0.0);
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
        muted = cleared = false;
        muteGain = 1.0;
        // The build peaks where the silence starts.
        const double gap = std::min(silenceInBeats[(size_t)std::min(std::max(s.silence, 0), numSilences - 1)], buildLength * 0.5);
        cutAt = buildLength - gap;
        stutterFrom = cutAt - std::min(stutterInBeats(s.stutter, t.beatsPerBar), cutAt);
        play(s.buildPad, velocity, s, t, true, gap);
    }
    bool isBuilding() const { return buildPos >= 0.0; }
    double buildProgress() const { return buildPos < 0.0 ? -1.0 : clamp01(buildPos / buildLength); }

    // Everything that's sounding slows to a stop, like a tape losing power.
    void startTapeDeath(const Settings& s, const Transport& t)
    {
        if (isSilent() || tapeState != Tape::off) return;
        const bool nothingToHear = buildPos >= 0.0 && muted;
        buildPos = -1.0;
        if (nothingToHear)
        {
            endTape();
            tapeState = Tape::off;
            return;
        }
        tapeState = Tape::dying;
        tapeLength = std::min(maxTapeSeconds, lengthInBeats(std::min(std::max(s.tapeLength, 0), 3), t.beatsPerBar) * 60.0 / t.bpm) * sr;
        tapeTime = tapeDelay = tapeLow[0] = tapeLow[1] = 0.0;
        tapeGain = 1.0;
        tapeWrite = 4;
        for (auto& b : tape) std::fill(b.begin(), b.begin() + 4, 0.0f);
    }
    bool isDying() const { return tapeState == Tape::dying; }

    void stop(double fadeSeconds, bool reverbToo)
    {
        buildPos = -1.0;
        if (tapeState == Tape::dying) endTape();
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
                    muted = false;
                    muteGain = 1.0;
                    for (int h : s.hitPads) trigger(h, buildVelocity, s, t, true);
                }
                else
                    chunk = std::min(chunk, until);
            }
            renderChunk(L + done, R + done, chunk, s, t);
            if (buildPos >= 0.0)
            {
                stutterAndCut(L + done, R + done, chunk, inc);
                buildPos += inc * chunk;
            }
            if (tapeState != Tape::off)
                runTape(L + done, R + done, chunk);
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
        return reverb.isIdle() && buildPos < 0.0 && tapeState == Tape::off;
    }

private:
    void play(int pad, double velocity, const Settings& s, const Transport& t, bool timed, double beatsShorter)
    {
        if (pad < 0 || pad >= numPads) return;
        if (tapeState == Tape::dying) endTape();         // the new sound starts clean
        choke = false;
        Voice* best = nullptr;
        for (auto& v : voices)
        {
            if (v.active() && v.padIndex() == pad) v.fadeOut(0.02);
            if (best == nullptr || (best->active() && (!v.active() || v.loudness() < best->loudness()))) best = &v;
        }
        best->start(pad, s.pads[(size_t)pad], s.key, velocity, sr, t, timed, beatsShorter);
    }

    // STUTTER repeats ever shorter slices of the build (1/16 notes, then 1/32, 1/64 and 1/128),
    // each up to four times. SILENCE then cuts everything, reverb included, until the hits.
    void stutterAndCut(float* L, float* R, int n, double inc)
    {
        for (int i = 0; i < n; ++i)
        {
            const double at = buildPos + inc * i;
            if (at >= cutAt - 1.0e-9 && cutAt < buildLength - 1.0e-9)
                muted = true;
            else if (at >= stutterFrom && stutterFrom < cutAt - 1.0e-9)
            {
                const double window = cutAt - stutterFrom, y = at - stutterFrom;
                double start = 0.0, width = window * 0.5, beats = 0.25;
                int region = 0;
                for (; region < 3 && y >= start + width; ++region)
                {
                    start += width;
                    beats *= 0.5;
                    if (region < 2) width *= 0.5;
                }
                const int index = (int)((y - start) / beats + 1.0e-9);
                const double into = std::max(0.0, (y - start) - index * beats);
                const int k = std::min((int)(into / inc + 0.5), (int)slice[0].size() - 1);
                if (const int group = region * 4096 + index / 4; group != lastGroup)
                {
                    lastGroup = group;
                    sliceLength = 0;
                }
                if (index % 4 == 0)                       // plays once as it is, and is remembered
                {
                    slice[0][(size_t)k] = L[i];
                    slice[1][(size_t)k] = R[i];
                    sliceLength = std::max(sliceLength, k + 1);
                }
                else
                {
                    L[i] = k < sliceLength ? slice[0][(size_t)k] : 0.0f;
                    R[i] = k < sliceLength ? slice[1][(size_t)k] : 0.0f;
                }
                // Short gaps between the slices.
                const double seconds = into / inc / sr, left = (beats * 0.80 - into) / inc / sr;
                const double g = clamp01(std::min(seconds / 0.0015, left / 0.0015));
                L[i] *= (float)g;
                R[i] *= (float)g;
            }
            if (muted)
            {
                muteGain = std::max(0.0, muteGain - 1.0 / (0.002 * sr));
                L[i] *= (float)muteGain;
                R[i] *= (float)muteGain;
            }
        }
        if (muted && muteGain <= 0.0 && !cleared)
        {
            cleared = true;                               // nothing of the build is left when the hits land
            for (auto& v : voices)
                if (v.active() && !v.isLatched()) v = Voice();
            reverb.clear();
        }
    }

    // What was playing hasn't been heard since the tape started slowing, so it can just go.
    void endTape()
    {
        tapeState = Tape::letGo;
        for (auto& v : voices) v = Voice();
        reverb.clear();
        buildPos = -1.0;
    }

    void runTape(float* L, float* R, int n)
    {
        const int size = (int)tape[0].size();
        for (int i = 0; i < n; ++i)
        {
            const double x = tapeTime / tapeLength, speed = tapeState == Tape::off ? 0.0 : std::pow(std::max(0.0, 1.0 - x), 0.8);
            if (tapeState == Tape::off)
                break;
            if (tapeState == Tape::dying)
            {
                tape[0][tapeWrite] = L[i];
                tape[1][tapeWrite] = R[i];
            }
            double out[2];
            const double back = std::min(tapeDelay, (double)size - 4.0);
            const int whole = (int)back;
            const double f = back - whole, low = 1.0 - std::exp(-twoPi * std::min(0.45, (400.0 + 19600.0 * speed) / sr));
            for (int c = 0; c < 2; ++c)
            {
                const auto old = [&](int d) { int k = (int)tapeWrite - std::max(0, d); while (k < 0) k += size; return (double)tape[c][(size_t)k]; };
                out[c] = hermite(old(whole - 1), old(whole), old(whole + 1), old(whole + 2), f);
                // Darker as it slows.
                tapeLow[c] += low * (out[c] - tapeLow[c]);
                out[c] = mix(tapeLow[c], out[c], speed) * tapeGain * std::min(1.0, speed / 0.10);
            }
            if (tapeState == Tape::dying)
            {
                L[i] = (float)out[0];
                R[i] = (float)out[1];
                tapeWrite = tapeWrite + 1 < (size_t)size ? tapeWrite + 1 : 0;
                tapeDelay += 1.0 - speed;
            }
            else
            {
                // Cut short: a quick fade under whatever comes next.
                L[i] += (float)out[0];
                R[i] += (float)out[1];
                tapeDelay -= speed;
                tapeGain -= 1.0 / (0.006 * sr);
            }
            L[i] = std::min(0.98f, std::max(-0.98f, L[i]));       // this comes after the ceiling
            R[i] = std::min(0.98f, std::max(-0.98f, R[i]));
            tapeTime += 1.0;
            if (tapeState == Tape::dying && tapeTime >= tapeLength)
            {
                endTape();
                tapeState = Tape::off;
                std::fill(L + i + 1, L + n, 0.0f);
                std::fill(R + i + 1, R + n, 0.0f);
            }
            else if (tapeState == Tape::letGo && (tapeGain <= 0.0 || tapeDelay < 2.0))
                tapeState = Tape::off;
        }
    }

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

    // Build and hit: stutter, then silence.
    std::vector<float> slice[2];
    double cutAt = 0.0, stutterFrom = 0.0, muteGain = 1.0;
    int sliceLength = 0, lastGroup = -1;
    bool muted = false, cleared = false;

    // Tape death.
    static constexpr double maxTapeSeconds = 8.0;
    enum class Tape { off, dying, letGo };
    Tape tapeState = Tape::off;
    std::vector<float> tape[2];
    size_t tapeWrite = 0;
    double tapeLength = 1.0, tapeTime = 0.0, tapeDelay = 0.0, tapeGain = 1.0, tapeLow[2] {};
};
} // namespace mage::omen
