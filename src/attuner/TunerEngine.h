#pragma once
#include <JuceHeader.h>

// MAGE Attuner: the pitch tracker, ported from the original web tuner.
// The audio thread only feeds samples into an InputTap; the YIN analysis runs on the
// message thread about 30 times a second, so it never costs the audio callback anything.
namespace mage::attuner
{
struct Tuning
{
    const char* label;
    std::vector<int> notes;   // MIDI note numbers, low string first
};

inline const std::vector<Tuning>& tunings()
{
    static const std::vector<Tuning> t {
        { "Standard (E A D G B E)",    { 40, 45, 50, 55, 59, 64 } },
        { "Drop D",                    { 38, 45, 50, 55, 59, 64 } },
        { "Half step down (Eb)",       { 39, 44, 49, 54, 58, 63 } },
        { "Whole step down (D)",       { 38, 43, 48, 53, 57, 62 } },
        { "Drop C",                    { 36, 43, 48, 53, 57, 62 } },
        { "DADGAD",                    { 38, 45, 50, 55, 57, 62 } },
        { "Open G",                    { 38, 43, 50, 55, 59, 62 } },
        { "Open D",                    { 38, 45, 50, 54, 57, 62 } },
        { "Bass 4-string (E A D G)",   { 28, 33, 38, 43 } },
        { "Bass 5-string (B E A D G)", { 23, 28, 33, 38, 43 } },
        { "Chromatic (any note)",      {} },
    };
    return t;
}

inline juce::StringArray tuningLabels()
{
    juce::StringArray s;
    for (const auto& t : tunings())
        s.add(t.label);
    return s;
}

inline juce::String noteName(int midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::String n = names[((midi % 12) + 12) % 12];
    return n.replace("#", juce::String::fromUTF8("\xe2\x99\xaf"));   // U+266F sharp sign
}
inline int noteOctave(int midi) { return (int)std::floor(midi / 12.0) - 1; }

// Lock-free mono tap. The audio thread pushes samples (decimated to <= 48 kHz, which is
// plenty for notes up to 1.4 kHz); the message thread copies out the most recent ones.
class InputTap
{
public:
    void prepare(double sampleRate)
    {
        factor = juce::jmax(1, (int)std::floor(sampleRate / 40000.0));
        rate.store(sampleRate / factor);
        acc = 0.0f;
        count = 0;
    }

    void push(const float* x, int n) noexcept
    {
        auto w = writePos.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            acc += x[i];
            if (++count == factor)
            {
                ring[(size_t)(w & mask)].store(acc / (float)factor, std::memory_order_relaxed);
                ++w;
                acc = 0.0f;
                count = 0;
            }
        }
        writePos.store(w, std::memory_order_release);
    }

    double getRate() const { return rate.load(); }

    // Copies the newest `n` samples into `dest`. Returns false until enough have arrived.
    bool copyLatest(float* dest, int n) const
    {
        const auto w = writePos.load(std::memory_order_acquire);
        if (w < (uint64_t)n)
            return false;
        for (int i = 0; i < n; ++i)
            dest[i] = ring[(size_t)((w - (uint64_t)n + (uint64_t)i) & mask)].load(std::memory_order_relaxed);
        return true;
    }

private:
    static constexpr uint64_t size = 16384, mask = size - 1;
    std::array<std::atomic<float>, size> ring {};
    std::atomic<uint64_t> writePos { 0 };
    std::atomic<double> rate { 48000.0 };
    int factor = 1, count = 0;
    float acc = 0.0f;
};

struct Reading
{
    enum class State { idle, off, in };
    State state = State::idle;
    int target = -1;        // MIDI note being tuned to (-1 = nothing heard yet)
    float cents = 0.0f;     // smoothed offset from target
    float hz = 0.0f;
    int string = -1;        // string to highlight (locked string, or nearest one), -1 = none
};

class Engine
{
public:
    static constexpr float maxHz = 1400.0f;
    static constexpr float inTuneCents = 3.0f;

    void setA4(float v)        { a4 = v; }
    void setTuning(int index)  { if (index != tuning) { tuning = juce::jlimit(0, (int)tunings().size() - 1, index); lock = -1; lastMidi = -1; } }
    int getTuning() const      { return tuning; }
    const std::vector<int>& strings() const { return tunings()[(size_t)tuning].notes; }

    // Tap a string to lock to it; tap it again to go back to auto.
    void toggleLock(int midi)  { lock = lock == midi ? -1 : midi; lastMidi = -1; }
    int getLock() const        { return lock; }

