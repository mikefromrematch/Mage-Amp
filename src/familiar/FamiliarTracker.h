#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

// Finds out what a guitar is playing, as early as it can: one note or a power chord.
//
// Waiting for a low note to repeat itself is too slow (drop A's period is 18 ms). Instead every note and
// power chord has a model of which partials it would have, and from each pick attack on we ask which model
// explains what has been heard so far. The answer is used as soon as it's clearly better than the others.
// Every instance with the same sample rate and tuning shares one set of models.
// No JUCE, and no allocation once prepared.
namespace mage::familiar
{
constexpr double pi = 3.14159265358979323846;
inline double noteHz(double n) { return 440.0 * std::pow(2.0, (n - 69.0) / 12.0); }

class Tracker
{
public:
    struct Heard { int note = -1; bool chord = false; double sure = 0.0; };

    // `lowest` is the lowest string's note number (drop A: 33).
    void prepare(double sampleRate, int lowest)
    {
        sr = sampleRate;
        step = std::max(1, (int)std::lround(sr / 4000.0));
        rate = sr / step;
        low = lowest;
        for (int w = 0; w < numWindows; ++w) length[(size_t)w] = (int)std::lround(windowMs[w] * 0.001 * rate);
        ring = (int)std::lround(0.1 * rate);
        history.assign((size_t)ring * 2, 0.0f);
        share();
        for (int i = 0; i < 2; ++i) aa[i].lowpass(850.0, i == 0 ? 0.541 : 1.307, sr);
        pick.highpass(700.0, 0.707, sr);
        scratch.highpass(4500.0, 0.707, sr);
        reset();
    }

    void reset()
    {
        std::fill(history.begin(), history.end(), 0.0f);
        at = count = 0;
        sinceOnset = 1 << 28;
        fast = slow = fastHigh = slowHigh = loudest = level = peak = 0.0;
        now = Heard();
        bend = 0.0;
        sinceBend = 0;
        familiarity.fill(0.0);
        onset = changed = false;
        next = 0;
        candidate = -1;
        for (auto& f : aa) f.clear();
        pick.clear();
        scratch.clear();
    }

    // Returns true when something happened: see onset and changed.
    bool tick(double x)
    {
        onset = changed = false;
        // Pick attacks: the highs jump well above what they've just been.
        const double h = std::abs(pick.tick(x)), a = std::abs(x);
        level += (a > level ? 1.0 / (0.001 * sr) : 1.0 / (0.060 * sr)) * (a - level);
        fast += (h > fast ? 1.0 / (0.0004 * sr) : 1.0 / (0.006 * sr)) * (h - fast);
        slow += (1.0 / (0.030 * sr)) * (fast - slow);
        ++sinceOnset;
        peak = std::max(peak, level);
        const double z = std::abs(scratch.tick(x));
        fastHigh += (z > fastHigh ? 1.0 / (0.0003 * sr) : 1.0 / (0.004 * sr)) * (z - fastHigh);
        slowHigh += (1.0 / (0.025 * sr)) * (fastHigh - slowHigh);
        loudest = std::max(a, loudest * (1.0 - 1.0 / (2.0 * sr)));
        if (sinceOnset > (int)(0.050 * sr) && (fast > bodyJump * slow + 0.4 * wake || (fastHigh > pickJump * slowHigh + 0.12 * wake + 0.001 * loudest && fast > 0.7 * slow)))
        {
            onset = true;
            sinceOnset = 0;
            peak = 0.0;
            next = 0;
            answered = false;
            candidate = -1;
        }

        const double y = aa[1].tick(aa[0].tick(x));
        if (++count < step) return onset;
        count = 0;
        history[(size_t)at] = history[(size_t)(at + ring)] = (float)y;
        if (++at >= ring) at = 0;
        if (++sinceBend >= (int)(0.005 * rate)) { sinceBend = 0; followBend(); }

        const double ms = sinceOnset * 1000.0 / sr;
        if (next < numWindows)
        {
            // The first two milliseconds are mostly the pick.
            if (ms >= windowMs[next] + 2.0)
            {
                const auto best = listen(next);
                const bool last = next == numWindows - 1;
                if (best.note >= 0)
                {
                    // The first answer only has to be likely. Changing it takes two windows that agree.
                    if (!answered) { if (best.sure > firstSure || last) settle(best); }
                    else if (best.note == now.note) { candidate = -1; now.sure = best.sure; now.chord = best.chord; }
                    else if (best.sure > againSure) { if (candidate == best.note) settle(best); candidate = best.note; }
                }
                if (++next == numWindows) candidate = -1;
            }
        }
        else if (ms > windowMs[numWindows - 1] + 2.0 && level > 0.06 * peak && ++idle >= (int)(0.006 * rate))
        {
            // Between attacks: hammer-ons, pull-offs and slides. The same answer three times running.
            idle = 0;
            const auto best = listen(numWindows - 2);
            agreed = best.note == candidate ? agreed + 1 : 1;
            candidate = best.note;
            // A chord dying away can sound like one of its own upper strings.
            const int up = best.note - now.note;
            const bool inside = now.chord && (up == 7 || up == 12 || up == 19 || up == 24);
            if (best.note >= 0 && up != 0 && (std::abs(up) != 1 || std::abs(up - bend) < 0.4) && best.sure > againSure && agreed >= (inside ? 8 : 4) && (!inside || level > 0.35 * peak)) settle(best);
        }
        return onset || changed;
    }

