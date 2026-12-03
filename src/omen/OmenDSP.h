#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// MAGE Omen's sound engine: risers, drops, impacts, atmospheres, arps, braams and machines, all
// synthesised, and Swallow, which makes the same kinds of thing out of the user's own audio.
//
// Engine is a plain object with no plugin or UI in it. The plugin runs one on the audio
// thread; the waveform preview and the WAV export run their own copy with the same
// settings, so an exported file is the sound you heard. A pad sounds the same every
// time it's played: all randomness comes from its VARIATION number.
namespace mage::omen
{
constexpr int numPads = 8, numMacros = 6, numHits = 3;
enum class Type { riser, drop, impact, atmosphere, arp, swallow, braam, machine };   // saved by number: only add at the end
constexpr int numTypes = 8;

// What a swallowed sound or a machine does with its LENGTH (saved by number).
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

// WARP: what the wobble moves, and how fast it goes, in cycles per beat (0 = one per bar). Saved by number.
enum class WobbleTarget { pitch, filter, volume };
constexpr int numWobbleRates = 8;
constexpr double wobbleRates[numWobbleRates] = { 0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 8.0 };   // 1 bar, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/32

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
    Shape shape = Shape::rise;   // swallowed sounds: what it does with its length
    const Clip* clip = nullptr;  // swallowed sounds: what to play
    // WARP, between the sound and its drive. All of it is off at 0.
    float ring = 0.0f;           // 0..1 ring modulation
    float ringTone = 0.4f;       // 0..1, 20 Hz to 3 kHz
    float reson = 0.0f;          // 0..1 a tuned metal tube
    int resonTune = 0;           // semitones above the key
    float shift = 0.0f;          // -1..1 frequency shift (up to 1.2 kHz either way)
    float crush = 0.0f;          // 0..1 bit and sample rate reduction
    float wobble = 0.0f;         // 0..1
    int wobbleRate = 4;          // index into wobbleRates
    WobbleTarget wobbleTarget = WobbleTarget::filter;
    float shake = 0.0f;          // 0..1 unsteady pitch; only the doom pad sets it
};

inline bool hasShape(Type t) { return t == Type::swallow || t == Type::machine; }
// What a pad does, whatever it's made of.
inline bool risesToPeak(const PadSettings& p) { return p.type == Type::riser || p.type == Type::arp || (hasShape(p.type) && p.shape == Shape::rise); }
inline bool holdsOn(const PadSettings& p)     { return p.type == Type::atmosphere || (hasShape(p.type) && p.shape == Shape::hold); }
inline bool isHit(const PadSettings& p)       { return p.type == Type::impact || p.type == Type::braam || (hasShape(p.type) && p.shape == Shape::hit); }
inline bool hasSub(const PadSettings& p)      { return p.type == Type::drop || isHit(p); }

// Tape death as part of Build and hit (saved by number): the build slows to a stop as the hits
// land, or the hits land and then everything slows to a stop.
enum class TapeBuild { off, intoHit, onHit };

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
    TapeBuild tapeBuild = TapeBuild::off;     // whether Build and hit has one of its own
    float chaos = 0.0f, doom = 0.0f;          // the doom pad, 0..1 each: both at 0 leaves everything alone (see doomed)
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