    const Reading& reading() const { return r; }

    // Call ~30 times a second from the message thread.
    const Reading& update(const InputTap& tap)
    {
        const double sr = tap.getRate();
        const int needed = window + (int)std::ceil(sr / minHz()) + 3;
        if ((int)buf.size() < needed)
            buf.resize((size_t)needed);
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (!tap.copyLatest(buf.data(), needed))
            return r;

        double e = 0.0;
        for (int i = 0; i < needed; ++i)
            e += (double)buf[(size_t)i] * buf[(size_t)i];
        const float rms = (float)std::sqrt(e / needed);
        const float f = rms > 0.005f ? yin(buf.data(), needed, sr, minHz(), maxHz) : 0.0f;
        if (f <= 0.0f)
        {
            if (now - lastSignal > 450.0)
                goIdle();
            return r;
        }
        lastSignal = now;
        if (!hist.empty() && std::abs(1200.0f * std::log2(f / median())) > 60.0f)
            hist.clear();
        hist.push_back(f);
        if (hist.size() > 5)
            hist.erase(hist.begin());
        show(median());
        return r;
    }

private:
    float hzOf(int midi) const { return a4 * std::pow(2.0f, (float)(midi - 69) / 12.0f); }

    float minHz() const
    {
        const auto& n = strings();
        const float lowest = n.empty() ? 38.0f / 0.75f : hzOf(*std::min_element(n.begin(), n.end()));
        return juce::jmax(28.0f, lowest * 0.75f);
    }

    float median() const
    {
        auto s = hist;
        std::sort(s.begin(), s.end());
        return s[s.size() / 2];
    }

    // YIN (cumulative mean normalised difference) with parabolic interpolation.
    float yin(const float* b, int len, double sr, float fmin, float fmax)
    {
        const int tMin = juce::jmax(2, (int)std::floor(sr / fmax));
        const int tMax = juce::jmin((int)std::ceil(sr / fmin), len - window - 2);
        if (tMax <= tMin)
            return 0.0f;
        if ((int)d.size() < tMax + 2)
            d.resize((size_t)tMax + 2);
        d[0] = 1.0f;
        double run = 0.0;
        for (int t = 1; t <= tMax + 1; ++t)
        {
            double s = 0.0;
            for (int i = 0; i < window; ++i)
            {
                const float x = b[i] - b[i + t];
                s += (double)x * x;
            }
            run += s;
            d[(size_t)t] = run > 0.0 ? (float)(s * t / run) : 1.0f;
        }
        int tau = -1;
        for (int t = tMin; t <= tMax; ++t)
            if (d[(size_t)t] < 0.12f)
            {
                while (t + 1 <= tMax && d[(size_t)t + 1] < d[(size_t)t])
                    ++t;
                tau = t;
                break;
            }
        if (tau < 0)
            return 0.0f;
        const float a = d[(size_t)tau - 1], c0 = d[(size_t)tau], c = d[(size_t)tau + 1];
        const float den = a + c - 2.0f * c0;
        return (float)(sr / (tau + (den != 0.0f ? (a - c) / (2.0f * den) : 0.0f)));
    }

    void show(float f)
    {
        const float m = 69.0f + 12.0f * std::log2(f / a4);
        const int target = lock >= 0 ? lock : juce::roundToInt(m);
        const float c = (m - (float)target) * 100.0f;
        if (target != lastMidi)
        {
            dc = c;
            lastMidi = target;
        }
        else
            dc = dc * 0.55f + c * 0.45f;
        r.state = std::abs(dc) < inTuneCents ? Reading::State::in : Reading::State::off;
        r.target = target;
        r.cents = dc;
        r.hz = f;
        r.string = lock >= 0 ? lock : nearestString(m);
    }

    int nearestString(float m) const
    {
        int best = -1;
        float bestDistance = 2.5f;
        for (int s : strings())
            if (std::abs(m - (float)s) < bestDistance)
            {
                bestDistance = std::abs(m - (float)s);
                best = s;
            }
        return best;
    }

    void goIdle()
    {
        r.state = Reading::State::idle;
        r.string = -1;
        hist.clear();
    }

    static constexpr int window = 2048;
    float a4 = 440.0f;
    int tuning = 0, lock = -1, lastMidi = -1;
    float dc = 0.0f;
    double lastSignal = 0.0;
    std::vector<float> buf, d, hist;
    Reading r;
};
} // namespace mage::attuner