    Heard now;
    bool onset = false, changed = false;
    double level = 0.0, loudest = 0.0;
    double bend = 0.0;              // semitones away from the note: bends, vibrato and a guitar that's a bit out
    double wake = 0.0032;           // quieter than this and it sleeps
    double peakLevel() const { return peak; }       // the loudest since the last pick
    double msSinceOnset() const { return sinceOnset * 1000.0 / sr; }

private:
    static constexpr int numWindows = 12, numNotes = 44, numChords = 30, numThumps = 3, kinds = 4;      // open or palm muted, one string or a chord
    static constexpr double windowMs[numWindows] = { 8, 11, 14, 17, 20, 23, 26, 30, 34, 40, 48, 58 };

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void clear() { z1 = z2 = 0.0; }
        double tick(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void set(double hz, double q, double fs, bool hp)
        {
            const double w = 2.0 * pi * hz / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q), a0 = 1.0 + al;
            b0 = b2 = (hp ? 1.0 + c : 1.0 - c) * 0.5 / a0;
            b1 = (hp ? -(1.0 + c) : 1.0 - c) / a0;
            a1 = -2.0 * c / a0;
            a2 = (1.0 - al) / a0;
        }
        void lowpass(double hz, double q, double fs)  { set(hz, q, fs, false); }
        void highpass(double hz, double q, double fs) { set(hz, q, fs, true); }
    };

    // What's left of the sound once the model has explained what it can is |x|^2 - |fit x|^2.
    struct Model { int rows = 0; double cost = 0.0; std::vector<float> fit; };
    struct Set { double rate = 0.0; int low = 0; std::array<std::array<Model, numNotes * kinds>, numWindows> of; };

    void share()
    {
        static std::mutex lock;
        static std::vector<std::weak_ptr<const Set>> known;
        const std::lock_guard<std::mutex> hold(lock);
        known.erase(std::remove_if(known.begin(), known.end(), [](const auto& k) { return k.expired(); }), known.end());
        for (const auto& k : known)
            if (auto s = k.lock(); s != nullptr && s->low == low && std::abs(s->rate - rate) < 1.0e-6) { models = s; return; }
        auto made = std::make_shared<Set>();
        made->rate = rate;
        made->low = low;
        build(*made);
        models = made;
        known.push_back(made);
    }

    void build(Set& set) const
    {
        for (int w = 0; w < numWindows; ++w)
            for (int k = 0; k < numNotes; ++k)
                for (int c = 0; c < kinds; ++c)
                    if (k < numChords || (c & 1) == 0) buildModel(set.of[(size_t)w][(size_t)(k * kinds + c)], length[(size_t)w], noteHz(low + k), (c & 1) != 0, (c & 2) != 0);
    }