// The doom pad moves many knobs at once. CHAOS makes every sound wilder and less steady, DOOM makes
// it heavier, darker and bigger. A knob that's already further that way stays where it is, and
// nothing that decides when a sound peaks or lands is touched.
inline Settings doomed(Settings s)
{
    const float c = std::min(1.0f, std::max(0.0f, s.chaos)), d = std::min(1.0f, std::max(0.0f, s.doom));
    if (c <= 0.0f && d <= 0.0f) return s;
    const auto up = [](float& v, float target, float amount) { if (target > v) v += (target - v) * amount; };
    // Roughly how much louder the drive, the reverb and an atmosphere's layers make a sound, in dB.
    const auto driven = [](float a)
    {
        const double g = 1.0 + a * a * 40.0;
        return 20.0 * std::log10(mix(1.0, g * 0.55 / std::tanh(0.55 * g), std::min(1.0, a * 10.0)));
    };
    const auto loudness = [&](const PadSettings& p)
    {
        double sum = 0.01;
        for (int i = 0; i < 4; ++i) sum += p.macro[(size_t)i] * p.macro[(size_t)i];
        return driven(p.drive) * 0.25 + p.space * 7.0 + (p.type == Type::atmosphere ? 8.0 * std::log10(sum) : 0.0);
    };
    for (auto& p : s.pads)
    {
        auto& m = p.macro;
        const double before = loudness(p);
        switch (p.type)
        {
            case Type::riser:      up(m[0], 1.0f, c); up(m[2], 1.0f, c); up(m[3], 0.85f, c); up(m[4], 0.9f, c); up(m[1], 0.7f, d); break;
            case Type::drop:       up(m[0], 1.0f, c); up(m[3], 1.0f, c); up(m[2], 0.8f, d); up(m[4], 0.75f, d); up(m[5], 0.9f, d); break;
            case Type::impact:     up(m[1], 1.0f, c); up(m[2], 0.9f, c); up(m[5], 1.0f, c);
                                   up(m[0], 1.0f, d); up(m[3], 0.85f, d); up(m[4], 1.0f, d); break;
            case Type::atmosphere: up(m[2], 0.6f, c); up(m[3], 1.0f, c); up(m[4], 1.0f, c); up(m[0], 1.0f, d); up(m[5], 0.6f, d); break;
            case Type::arp:        up(m[2], 0.8f, c); up(m[3], 1.0f, c); up(m[5], 1.0f, c); up(m[1], 0.7f, c); break;
            case Type::braam:      up(m[0], 0.95f, c); up(m[1], 1.0f, c); up(m[2], 1.0f, d); up(m[4], 0.7f, d); break;
            case Type::machine:    up(m[1], 0.9f, c); up(m[3], 0.9f, c); up(m[5], 1.0f, c); up(m[0], 1.0f, d); break;
            case Type::swallow:    up(m[1], 0.8f, c); up(m[2], 0.7f, c); up(m[4], 0.9f, c); up(m[3], 1.0f, d); break;
        }
        p.shake = c;
        up(p.width, 1.7f, c);
        up(p.drive, 0.35f, c);
        up(p.drive, 0.7f, d);
        const float closed = risesToPeak(p) ? 4000.0f : 2200.0f;
        if (p.filterHz > closed) p.filterHz *= std::pow(closed / p.filterHz, d);
        up(p.space, 0.65f, d);
        if (hasSub(p))
        {
            up(p.sub, 0.9f, d);
            up(p.subSeconds, 4.0f, d);
        }
        // Bigger should come from the sound more than from the volume.
        static constexpr float trimC[numTypes] = { 0.0f, 0.0f, 0.0f, 1.5f, 1.5f, 0.0f, 1.5f, 2.0f },
                               trimD[numTypes] = { 0.0f, -1.0f, -1.0f, 2.5f, 2.0f, -1.0f, 2.0f, 1.0f };
        p.levelDb -= (float)(loudness(p) - before) + trimC[(int)p.type] * c + trimD[(int)p.type] * d;
    }
    up(s.spaceSize, 0.9f, d);
    if (s.spaceTone > 0.25f) s.spaceTone += (0.25f - s.spaceTone) * d;
    return s;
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
    void settle(double x) { ic1 = 0; ic2 = x; }      // as if x had been coming in for a while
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

// Moves every frequency by the same number of Hz (two all-pass chains 90 degrees apart, by Olli Niemitalo).
struct Shifter
{
    struct Chain
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double tick(double x, double a2)
        {
            const double y = a2 * (x + y2) - x2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return y;
        }
    };
    Chain a[4], b[4];
    double held = 0.0;
    double tick(double x, double c, double s)
    {
        static constexpr double ka[4] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
        static constexpr double kb[4] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
        double i = x, q = x;
        for (int k = 0; k < 4; ++k) { i = a[k].tick(i, ka[k] * ka[k]); q = b[k].tick(q, kb[k] * kb[k]); }
        const double delayed = held;
        held = i;
        return delayed * c + q * s;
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
        rises = risesToPeak(p);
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
        clickFall = std::exp(-1.0 / (0.005 * sr));
        for (auto& f : pink) f.prepare(sr);
        for (auto& f : sideHp) f.set(130.0, sr);
        for (auto& w : wander) w.start(rng);
        shakeRng.seed((uint32_t)p.variation * 6271u + 17u);      // its own, so it doesn't change the rest of the sound
        shakeWander.start(shakeRng);
        setUp();
        control(p, key, t, true);
    }

    // Memory for RESON (two channels, `size` samples each). The engine owns it.
    void lend(float* memory, int size) { tube = memory; tubeSize = size; }
    static int tubeSizeFor(double sampleRate) { return (int)(sampleRate / 15.0) + 8; }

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
            if (!ringing) switch (type)
            {
                case Type::riser:      riser(l, r); break;
                case Type::drop:       drop(l, r, inc); break;
                case Type::impact:     impact(l, r); break;
                case Type::atmosphere: atmosphere(l, r); break;
                case Type::arp:        arp(l, r, t); break;
                case Type::swallow:    swallow(l, r); break;
                case Type::braam:      braam(l, r, t); break;
                case Type::machine:    machine(l, r, inc); break;
            }
            if (!on && reson > 0.0005 && tubeLevel > 1.0e-4 && fadeStep <= 0.0)
            {
                on = ringing = true;                // the sound is over, but the tube still rings
                ringFrom = time;
                subEnv = 0.0;
            }
            if (ringing && (tubeLevel < 3.0e-5 || time > ringFrom + 3.0) && fadeStep <= 0.0)
                fadeStep = 1.0 / (0.01 * sr);
            warp(l, r);
            pos += inc;
            time += 1.0 / sr;

            // Drive, filter, width, level.
            if (driveAmt > 0.0005)
            {
                const double g = 1.0 + driveAmt * driveAmt * 40.0, w = std::min(1.0, driveAmt * 10.0);
                const double comp = 0.55 / std::tanh(0.55 * g);
                if (!driving && time > 0.01)        // turned up mid-sound: carry on from where the sound is
                {
                    shaper[0].x1 = l * g;
                    shaper[1].x1 = r * g;
                }
                driving = true;
                l = mix(l, shaper[0].tick(l * g) * comp, w);
                r = mix(r, shaper[1].tick(r * g) * comp, w);
            }
            else
                driving = false;
            if (filterOn)
            {
                if (!filtering && time > 0.01)
                {
                    tone[0].settle(l);
                    tone[1].settle(r);
                }
                tone[0].tick(l); l = tone[0].lp;
                tone[1].tick(r); r = tone[1].lp;
            }
            filtering = filterOn;
            const double mid = 0.5 * (l + r);
            const double side = sideHp[0].hp(0.5 * (l - r)) * width;   // lows stay in the middle
            double g = gain * fade * swell * wobbleGain;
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
            case Type::swallow: return 0.50;
            case Type::braam:   return 0.55;
            case Type::machine: return 0.50;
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
        else if (type == Type::machine)
        {
            // Cogs: they ring briefly when a tooth lands on them.
            const double base = 310.0 * std::pow(2.0, 0.4 * rng.bi());
            for (int i = 0; i < maxPartials; ++i)
                partials[i].set(std::min(base * ratio[i], sr * 0.42), sr, (0.030 + 0.075 * partDecay[i]) / (1.0 + 0.05 * i), 0.0, 0.0);
        }
        if (hasShape(type) && shape == Shape::hold)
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
        const double dt = controlStep / sr;
        const double lfo = controlWarp(p, t, jump);
        const double closed = cutoff * (wobbleOn == (int)WobbleTarget::filter ? std::pow(2.0, -6.0 * wobbleAmt * lfo) : 1.0);
        filterOn = closed < 19900.0;
        if (filterOn)
            for (auto& f : tone) f.set(std::max(60.0, closed), 0.75 + (wobbleOn == (int)WobbleTarget::filter ? 1.2 * wobbleAmt : 0.0), sr);

        // Whatever rises still arrives in tune.
        smooth(shake, p.shake, jump);
        const double wobble = shakeWander.tick(shakeRng, (2.0 + 5.0 * shake) * dt);
        bent = shake < 1.0e-6 ? 0.0 : 1.4 * shake * wobble * (risesToPeak(p) ? std::sqrt(1.0 - progress()) : 0.6);
        pitchWobble = wobbleOn == (int)WobbleTarget::pitch ? -12.0 * wobbleAmt * wobbleAmt * lfo : 0.0;
        if (pitchWobble != 0.0) bent += pitchWobble;
        switch (type)
        {
            case Type::riser:      controlRiser(t); break;
            case Type::drop:       controlDrop(); break;
            case Type::impact:     controlImpact(); break;
            case Type::atmosphere: controlAtmosphere(p, t, dt); break;
            case Type::arp:        controlArp(p); break;
            case Type::swallow:    controlSwallow(p, t, dt); break;
            case Type::braam:      controlBraam(dt); break;
            case Type::machine:    controlMachine(t, dt); break;
        }
    }

    // ---- WARP ----
    // Returns where the wobble is: 0 = the sound as it is, 1 = as far as it goes. Counted back from
    // the peak for whatever rises, so the peak is always at full strength.
    double controlWarp(const PadSettings& p, const Transport& t, bool jump)
    {
        smooth(ring, p.ring, jump);
        smooth(ringTone, p.ringTone, jump);
        smooth(reson, p.reson, jump);
        smooth(resonTune, p.resonTune, jump);
        smooth(shift, p.shift, jump);
        smooth(crush, p.crush, jump);
        smooth(wobbleAmt, p.wobble, jump);
        if (ring > 0.0005) ringInc = 20.0 * std::pow(150.0, ringTone) / sr;
        if (std::abs(shift) > 0.02) shiftInc = twoPi * 1200.0 * shift * std::abs(shift) / sr;
        if (reson > 0.0005)
        {
            const double loop = sr / noteHz(48 + root + resonTune), t60 = 0.12 * std::pow(2.0, reson * 4.3);               // 0.12 .. 2.4 s
            tubeBack = std::pow(10.0, -3.0 * loop / sr / t60);
            tubeIn = std::sqrt(1.0 - tubeBack * tubeBack);
            tubeDamp = 1.0 - std::exp(-twoPi * std::min(0.45, (2500.0 + 6000.0 * reson) / sr));
            tubeDelay = std::min((double)tubeSize - 4.0, loop - (1.0 - tubeDamp) / tubeDamp);      // the damping is late too
        }
        wobbleOn = wobbleAmt > 0.0005 ? (int)p.wobbleTarget : -1;
        wobbleRate = wobbleRates[(size_t)std::min(std::max(p.wobbleRate, 0), numWobbleRates - 1)];
        if (wobbleRate <= 0.0) wobbleRate = 1.0 / std::max(1.0, t.beatsPerBar);
        return wobbleOn < 0 ? 0.0 : 0.5 - 0.5 * std::cos(twoPi * wobbleRate * (rises ? std::max(0.0, lenBeats - pos) : pos));
    }

    void warp(double& l, double& r)
    {
        if (ring > 0.0005)
        {
            ringPhase += ringInc;
            if (ringPhase >= 1.0) ringPhase -= 1.0;
            const double c = 1.0 - ring + ring * 1.3 * std::sin(twoPi * ringPhase);
            l *= c;
            r *= c;
        }
        if (std::abs(shift) > 0.02)
        {
            if (!shifting) { shifters[0] = shifters[1] = Shifter(); shifting = true; }
            shiftPhase += shiftInc;
            if (shiftPhase > twoPi) shiftPhase -= twoPi;
            if (shiftPhase < 0.0) shiftPhase += twoPi;
            const double c = std::cos(shiftPhase), q = std::sin(shiftPhase), w = std::min(1.0, (std::abs(shift) - 0.02) * 25.0);
            l = mix(l, shifters[0].tick(l, c, q), w);
            r = mix(r, shifters[1].tick(r, c, q), w);
        }
        else
            shifting = false;
        if (reson > 0.0005 && tube != nullptr)
        {
            if (!tubeOn)
            {
                std::fill(tube, tube + 2 * tubeSize, 0.0f);
                tubeOn = true;
                tubeWrite = 0;
                tubeNow = tubeDelay;
                tubeFeed = time < 0.002 ? 1.0 : 0.0;                // switched on halfway through: fade in, so nothing clicks
                tubeLow[0] = tubeLow[1] = tubeLevel = 0.0;
            }
            tubeNow += 0.002 * (tubeDelay - tubeNow);
            tubeFeed = std::min(1.0, tubeFeed + 1.0 / (0.02 * sr));
            double x[2] = { l, r }, loud = 0.0;
            for (int c = 0; c < 2; ++c)
            {
                float* b = tube + c * tubeSize;
                double at = tubeWrite - tubeNow;
                while (at < 0.0) at += tubeSize;
                const int i0 = std::min((int)at, tubeSize - 1), i1 = i0 + 1 < tubeSize ? i0 + 1 : 0;
                const double d = mix(b[i0], b[i1], at - i0);
                tubeLow[c] += tubeDamp * (d - tubeLow[c]);
                b[tubeWrite] = (float)(x[c] * tubeIn * tubeFeed + tubeLow[c] * tubeBack + 1.0e-20);
                const double wet = std::tanh(tubeLow[c] * 1.5);
                loud = std::max(loud, std::abs(wet));
                x[c] = x[c] * (1.0 - 0.85 * reson) + wet * std::min(1.0, reson * 2.5);
            }
            if (++tubeWrite >= tubeSize) tubeWrite = 0;
            tubeLevel = std::max(loud, tubeLevel * (1.0 - 1.0 / (0.04 * sr)));
            l = x[0];
            r = x[1];
        }
        else
            tubeOn = false;
        if (crush > 0.0005)
        {
            // Fewer bits, and samples held longer: 24 kHz down to 900 Hz.
            crushPhase += 24000.0 * std::pow(2.0, -4.7 * crush) / sr;
            if (crushPhase >= 1.0)
            {
                crushPhase = crushPhase >= 2.0 ? 0.0 : crushPhase - 1.0;
                // The steps are closer together where it's quiet, so a swell doesn't start with nothing.
                const double steps = std::pow(2.0, 9.0 - 6.8 * crush);
                const auto step = [steps](double x)
                {
                    const double y = std::round(std::sqrt(std::abs(x)) * steps) / steps;
                    return x < 0.0 ? -y * y : y * y;
                };
                crushed[0] = step(l);
                crushed[1] = step(r);
            }
            const double w = std::min(1.0, crush * 10.0);
            l = mix(l, crushed[0], w);
            r = mix(r, crushed[1], w);
        }
        if (wobbleOn == (int)WobbleTarget::volume || wobbleGain < 1.0)
        {
            const double x = wobbleRate * (rises ? std::max(0.0, lenBeats - pos) : pos);
            const double to = wobbleOn == (int)WobbleTarget::volume ? 1.0 - wobbleAmt * (0.5 - 0.5 * std::cos(twoPi * x)) : 1.0;
            wobbleGain += (1.0 - std::exp(-1.0 / (0.0015 * sr))) * (to - wobbleGain);
            if (to >= 1.0 && wobbleGain > 0.99999) wobbleGain = 1.0;
        }
    }

    // ---- Braam: BITE, GROWL, STACK, SWELL, BEND, PULSE ----
    void controlBraam(double dt)
    {
        // PULSE blasts again every 2 beats, every beat or every half beat.
        blastBeats = m[5] < 0.05 ? 0.0 : m[5] < 0.40 ? 2.0 : m[5] < 0.75 ? 1.0 : 0.5;
        if (blastBeats >= lenBeats) blastBeats = 0.0;
        const double late = clamp01((progress() - 0.55) / 0.45);
        droop = -12.0 * m[4] * late * late - 0.9 * std::exp(-time / 0.045);
        const double rough = 27.0 * (1.0 + 0.25 * wander[0].tick(rng, 2.5 * dt));
        growlPhase += rough * dt;
        growlPhase -= std::floor(growlPhase);
        const double throat = std::sin(twoPi * growlPhase);
        growl = 1.0 - 0.45 * m[1] * (0.5 - 0.5 * throat);
        const double open = blast * (0.75 + 0.25 * blastFade);
        const double fc = 120.0 * std::pow(2.0, (1.8 + 4.2 * m[0]) * open + 1.3 * m[1] * throat * open);
        for (int c = 0; c < 2; ++c)
        {
            filt[c].set(std::min(fc, 16000.0), 1.1, sr);
            filt[2 + c].set(std::min(fc * 1.5, 18000.0), 0.7, sr);
            filt[4 + c].set(700.0 + 1800.0 * m[0], 0.8, sr);
        }
        // Octaves and fifths on the key note. The last four come in with STACK.
        static constexpr double notesUp[maxSaws] = { 0, 0, 12, 12, 12, 24, 12, 19, 24, 31 };
        for (int i = 0; i < maxSaws; ++i)
            sawInc[i] = noteHz(24 + root + bent + droop + notesUp[i]) * std::pow(2.0, detune[i] * (7.0 + 9.0 * m[2]) / 1200.0) / sr;
        subInc = noteHz(24 + root + bent + droop) / sr;
    }

    void braam(double& l, double& r, const Transport& t)
    {
        const bool over = pos >= lenBeats - 1.0e-9;
        const double stretch = blastBeats > 0.0 ? blastBeats : lenBeats;
        const double into = over ? stretch : pos - std::floor(pos / stretch + 1.0e-9) * stretch, at = clamp01(into / stretch);
        if (!over)
        {
            const double swellBeats = 0.7 * m[3] * stretch, seconds = std::max(0.0, into) * 60.0 / t.bpm;
            double to = std::min(1.0, seconds / 0.008);
            if (swellBeats > 0.01)
            {
                const double k = 3.5, x = std::min(1.0, into / swellBeats);
                to *= mix(std::min(1.0, (1.0 - m[3]) * (1.0 - m[3])), 1.0, (std::exp(k * x) - 1.0) / (std::exp(k) - 1.0));
            }
            blastFade = std::exp(-1.1 * std::max(0.0, into - swellBeats) / stretch);
            to *= blastFade;
            if (blastBeats > 0.0) to *= std::min(1.0, (1.0 - at) / 0.14);          // a breath between blasts
            blast += (1.0 - std::exp(-1.0 / (0.003 * sr))) * (to - blast);
        }
        else
        {
            blast *= std::exp(-1.0 / (0.11 * sr));
            landed += 1.0 / sr;
            if (blast < 3.0e-5 && (subAmt < 0.001 || subFade(landed) <= 0.0)) { on = false; return; }
        }
        phase += subInc;
        if (phase >= 1.0) phase -= 1.0;
        subSine = std::sin(twoPi * phase) * 0.7;
        subEnv = over ? subFade(landed) * subHeld : (subHeld = std::min(1.0, blast * 1.4));

        double bl = 0.0, br = 0.0;
        for (int i = 0; i < maxSaws; ++i)
        {
            const double v = saws[i].tick(sawInc[i]) * (i < 6 ? 1.0 : 1.25 * m[2]);
            bl += v * sawL[i];
            br += v * sawR[i];
        }
        const double push = 1.4 + 2.2 * m[0] + 1.2 * m[1];
        filt[0].tick(bl * 0.22); filt[1].tick(br * 0.22);
        filt[2].tick(throatShaper[0].tick(filt[0].lp * push));
        filt[3].tick(throatShaper[1].tick(filt[1].lp * push));
        filt[4].tick(noise()); filt[5].tick(noise());
        const double breath = 0.10 * m[0] + 0.14 * m[1], level2 = blast * growl;
        l = (filt[2].lp + filt[4].bp * breath * blast) * level2;
        r = (filt[3].lp + filt[5].bp * breath * blast) * level2;
    }

    // ---- Machine: MOTOR, GEARS, SIREN, SCRAPE, SPEED, RUST ----
    void controlMachine(const Transport& t, double dt)
    {
        controlHold(t);
        const double at = progress(), jitter = wander[0].tick(rng, 5.0 * dt) * m[5];
        // How fast it's turning: it arrives at full speed on the peak, or runs down to nothing.
        turning = shape == Shape::rise ? mix(0.12, 1.0, std::pow(at, 1.3)) : shape == Shape::hit ? 1.0 - 0.6 * at
                : shape == Shape::die ? std::pow(1.0 - at, 0.8) : 1.0;
        tapeSpeed = shape == Shape::die ? turning : 1.0;
        static constexpr double teeth[4] = { 1.0, 2.0, 4.0, 8.0 }, wail[4] = { 8.0, 4.0, 2.0, 1.0 };
        const int gearing = std::min(3, (int)(m[4] * 4.0));
        toothRate = teeth[gearing];
        const double settled = rises ? 1.0 - at : 1.0;

        // Motor: a growling engine on the key note. Its pistons shake it.
        const double motorHz = noteHz(24 + root + bent + 0.8 * jitter * settled) * turning;
        static constexpr double gearRatio[4] = { 1.0, 1.0, 2.0, 3.0 };
        for (int i = 0; i < 4; ++i)
            sawInc[i] = motorHz * gearRatio[i] * std::pow(2.0, detune[i] * 9.0 / 1200.0) / sr;
        pistonInc = motorHz * 0.25 / sr;

        // Siren: wails between the key note and its fifth, or rides the speed.
        double up = 0.0;
        if (shape == Shape::hold) up = 7.0 * (0.5 - 0.5 * std::cos(twoPi * pos / wail[gearing]));
        if (shape == Shape::rise) up = -24.0 * std::pow(1.0 - at, 1.2);
        if (shape == Shape::hit)  up = -12.0 * at;
        const double sirenHz = noteHz(60 + root + bent + up + 0.5 * jitter * settled) * (shape == Shape::die ? std::max(0.02, turning) : 1.0);
        for (int i = 4; i < 8; ++i)
            sawInc[i] = sirenHz * (i == 7 ? 0.5 : 1.0) * std::pow(2.0, detune[i] * 11.0 / 1200.0) / sr;

        for (int c = 0; c < 2; ++c)
        {
            filt[c].set(std::max(90.0, (500.0 + 2200.0 * m[5]) * (0.35 + 0.65 * turning)), 1.0, sr);
            filt[2 + c].set(std::max(120.0, sirenHz * 2.2), 0.9, sr);
            for (int k = 0; k < 3; ++k)
            {
                static constexpr double squeal[3] = { 1150.0, 2650.0, 4700.0 };
                const double drift = wander[1 + k].tick(rng, (1.5 + 1.1 * k) * dt);
                filt[4 + c * 3 + k].set(squeal[k] * std::pow(2.0, 0.8 * drift + 0.05 * c) * (0.4 + 0.6 * turning), 18.0 - 8.0 * m[5], sr);
            }
            filt[10 + c].set(3200.0, 0.8, sr);
        }
        // Metal dragged over metal catches and slips.
        const double grab = wander[5].tick(rng, (6.0 + 14.0 * m[4]) * dt) * 0.5 + 0.5;
        slip = 0.15 + 0.85 * grab * grab;
    }

    void machine(double& l, double& r, double inc)
    {
        const double env = shapeEnvelope(0.30);
        if (!on) return;

        // Teeth land on the grid. A rise doubles its speed twice on the way; a dying machine's teeth slow down.
        long tooth = 0;
        if (shape == Shape::rise)
        {
            const double p = progress(), rate = toothRate * (p < 0.5 ? 0.5 : p < 0.75 ? 1.0 : 2.0);
            tooth = -(long)std::ceil(std::max(0.0, lenBeats - pos) * rate - 1.0e-6) + (p < 0.5 ? 0 : p < 0.75 ? 1000000 : 2000000);
        }
        else if (shape == Shape::die) { toothAt += inc * toothRate * turning; tooth = (long)toothAt; }
        else tooth = (long)std::floor(pos * toothRate + 1.0e-6);
        if (tooth != lastTooth && pos < lenBeats + (shape == Shape::hold ? 1.0e9 : -1.0e-6))
        {
            lastTooth = tooth;
            const double hard = (tooth % 4 == 0 ? 1.0 : 0.62) * (1.0 - 0.5 * m[5] * rng.uni());
            for (int i = 0; i < maxPartials; ++i)
                partials[i].re += hard * std::pow(1.0 + i, -0.35) * rng.range(0.5, 1.0);
            click = hard;
        }
        click *= clickFall;

        double ml = 0.0, mr = 0.0, sl = 0.0, sr2 = 0.0;
        if (m[0] > 0.001)
        {
            pistonAt += pistonInc;
            if (pistonAt >= 1.0) pistonAt -= 1.0;
            const double beat = 0.45 + 0.55 * std::pow(0.5 + 0.5 * std::sin(twoPi * pistonAt), 2.0);
            for (int i = 0; i < 4; ++i)
            {
                const double v = saws[i].tick(sawInc[i]) * (i == 3 ? 0.5 : 1.0);
                ml += v * sawL[i];
                mr += v * sawR[i];
            }
            filt[0].tick(ml * 0.45 * beat + 0.10 * noise() * m[5]); filt[1].tick(mr * 0.45 * beat + 0.10 * noise() * m[5]);
            l += throatShaper[0].tick(filt[0].lp * (1.5 + 2.5 * m[5])) * m[0] * 0.75;
            r += throatShaper[1].tick(filt[1].lp * (1.5 + 2.5 * m[5])) * m[0] * 0.75;
        }
        if (m[1] > 0.001)
        {
            double gl = 0.0, gr = 0.0;
            for (int i = 0; i < maxPartials; ++i)
            {
                const double v = partials[i].tick();
                gl += v * partL[i];
                gr += v * partR[i];
            }
            filt[10].tick(noise()); filt[11].tick(noise());
            l += (gl * 0.34 + filt[10].bp * click * 2.0) * m[1];
            r += (gr * 0.34 + filt[11].bp * click * 2.0) * m[1];
        }
        if (m[2] > 0.001)
        {
            for (int i = 4; i < 8; ++i)
            {
                const double v = saws[i].tick(sawInc[i]);
                sl += v * sawL[i];
                sr2 += v * sawR[i];
            }
            filt[2].tick(sl * 0.4); filt[3].tick(sr2 * 0.4);
            l += (filt[2].lp * 0.55 + filt[2].bp * 0.45) * m[2] * 0.8;
            r += (filt[3].lp * 0.55 + filt[3].bp * 0.45) * m[2] * 0.8;
        }
        if (m[3] > 0.001)
        {
            const double nl = noise(), nr = noise();
            double a = 0.0, b = 0.0;
            for (int k = 0; k < 3; ++k)
            {
                filt[4 + k].tick(nl);
                filt[7 + k].tick(nr);
                a += filt[4 + k].bp;
                b += filt[7 + k].bp;
            }
            slipNow += 0.004 * (slip - slipNow);
            l += a * slipNow * m[3] * 2.0;
            r += b * slipNow * m[3] * 2.0;
        }
        l *= env;
        r *= env;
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
        const double hz = noteHz(60 + root + bent - 36.0 * m[0] * std::pow(1.0 - p, 1.15));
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
        const double hz = noteHz(24 + root + pitchWobble + 48.0 * m[0] * shapeNow) * (1.0 + 3.0 * m[3] * std::exp(-time / 0.012));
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
        const double knock = m[3] * filt[2].bp * 1.1 * std::exp(-time / 0.007);
        l = (sub * 0.72 + filt[0].lp * rum) * loud + knock;
        r = (sub * 0.72 + filt[1].lp * rum) * loud + knock;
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
        const double f = noteHz(24 + root + pitchWobble) * (1.0 + (3.0 + 4.0 * m[4]) * std::exp(-time / 0.026));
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
            sawInc[i] = noteHz(36 + root + bent + semitones[i]) * std::pow(2.0, cents / 1200.0) / sr;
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
            rubInc[i] = noteHz(36 + root + bent + rub[i]) * std::pow(2.0, detune[i] * 7.0 / 1200.0) / sr;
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
        const double hz = noteHz(48 + root + bent + chord.notes[d % chord.size] + 12 * (d / chord.size));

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

    // ---- Swallow: BEND, SMEAR, REVERSE, GIANT, BRIGHT, SURGE ----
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
                phase += noteHz(24 + root + pitchWobble) * (1.0 + 4.0 * std::exp(-time / 0.026)) / sr;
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
        clipRate = p.clip->sampleRate / sr * std::pow(2.0, (clipTune + bend + bent) / 12.0) * tapeSpeed;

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
    bool on = false, held = false, letGoAtLength = false, filterOn = false, filtering = false, driving = false;
    int pad = 0, untilControl = 0;
    Type type = Type::riser;
    Shape shape = Shape::rise;
    const Clip* clip = nullptr;               // only compared and read while it's still the pad's clip
    double sr = 44100.0, noiseScale = 1.0, lenBeats = 4.0, pos = 0.0, time = 0.0, vel = 1.0;
    double m[numMacros] {}, root = 0.0, gain = 1.0, width = 1.0, driveAmt = 0.0, cutoff = 20000.0, send = 0.0;
    double fade = 1.0, fadeStep = 0.0, level = 0.0;
    double shake = 0.0, bent = 0.0;           // the doom pad's unsteady pitch, and where it is now in semitones
    Random shakeRng;
    Wander shakeWander;
    Random rng;
    Saw saws[maxSaws];
    double sawInc[maxSaws] {}, sawL[maxSaws] {}, sawR[maxSaws] {}, detune[maxSaws] {};
    Partial partials[maxPartials];
    double ratio[maxPartials] {}, partL[maxPartials] {}, partR[maxPartials] {}, partPhase[maxPartials] {}, partDecay[maxPartials] {};
    Svf filt[12], tone[2];
    OnePole sideHp[1];
    Shaper shaper[2];
    Pink pink[2];
    Wander wander[8];
    double toneMs = 0.0676, phase = 0.0, gate = 1.0, tailAmp = 1.0, rumble = 1.0, tailSeconds = 1.0, burstAt[3] {}, debrisPan[3] {};
    double amp = 0.0, ampStep = 0.0, gust = 1.0, choirAir = 0.5, rubInc[6] {}, rubAmp[6] {}, rubPhase[6] {};

    // WARP.
    bool rises = false, shifting = false, tubeOn = false, ringing = false;
    double ring = 0.0, ringTone = 0.0, reson = 0.0, resonTune = 0.0, shift = 0.0, crush = 0.0, wobbleAmt = 0.0;
    double ringInc = 0.0, ringPhase = 0.0, shiftInc = 0.0, shiftPhase = 0.0, crushPhase = 1.0, crushed[2] {};
    double wobbleRate = 1.0, wobbleGain = 1.0, pitchWobble = 0.0, ringFrom = 0.0;
    int wobbleOn = -1, tubeSize = 0, tubeWrite = 0;
    float* tube = nullptr;
    double tubeDelay = 100.0, tubeNow = 100.0, tubeBack = 0.0, tubeIn = 1.0, tubeDamp = 1.0, tubeLow[2] {}, tubeLevel = 0.0, tubeFeed = 1.0;
    Shifter shifters[2];

    // Braams and machines.
    Shaper throatShaper[2];
    double blast = 0.0, blastFade = 1.0, blastBeats = 0.0, droop = 0.0, growl = 1.0, growlPhase = 0.0, subInc = 0.0, subHeld = 0.0;
    double turning = 1.0, toothRate = 2.0, toothAt = 0.0, click = 0.0, clickFall = 0.99, pistonInc = 0.0, pistonAt = 0.0, slip = 0.5, slipNow = 0.3;
    long lastTooth = -99999999;

    // Swallowed sounds.
    static constexpr int maxGrains = 24;
    struct Grain { bool on = false; double pos = 0.0, inc = 1.0, t = 0.0, dt = 0.001, gl = 0.7, gr = 0.7; };
    std::array<Grain, maxGrains> grains;
    double tapeSpeed = 1.0, clipTune = 0.0, clipRate = 1.0, readAt = 0.0, readLow = 0.0, untilGrain = 0.0, scan = 0.0, flutter = 0.0;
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
        tubeSize = Voice::tubeSizeFor(sr);
        tubes.assign((size_t)tubeSize * 2 * voices.size(), 0.0f);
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
        tapeInBuild = false;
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
        if (tapeState == Tape::dying) endTape();         // (which would call the new build off too)
        tapeInBuild = false;
        buildPos = 0.0;
        buildLength = lengthInBeats(s.pads[(size_t)s.buildPad].length, t.beatsPerBar);
        buildVelocity = velocity;
        muted = cleared = false;
        muteGain = 1.0;
        // The build peaks where the silence starts.
        const double gap = std::min(silenceInBeats[(size_t)std::min(std::max(s.silence, 0), numSilences - 1)], buildLength * 0.5);
        cutAt = buildLength - gap;
        dyingAt = peakAt = cutAt;
        if (s.tapeBuild == TapeBuild::intoHit)
        {
            // Only 1/1.8 of what plays during a tape death is heard before it stops, so the build
            // peaks early enough to get there (on a 1/32 note, to keep its rhythm on the grid).
            const double dying = std::min(cutAt * 0.5, tapeSeconds(s, t) * t.bpm / 60.0);
            dyingAt = cutAt - dying;
            peakAt = std::min(cutAt, dyingAt + std::ceil(dying / 1.8 * 8.0) / 8.0);
        }
        stutterFrom = dyingAt - std::min(stutterInBeats(s.stutter, t.beatsPerBar), dyingAt);
        play(s.buildPad, velocity, s, t, true, buildLength - peakAt);
    }
    bool isBuilding() const { return buildPos >= 0.0; }
    double buildProgress() const { return buildPos < 0.0 ? -1.0 : clamp01(buildPos / buildLength); }

    // Everything that's sounding slows to a stop, like a tape losing power.
    void startTapeDeath(const Settings& s, const Transport& t)
    {
        if (tapeState == Tape::dying && tapeInBuild)     // it's slowing already: just no hits at the end
        {
            tapeInBuild = false;
            buildPos = -1.0;
            return;
        }
        if (isSilent() || tapeState != Tape::off) return;
        const bool nothingToHear = buildPos >= 0.0 && muted;
        buildPos = -1.0;
        if (nothingToHear)
        {
            endTape();
            tapeState = Tape::off;
            return;
        }
        startTape(tapeSeconds(s, t) * sr);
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
        const Settings& heard = withDoom(s);
        int done = 0;
        while (done < n)
        {
            int chunk = std::min({ n - done, (int)sendL.size(), 64 });   // short, so the subs hand over smoothly
            if (buildPos >= 0.0)
            {
                const int until = (int)std::min(1.0e9, std::ceil((buildLength - buildPos) / inc - 1.0e-6));
                if (until <= 0)
                {
                    if (tapeInBuild) endBuildTape();
                    buildPos = -1.0;
                    muted = false;
                    muteGain = 1.0;
                    for (int h : s.hitPads) trigger(h, buildVelocity, s, t, true);
                    if (s.tapeBuild == TapeBuild::onHit)
                    {
                        tapeState = Tape::off;
                        startTapeDeath(s, t);
                    }
                }
                else
                {
                    chunk = std::min(chunk, until);
                    if (dyingAt < cutAt && tapeState != Tape::dying && !tapeInBuild)
                    {
                        const auto samples = [&](double beats) { return (int)std::min(1.0e9, std::ceil((beats - buildPos) / inc - 1.0e-6)); };
                        if (const int before = samples(dyingAt); before > 0)
                            chunk = std::min(chunk, before);
                        else if (!muted)
                        {
                            startTape(std::max(1, samples(cutAt)));
                            tapeInBuild = true;
                        }
                    }
                }
            }
            renderChunk(L + done, R + done, chunk, heard, t);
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
    const Settings& withDoom(const Settings& s)
    {
        if (s.chaos <= 0.0f && s.doom <= 0.0f) return s;
        shaped = doomed(s);
        return shaped;
    }

    void play(int pad, double velocity, const Settings& s, const Transport& t, bool timed, double beatsShorter)
    {
        if (pad < 0 || pad >= numPads) return;
        if (tapeState == Tape::dying && !tapeInBuild) endTape();         // the new sound starts clean
        choke = false;
        Voice* best = nullptr;
        for (auto& v : voices)
        {
            if (v.active() && v.padIndex() == pad) v.fadeOut(0.02);
            if (best == nullptr || (best->active() && (!v.active() || v.loudness() < best->loudness()))) best = &v;
        }
        best->start(pad, withDoom(s).pads[(size_t)pad], s.key, velocity, sr, t, timed, beatsShorter);
        best->lend(tubes.data() + (best - voices.data()) * 2 * tubeSize, tubeSize);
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
            else if (at >= stutterFrom && at < dyingAt - 1.0e-9)
            {
                const double window = dyingAt - stutterFrom, y = at - stutterFrom;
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
            clearBuild();
    }

    // Nothing of the build is left when the hits land.
    void clearBuild()
    {
        cleared = true;
        for (auto& v : voices)
            if (v.active() && !v.isLatched()) v = Voice();
        reverb.clear();
    }

    static double tapeSeconds(const Settings& s, const Transport& t)
    {
        return std::min(maxTapeSeconds, lengthInBeats(std::min(std::max(s.tapeLength, 0), 3), t.beatsPerBar) * 60.0 / t.bpm);
    }

    void startTape(double samples)
    {
        tapeState = Tape::dying;
        tapeLength = samples;
        tapeTime = tapeDelay = tapeLow[0] = tapeLow[1] = 0.0;
        tapeGain = 1.0;
        tapeWrite = 4;
        for (auto& b : tape) std::fill(b.begin(), b.begin() + 4, 0.0f);
    }

    // The build has slowed to a stop: quiet until the hits.
    void endBuildTape()
    {
        tapeInBuild = false;
        dyingAt = cutAt;
        if (tapeState == Tape::dying)
            tapeState = tapeTime >= tapeLength ? Tape::off : Tape::letGo;
        if (!cleared) clearBuild();
        muted = true;
        muteGain = 0.0;
    }

    // What was playing hasn't been heard since the tape started slowing, so it can just go.
    void endTape()
    {
        tapeState = Tape::letGo;
        tapeInBuild = false;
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
                if (tapeInBuild) endBuildTape();
                else endTape();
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
    Settings shaped;
    std::array<Voice, 16> voices;
    std::vector<float> tubes;                 // one for each voice (see Voice::lend)
    int tubeSize = 0;
    size_t subOwner = 999;
    Reverb reverb;
    std::vector<float> sendL, sendR;
    double buildPos = -1.0, buildLength = 1.0, buildVelocity = 1.0, outGain = -1.0;
    bool choke = false;

    // Build and hit: stutter, then silence.
    std::vector<float> slice[2];
    double cutAt = 0.0, dyingAt = 0.0, peakAt = 0.0, stutterFrom = 0.0, muteGain = 1.0;
    int sliceLength = 0, lastGroup = -1;
    bool muted = false, cleared = false;

    // Tape death.
    static constexpr double maxTapeSeconds = 8.0;
    enum class Tape { off, dying, letGo };
    Tape tapeState = Tape::off;
    bool tapeInBuild = false;                 // it belongs to the build, and the hits come after it
    std::vector<float> tape[2];
    size_t tapeWrite = 0;
    double tapeLength = 1.0, tapeTime = 0.0, tapeDelay = 0.0, tapeGain = 1.0, tapeLow[2] {};
};
} // namespace mage::omen
