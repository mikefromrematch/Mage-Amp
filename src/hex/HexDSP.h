#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// MAGE Hex's engine: six effects, each driven by its own step pattern. The patterns can have different
// lengths and speeds, so they drift against each other until LOCK brings them back together.
// The audio itself never moves in time (that's Spell's job); only how it sounds changes.
// No JUCE, and no allocation once prepared.
namespace mage::hex
{
constexpr double pi = 3.14159265358979323846, twoPi = 2.0 * pi;

enum Lane { chop, maw, rust, metal, shatter, echo, numLanes };
constexpr int maxSteps = 16;

// Steps in a whole note. Saved by number, so only add to the end.
constexpr int numSpeeds = 6;
constexpr int stepsPerWhole[numSpeeds] = { 4, 8, 12, 16, 24, 32 };
// Bars until every pattern starts again. 0: never.
constexpr int numLocks = 5;
constexpr int lockBars[numLocks] = { 1, 2, 4, 8, 0 };
constexpr int numEchoTimes = 5;
constexpr double echoBeats[numEchoTimes] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0 };

struct LaneSettings
{
    bool on = false;
    int length = 8, speed = 3;
    float amount = 1.0f, slide = 0.05f, tone = 0.5f;    // tone: HOLD, BITE, BRIGHT, PITCH, GRIT, REPEATS
    std::array<float, maxSteps> steps {};
};

struct Settings
{
    std::array<LaneSettings, numLanes> lanes;
    int lock = 2, echoTime = 3;
    float mix = 1.0f, output = 1.0f;
};

// Where the song is, at the first sample of a block. Beats are quarter notes.
struct Transport { double beat = 0.0, barStart = 0.0, beatsPerBar = 4.0, bpm = 120.0; };

inline double wrap(double x, double period) { return x - period * std::floor(x / period); }

// The position the patterns go by: beats since they last locked together.
inline double patternBeat(const Transport& t, int lock)
{
    const int bars = lockBars[lock];
    if (bars == 0) return t.beat;
    const double bar = std::round(t.barStart / t.beatsPerBar);
    return wrap(bar, bars) * t.beatsPerBar + (t.beat - t.barStart);
}
inline double lockLength(const Transport& t, int lock) { return lockBars[lock] * t.beatsPerBar; }       // 0: never

struct StepAt { int step = 0; double through = 0.0; };          // and how far through it, 0..1
inline StepAt stepAt(const LaneSettings& l, double beat)
{
    const double p = beat * stepsPerWhole[l.speed] * 0.25 + 1.0e-7, whole = std::floor(p);
    return { (int)wrap(whole, l.length), p - whole };
}