    void buildModel(Model& m, int n, double f0, bool chord, bool muted) const
    {
        struct Partial { double hz, size; };
        std::vector<Partial> partials;
        const auto string = [&](double hz)
        {
            for (int h = 1; h < 40; ++h)
            {
                const double f = hz * h * std::sqrt(1.0 + 1.5e-4 * h * h);
                if (f > 1000.0) break;
                const double filter = 1.0 / std::sqrt(1.0 + std::pow(f / 850.0, 8.0));
                partials.push_back({ f, filter / std::sqrt(1.0 + h * h / 16.0) });
            }
        };
        string(f0);
        if (chord) string(f0 * 1.4983);

        // Bayesian linear regression: B holds the partials scaled by how big they tend to be, and
        // fit = L^-1 B' with L L' = I + B'B, so that x' C^-1 x = |x|^2 - |fit x|^2 for C = I + B B'.
        // Every model also gets a slow wave or two, so the thump of the pick doesn't look like a lower note.
        const int sines = (int)partials.size() * 2, p = sines + numThumps;
        std::vector<double> B((size_t)(p * n)), G((size_t)(p * p));
        for (int i = 0; i < p; ++i)
            for (int s = 0; s < n; ++s)
            {
                if (i >= sines)
                {
                    const double t = s / rate;
                    B[(size_t)(i * n + s)] = snr * thump * (i == sines ? std::exp(-t * 60.0) : i == sines + 1 ? std::exp(-t * 200.0) : t * 120.0 * std::exp(-t * 120.0));
                    continue;
                }
                const auto& q = partials[(size_t)(i / 2)];
                const double ph = 2.0 * pi * q.hz * s / rate;
                const double fade = muted ? std::exp(-s / rate * (40.0 + 40.0 * q.hz / 800.0)) : 1.0;
                B[(size_t)(i * n + s)] = snr * fade * q.size * (i & 1 ? std::sin(ph) : std::cos(ph));
            }
        for (int i = 0; i < p; ++i)
            for (int j = 0; j <= i; ++j)
            {
                double v = i == j ? 1.0 : 0.0;
                for (int s = 0; s < n; ++s) v += B[(size_t)(i * n + s)] * B[(size_t)(j * n + s)];
                for (int k = 0; k < j; ++k) v -= G[(size_t)(i * p + k)] * G[(size_t)(j * p + k)];
                G[(size_t)(i * p + j)] = i == j ? std::sqrt(std::max(v, 1.0e-9)) : v / G[(size_t)(j * p + j)];
            }
        m.rows = p;
        m.cost = 0.0;
        m.fit.assign((size_t)(p * n), 0.0f);
        std::vector<double> row((size_t)(p * n));
        for (int i = 0; i < p; ++i)
        {
            m.cost += std::log(G[(size_t)(i * p + i)]);
            for (int s = 0; s < n; ++s)
            {
                double v = B[(size_t)(i * n + s)];
                for (int k = 0; k < i; ++k) v -= G[(size_t)(i * p + k)] * row[(size_t)(k * n + s)];
                row[(size_t)(i * n + s)] = v / G[(size_t)(i * p + i)];
                m.fit[(size_t)(i * n + s)] = (float)row[(size_t)(i * n + s)];
            }
        }
    }

    Heard listen(int w)
    {
        const int n = length[(size_t)w];
        const float* x = history.data() + at + ring - n;         // the newest n samples
        double power = 0.0;
        for (int s = 0; s < n; ++s) power += (double)x[s] * x[s];
        if (power / n < 0.01 * wake * wake) return {};
        std::array<double, numNotes * kinds> score {};
        double top = -1.0e30;
        int best = 0;
        for (int i = 0; i < numNotes * kinds; ++i)
        {
            const auto& m = models->of[(size_t)w][(size_t)i];
            if (m.rows == 0) { score[(size_t)i] = -1.0e30; continue; }
            double explained = 0.0;
            for (int r = 0; r < m.rows; ++r)
            {
                const float* f = m.fit.data() + r * n;
                float lane[8] {};                       // eight sums side by side, which the compiler can do at once
                int s = 0;
                for (; s + 8 <= n; s += 8)
                    for (int k = 0; k < 8; ++k) lane[k] += f[s + k] * x[s + k];
                float v = lane[0] + lane[1] + lane[2] + lane[3] + lane[4] + lane[5] + lane[6] + lane[7];
                for (; s < n; ++s) v += f[s] * x[s];
                explained += (double)v * v;
            }
            const double left = std::max(power - explained, power * 1.0e-6);
            // Filtered to 850 Hz, only about half the samples tell us something new.
            score[(size_t)i] = -0.5 * n * fresh * std::log(left / power) - m.cost * occam + higher * (i / kinds)
                                + memory * familiarity[(size_t)(i / kinds)] - ((i & 1) != 0 ? single : 0.0);
            if (score[(size_t)i] > top) { top = score[(size_t)i]; best = i; }
        }
        // How much of the belief is on this note, as one string or as a chord.
        double sum = 0.0, same = 0.0;
        for (int i = 0; i < numNotes * kinds; ++i)
        {
            const double b = std::exp(std::max(-60.0, (score[(size_t)i] - top) * trust));
            sum += b;
            if (i / kinds == best / kinds) same += b;
        }
        return { low + best / kinds, (best & 1) != 0, same / sum };
    }

    // How far each of a few partials turned in 10 ms, against how far it would have on the note itself.
    void followBend()
    {
        if (now.note < 0 || !answered || level < wake) return;
        const double f0 = noteHz(now.note), periods = now.chord ? 4.0 : 2.0;
        const int hop = (int)std::lround(0.010 * rate), n = std::min(ring - hop, (int)std::lround(periods * rate / f0));
        if (sinceOnset < (int)((n + hop) * sr / rate + 0.003 * sr)) return;          // not until the pick is out of sight
        double sum = 0.0, weight = 0.0;
        for (int h : { 1, 2, 4, 5 })
        {
            const double f = f0 * h * std::sqrt(1.0 + 1.5e-4 * h * h);
            if (f > 900.0) break;
            const double w = 2.0 * pi * f / rate;
            double re[2] {}, im[2] {};
            for (int b = 0; b < 2; ++b)
            {
                const float* x = history.data() + at + ring - n - (b == 0 ? hop : 0);
                const double cr = std::cos(w), ci = -std::sin(w), hr = std::cos(2.0 * pi / n), hi = std::sin(2.0 * pi / n);
                double r = 1.0, i = 0.0, wr = 1.0, wi = 0.0;
                for (int s = 0; s < n; ++s)
                {
                    const double v = x[s] * (0.5 - 0.5 * wr);
                    re[b] += v * r; im[b] += v * i;
                    const double r2 = r * cr - i * ci; i = r * ci + i * cr; r = r2;
                    const double w2 = wr * hr - wi * hi; wi = wr * hi + wi * hr; wr = w2;
                }
            }
            const double turned = std::atan2(im[1] * re[0] - re[1] * im[0], re[1] * re[0] + im[1] * im[0]) - w * hop;
            const double off = std::remainder(turned, 2.0 * pi) / (2.0 * pi * hop / rate);      // Hz
            const double semis = 12.0 * std::log2(std::max(0.5, 1.0 + off / f));
            const double size = std::sqrt((re[0] * re[0] + im[0] * im[0]) * (re[1] * re[1] + im[1] * im[1])) * h;
            if (std::abs(semis) < 1.3) { sum += semis * size; weight += size; }
        }
        if (weight > 0.0) bend += 0.22 * (sum / weight - bend);
    }

    void settle(const Heard& h)
    {
        changed = true;
        answered = true;
        if (h.note != now.note) bend = 0.0;
        now = h;
        // Riffs come back to the same notes, so the ones played lately need a little less proof.
        for (auto& f : familiarity) f *= 0.93;
        auto& mine = familiarity[(size_t)(h.note - low)];
        mine = std::min(1.0, mine + 0.35);
    }

public:
    double firstSure = 0.93, againSure = 0.98, snr = 0.9, trust = 0.4, bodyJump = 1.9, pickJump = 1.7, fresh = 0.45, occam = 1.0, higher = 0.3,
           memory = 2.0, single = 2.0, thump = 3.0;

private:
    double sr = 48000.0, rate = 4000.0, fast = 0.0, slow = 0.0, fastHigh = 0.0, slowHigh = 0.0, peak = 0.0;
    int step = 12, low = 33, ring = 400, sinceBend = 0, at = 0, count = 0, sinceOnset = 1 << 28, next = 0, idle = 0, candidate = -1, agreed = 0;
    bool answered = false;
    std::array<int, numWindows> length {};
    std::vector<float> history;
    std::array<double, numNotes> familiarity {};
    std::shared_ptr<const Set> models;
    Biquad aa[2], pick, scratch;
};
} // namespace mage::familiar