// How many bars the patterns that are on would need to line up by themselves: 0 if it's more than `most`.
inline int barsToLineUp(const Settings& s, double beatsPerBar, int most = 64)
{
    for (int bars = 1; bars <= most; ++bars)
    {
        bool all = true;
        for (const auto& l : s.lanes)
            if (l.on)
            {
                const double times = bars * beatsPerBar * stepsPerWhole[l.speed] * 0.25 / l.length;
                all = all && std::abs(times - std::round(times)) < 1.0e-6;
            }
        if (all) return bars;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// A halfband filter for doubling or halving the sample rate, with linear phase so that nothing smears.
template <int taps>
struct Halfband
{
    static_assert(taps % 4 == 3);
    static constexpr int side = (taps + 1) / 2, delay = (taps - 1) / 2;         // `side` coefficients aren't zero, besides the middle
    static const std::array<double, side>& table()
    {
        static const auto t = []
        {
            const auto bessel = [](double x) { double s = 1.0, k = 1.0; for (int i = 1; i < 30; ++i) { k *= x / (2.0 * i); s += k * k; } return s; };
            std::array<double, side> c {};
            double sum = 0.0;
            for (int i = 0; i < side; ++i)
            {
                const double n = 2.0 * i - delay, w = n / (delay + 1.0);
                sum += c[(size_t)i] = std::sin(pi * n * 0.5) / (pi * n) * bessel(7.0 * std::sqrt(1.0 - w * w)) / bessel(7.0);
            }
            for (auto& v : c) v *= 0.5 / sum;
            return c;
        }();
        return t;
    }
    std::array<double, (size_t)side * 2> odd {};        // each kept twice, so a run of them is always in one piece
    std::array<double, (size_t)side * 2> even {};
    int at = 0;
    void clear() { odd.fill(0.0); even.fill(0.0); at = 0; }
    void put(std::array<double, (size_t)side * 2>& b, double x) { b[(size_t)at] = b[(size_t)(at + side)] = x; }
    double sum(const std::array<double, (size_t)side * 2>& b) const
    {
        const auto& c = table();
        const double* x = b.data() + at + 1;            // oldest first; the filter is symmetrical
        double s = 0.0;
        for (int i = 0; i < side / 2; ++i) s += c[(size_t)i] * (x[i] + x[side - 1 - i]);
        return s;
    }
    void step() { if (++at >= side) at = 0; }
    void up(double x, double& a, double& b)
    {
        put(odd, x);
        a = 2.0 * sum(odd);
        b = odd[(size_t)(at + side - (side / 2 - 1))];
        step();
    }
    double down(double a, double b)
    {
        put(odd, a);
        const double middle = even[(size_t)(at + side - side / 2)];
        put(even, b);
        const double y = sum(odd) + 0.5 * middle;
        step();
        return y;
    }
};

// ---------------------------------------------------------------------------
class Engine
{
public:
    static constexpr int latency = 29;                  // of the oversampling, kept even when nothing needs it

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        for (auto& c : channels) c.dry.assign(64, 0.0);
        for (auto& b : echoBuffer) b.assign((size_t)(2.2 * sr) + 8, 0.0f);
        for (int i = 0; i < 2; ++i) (void)(i == 0 ? Halfband<47>::table().size() : Halfband<23>::table().size());
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
        {
            auto keep = std::move(c.dry);
            std::fill(keep.begin(), keep.end(), 0.0);
            c = Channel();
            c.dry = std::move(keep);
        }
        for (auto& b : echoBuffer) std::fill(b.begin(), b.end(), 0.0f);
        value = { 1.0, 1.0, 0.0, 0.0, 0.0, 0.0 };
        present.fill(0.0);
        fresh = true;
        dryAt = echoAt = 0;
        ring = held = 0.0;
        echoDelay = -1.0;
        echoLoud = 0;
        for (auto& f : echoDamp) f = 0.0;
        for (auto& f : echoThin) f = 0.0;
    }

    // In place. R may be null.
    void process(float* L, float* R, int n, const Settings& s, const Transport& t)
    {
        const int chans = R != nullptr ? 2 : 1;
        float* io[2] = { L, R };
        const double perSample = t.bpm / (60.0 * sr), start = patternBeat(t, s.lock), period = lockLength(t, s.lock);

        std::array<double, numLanes> follow {};
        for (size_t k = 0; k < numLanes; ++k)
        {
            const auto& l = s.lanes[k];
            const double stepSeconds = 240.0 / (t.bpm * stepsPerWhole[l.speed]);
            follow[k] = 1.0 - std::exp(-1.0 / ((0.0012 + 0.9 * l.slide * l.slide * stepSeconds) * sr));
        }
        const double appear = 1.0 - std::exp(-1.0 / (0.006 * sr)), knob = 1.0 - std::exp(-1.0 / (0.015 * sr));
        const double echoTarget = std::min(60.0 / t.bpm * echoBeats[s.echoTime] * sr, (double)echoBuffer[0].size() - 4.0);
        if (echoDelay < 0.0) echoDelay = echoTarget;
        const double glide = 1.0 - std::exp(-1.0 / (0.08 * sr));
        const double damp = onePole(1900.0, sr), thin = onePole(130.0, sr), dc = onePole(6.1, 4.0 * sr);
        if (fresh)
        {
            for (size_t k = 0; k < numLanes; ++k) { present[k] = s.lanes[k].on ? 1.0 : 0.0; knobs[k] = s.lanes[k].tone; amounts[k] = s.lanes[k].amount; }
            mix = s.mix;
            gain = s.output;
        }

        for (int i = 0; i < n; ++i)
        {
            for (size_t k = 0; k < numLanes; ++k)
            {
                const auto& l = s.lanes[k];
                present[k] += appear * ((l.on ? 1.0 : 0.0) - present[k]);
                if (!l.on && present[k] < 1.0e-5) present[k] = 0.0;
                knobs[k] += knob * (l.tone - knobs[k]);
                amounts[k] += knob * (l.amount - amounts[k]);
                // What comes after the oversampling hears everything a little later, so its steps wait too.
                double beat = start + (i - late[k]) * perSample;
                if (period > 0.0) beat = wrap(beat + 1.0e-9, period);
                const auto at = stepAt(l, beat);
                double y = l.steps[(size_t)at.step];
                if (k == chop) y = at.through < l.tone || l.tone > 0.985f ? y : 0.0;
                if (fresh) value[k] = y; else value[k] += follow[k] * (y - value[k]);
            }
            fresh = false;

            mix += knob * (s.mix - mix);
            gain += knob * (s.output - gain);
            const double clang = value[metal] * amounts[metal] * present[metal];
            const double crush = value[shatter] * amounts[shatter] * present[shatter];
            const double bite = value[rust] * amounts[rust] * present[rust];
            const double mouth = amounts[maw] * present[maw];
            const double cut = 1.0 - amounts[chop] * present[chop] * (1.0 - value[chop]);
            const double send = value[echo] * amounts[echo] * present[echo];

            ring += twoPi * 45.0 * std::pow(2.0, knobs[metal] * 5.6) / sr;
            if (ring > twoPi) ring -= twoPi;
            const double sine = clang > 0.0 ? std::sin(ring) : 0.0;
            bool sample = false;
            double levels = 1.0;
            if (crush > 0.004)
            {
                const double every = (1.0 + crush * crush * (6.0 + knobs[shatter] * 70.0)) * std::max(1.0, sr / 48000.0);
                if ((held += 1.0) >= every) { held = std::min(held - every, every); sample = true; }
                levels = std::pow(2.0, 11.0 - crush * (5.0 + knobs[shatter] * 2.5));
            }

            const bool over = present[rust] > 0.0 || present[maw] > 0.0;
            if (over && !wasOver) for (auto& c : channels) c.warm(dryAt);
            wasOver = over;
            double g = 0.0, a1 = 1.0, a2 = 0.0, bright = 1.0;
            if (mouth > 0.0)
            {
                g = std::tan(pi * std::min(0.11, 90.0 * std::pow(2.0, value[maw] * 6.9) / (4.0 * sr)));
                a1 = 1.0 / (1.0 + g * (g + 1.0 / (0.65 + knobs[maw] * knobs[maw] * 9.0)));
                // SVF damping is 1/Q, so BITE raises the resonance.
                a2 = g * a1;
            }
            if (bite > 0.0) bright = onePole(470.0 + 10500.0 * knobs[rust] * knobs[rust], 4.0 * sr);
            const double drive = 1.0 + bite * bite * 26.0 + bite * 4.0, fold = 1.5707963 + bite * 2.6;
            const double bias = 0.12 * bite, level = (0.37 - 0.10 * bite) * (1.5 - 0.5 * knobs[rust]), blend = std::min(1.0, bite * 3.0);

            double dry[2] {}, wet[2] {};
            for (int c = 0; c < chans; ++c)
            {
                auto& ch = channels[c];
                const double x = io[c][i];
                dry[c] = ch.dry[(size_t)((dryAt + 64 - latency) & 63)];
                ch.dry[(size_t)dryAt] = x;
                double y = x;
                if (clang > 0.0) y += clang * (y * sine * 1.35 - y);
                if (crush > 0.004)
                {
                    if (sample) ch.held = std::round(y * levels) / levels;
                    y += std::min(1.0, crush * 6.0) * (ch.held - y);
                }
                else ch.held = y;

                const double before = ch.line[(size_t)((dryAt + 64 - latency) & 63)];
                ch.line[(size_t)dryAt] = y;
                if (over)
                {
                    double a, b, q[4];
                    ch.up1.up(y, a, b);
                    ch.up2.up(a, q[0], q[1]);
                    ch.up2.up(b, q[2], q[3]);
                    for (double& v : q)
                    {
                        if (bite > 0.0)
                        {
                            double w = std::sin(std::tanh(v * drive * 0.5 + bias) * fold);
                            ch.dc += dc * (w - ch.dc);
                            ch.bright += bright * (w - ch.dc - ch.bright);
                            v += blend * (ch.bright * level - v);
                        }
                        if (mouth > 0.0)
                        {
                            const double v3 = v * (1.0 + 0.6 * knobs[maw]) - ch.s2, v1 = a1 * ch.s1 + a2 * v3, v2 = ch.s2 + g * v1;
                            ch.s1 = 2.0 * v1 - ch.s1;
                            ch.s2 = 2.0 * v2 - ch.s2;
                            v += mouth * (0.6 * std::tanh(1.5 * v2) - v);
                        }
                    }
                    if (bite <= 0.0) ch.dc = ch.bright = 0.0;
                    if (mouth <= 0.0) ch.s1 = ch.s2 = 0.0;
                    // Two samples at the high rate make the whole trip a whole number of samples.
                    const double p0 = ch.hold[0], p1 = ch.hold[1];
                    ch.hold[0] = q[2];
                    ch.hold[1] = q[3];
                    const double d0 = ch.down2.down(p0, p1), d1 = ch.down2.down(q[0], q[1]);
                    y = ch.down1.down(d0, d1);
                }
                else y = before;
                wet[c] = y * cut;
            }
            dryAt = (dryAt + 1) & 63;

            // ECHO: single steps are thrown into a ping-pong delay.
            if (send > 1.0e-6) echoLoud = (int)(sr * 20.0);
            if (echoLoud > 0)
            {
                --echoLoud;
                echoDelay += glide * (echoTarget - echoDelay);
                const double back = 0.2 + knobs[echo] * 0.62, in = chans == 2 ? 0.5 * (wet[0] + wet[1]) : wet[0];
                double e[2];
                for (int c = 0; c < 2; ++c)
                {
                    const auto& b = echoBuffer[c];
                    const int size = (int)b.size();
                    double r = echoAt - echoDelay;
                    if (r < 0.0) r += size;
                    const int i0 = std::min((int)r, size - 1), i1 = i0 + 1 < size ? i0 + 1 : 0;
                    e[c] = b[(size_t)i0] + (b[(size_t)i1] - b[(size_t)i0]) * (r - i0);
                    echoDamp[c] += damp * (e[c] - echoDamp[c]);
                    echoThin[c] += thin * (echoDamp[c] - echoThin[c]);
                }
                echoBuffer[0][(size_t)echoAt] = (float)(in * send + (echoDamp[1] - echoThin[1]) * back);
                echoBuffer[1][(size_t)echoAt] = (float)((echoDamp[0] - echoThin[0]) * back);
                if (++echoAt >= (int)echoBuffer[0].size()) echoAt = 0;
                if (chans == 2) { wet[0] += 0.75 * e[0]; wet[1] += 0.75 * e[1]; }
                else wet[0] += 0.75 * (e[0] + e[1]);
                if (echoLoud == 0) for (auto& b : echoBuffer) std::fill(b.begin(), b.end(), 0.0f);
            }
            else echoDelay = echoTarget;

            for (int c = 0; c < chans; ++c)
                io[c][i] = (float)((dry[c] + mix * (wet[c] - dry[c])) * gain);
        }
    }

private:
    static double onePole(double hz, double rate) { return 1.0 - std::exp(-twoPi * std::min(hz, 0.45 * rate) / rate); }

    struct Channel
    {
        std::vector<double> dry;
        std::array<double, 64> line {};
        Halfband<47> up1, down1;
        Halfband<23> up2, down2;
        double held = 0.0, dc = 0.0, bright = 0.0, s1 = 0.0, s2 = 0.0, hold[2] {};
        // Starting the oversampling in the middle of a sound: run it on what has just been, so there's no gap.
        void warm(int now)
        {
            up1.clear(); down1.clear(); up2.clear(); down2.clear();
            hold[0] = hold[1] = dc = bright = s1 = s2 = 0.0;
            for (int k = 63; k >= 1; --k)
            {
                double a, b, q[4];
                up1.up(line[(size_t)((now + 64 - k) & 63)], a, b);
                up2.up(a, q[0], q[1]);
                up2.up(b, q[2], q[3]);
                const double p0 = hold[0], p1 = hold[1];
                hold[0] = q[2];
                hold[1] = q[3];
                const double d0 = down2.down(p0, p1), d1 = down2.down(q[0], q[1]);
                down1.down(d0, d1);
            }
        }
    };

    // How long after the input each lane hears it, in samples.
    static constexpr double late[numLanes] = { latency, 14.0, 14.0, 0.0, 0.0, latency };

    double sr = 48000.0;
    Channel channels[2];
    std::array<double, numLanes> value {}, present {}, knobs {}, amounts {};
    std::vector<float> echoBuffer[2];
    double ring = 0.0, held = 0.0, echoDelay = -1.0, echoDamp[2] {}, echoThin[2] {}, mix = 1.0, gain = 1.0;
    int dryAt = 0, echoAt = 0, echoLoud = 0;
    bool fresh = true, wasOver = false;
};
} // namespace mage::hex
