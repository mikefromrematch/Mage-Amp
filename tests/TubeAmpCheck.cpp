// Checks the lead amp's circuit model piece by piece against the circuit maths,
// then the whole amp: quiet when idle, stable, knobs working the right way, fast.
#include <JuceHeader.h>
#include "dsp/TubeAmp.h"
#include <complex>
#include <cstdio>

using namespace mage::dsp::tube;

namespace
{
int failures = 0;
void check(bool ok, const juce::String& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (!ok)
        ++failures;
}

using cd = std::complex<double>;

// The tone stack solved directly as a circuit (nodal analysis) at one frequency.
// Input -> C1 -> treble pot (output at its wiper) -> bass pot -> mid pot -> ground;
// input -> slope resistor -> C2 to the treble/bass junction and C3 to the mid wiper.
cd toneStackByNodes(const ToneStackParts& p, double t, double m, double l, double hz)
{
    const cd s(0.0, juce::MathConstants<double>::twoPi * hz);
    enum { A, Out, B, N1, M, W, count };
    cd Y[count][count] {};
    cd I[count] {};
    const double eps = 1.0;   // a pot turned fully down still has a little resistance
    auto between = [&](int a, int b, cd y)
    {
        if (a >= 0) Y[a][a] += y;
        if (b >= 0) Y[b][b] += y;
        if (a >= 0 && b >= 0) { Y[a][b] -= y; Y[b][a] -= y; }
    };
    auto fromInput = [&](int a, cd y) { Y[a][a] += y; I[a] += y * 1.0; };   // 1 V at the input
    fromInput(A, s * p.c1);
    between(A, Out, 1.0 / ((1.0 - t) * p.r1 + eps));
    between(Out, B, 1.0 / (t * p.r1 + eps));
    fromInput(N1, 1.0 / p.r4);
    between(N1, B, s * p.c2);
    between(B, M, 1.0 / (l * p.r2 + eps));
    // The mid pot: its top meets the bass pot, the mid cap goes to its wiper.
    between(N1, W, s * p.c3);
    between(M, W, 1.0 / ((1.0 - m) * p.r3 + eps));
    between(W, -1, 1.0 / (m * p.r3 + eps));
    // Gaussian elimination.
    for (int c = 0; c < count; ++c)
    {
        int pivot = c;
        for (int r = c + 1; r < count; ++r)
            if (std::abs(Y[r][c]) > std::abs(Y[pivot][c])) pivot = r;
        for (int k = 0; k < count; ++k) std::swap(Y[c][k], Y[pivot][k]);
        std::swap(I[c], I[pivot]);
        for (int r = c + 1; r < count; ++r)
        {
            const cd f = Y[r][c] / Y[c][c];
            for (int k = c; k < count; ++k) Y[r][k] -= f * Y[c][k];
            I[r] -= f * I[c];
        }
    }
    cd v[count];
    for (int r = count - 1; r >= 0; --r)
    {
        cd sum = I[r];
        for (int k = r + 1; k < count; ++k) sum -= Y[r][k] * v[k];
        v[r] = sum / Y[r][r];
    }
    return v[Out];
}

cd toneStackByFormula(const ToneStackParts& p, double t, double m, double l, double hz)
{
    std::array<double, 4> b, a;
    toneStackAnalog(p, t, m, l, b, a);
    const cd s(0.0, juce::MathConstants<double>::twoPi * hz);
    return (b[0] + s * (b[1] + s * (b[2] + s * b[3]))) / (a[0] + s * (a[1] + s * (a[2] + s * a[3])));
}

double db(double x) { return 20.0 * std::log10(juce::jmax(1e-12, x)); }

// Level (dB) of a sine at hz through a mono process function, after it settles.
template <typename F>
double sineLevel(F&& process, double fs, double hz, double amp)
{
    const int n = (int)(fs * 0.5);
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double y = process(amp * std::sin(juce::MathConstants<double>::twoPi * hz * i / fs));
        if (i > n / 2) sum += y * y;
    }
    return db(std::sqrt(sum / (n - n / 2 - 1)) * std::sqrt(2.0));
}

// Distortion (%) of a sine at hz through a process function, after it settles.
template <typename F>
double distortion(F&& process, double fs, double hz, double amp)
{
    const int n = (int)fs, cycles = (int)(fs / hz * 40);
    std::vector<double> y((size_t)n);
    for (int i = 0; i < n; ++i)
        y[(size_t)i] = process(amp * std::sin(juce::MathConstants<double>::twoPi * hz * i / fs));
    double mean = 0.0, re = 0.0, im = 0.0, total = 0.0;
    for (int i = n - cycles; i < n; ++i) mean += y[(size_t)i];
    mean /= cycles;
    for (int i = n - cycles; i < n; ++i)
    {
        const double v = y[(size_t)i] - mean, ph = juce::MathConstants<double>::twoPi * hz * i / fs;
        re += v * std::cos(ph);
        im += v * std::sin(ph);
        total += v * v;
    }
    const double fundamental = 2.0 * (re * re + im * im) / cycles;
    return 100.0 * std::sqrt(juce::jmax(0.0, 1.0 - fundamental / (total + 1e-30)));
}

// Energy in octave bands around hz, for comparing tone settings with a noisy input.
struct Bands { double low = 0, mid = 0, high = 0; };
} // namespace

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    constexpr double fs = 44100.0 * 4;

    // ---- Tone stack: the formula against the circuit ----
    for (const auto& [stackName, parts] : { std::pair<const char*, ToneStackParts>("lead", ToneStackParts {}),
                                            { "clean", CleanAmp::parts() } })
    {
        double worst = 0.0;
        for (double t : { 0.0, 0.3, 0.5, 1.0 })
            for (double m : { 0.05, 0.5, 1.0 })
                for (double l : { 0.0, 0.001, 0.01, 0.05, 0.2, 1.0 })
                    for (double hz : { 40.0, 120.0, 400.0, 1000.0, 3000.0, 8000.0 })
                    {
                        const double a = db(std::abs(toneStackByNodes(parts, t, m, l, hz)));
                        const double b = db(std::abs(toneStackByFormula(parts, t, m, l, hz)));
                        worst = juce::jmax(worst, std::abs(a - b));
                        if (std::abs(a - b) > 1.0 && std::getenv("TS_DEBUG") != nullptr)
                            std::printf("     t %.2f m %.2f l %.2f %5.0f Hz: circuit %6.1f formula %6.1f\n", t, m, l, hz, a, b);
                    }
        check(worst < 0.05, juce::String::formatted("%s tone stack formula matches the circuit (worst %.3f dB)", stackName, worst));

        // The digital version against the formula (bilinear transform at 176.4 kHz).
        ToneStack ts;
        ts.parts = parts;
        ts.prepare(fs);
        ts.setKnobs(0.5, 0.5, 0.5);
        double worstDigital = 0.0;
        const auto taper = [](double x) { return (std::pow(10.0, 2.0 * x) - 1.0) / 99.0; };
        for (double hz : { 60.0, 250.0, 1000.0, 4000.0, 10000.0 })
        {
            ts.reset();
            const double digital = sineLevel([&](double x) { return ts.process(x); }, fs, hz, 1.0);
            const double analog = db(std::abs(toneStackByFormula(parts, 0.5, taper(0.5), taper(0.5), hz)));
            worstDigital = juce::jmax(worstDigital, std::abs(digital - analog));
        }
        check(worstDigital < 0.2, juce::String::formatted("the digital %s tone stack follows it (worst %.3f dB)", stackName, worstDigital));
        std::printf("     %s tone stack at noon: 100 Hz %.1f dB, 500 Hz %.1f dB, 3 kHz %.1f dB\n",
                    stackName, db(std::abs(toneStackByFormula(parts, 0.5, taper(0.5), taper(0.5), 100.0))),
                    db(std::abs(toneStackByFormula(parts, 0.5, taper(0.5), taper(0.5), 500.0))),
                    db(std::abs(toneStackByFormula(parts, 0.5, taper(0.5), taper(0.5), 3000.0))));
    }

    // ---- One triode stage ----
    {
        StageCircuit c;   // 100k plate, 1.5k cathode with 1 uF, 330 V
        c.cCoupling = 0.0;
        TriodeStage stage;
        stage.setCircuit(c, std::make_shared<StageTable>(c));
        stage.prepare(fs);
        const double vp = stage.restingPlateVolts();
        check(vp > 140.0 && vp < 260.0, juce::String::formatted("a 12AX7 stage rests at %.0f V on the plate", vp));
        stage.reset();
        const double gain = sineLevel([&](double x) { return stage.process(x); }, fs, 1000.0, 0.01) - db(0.01);
        check(gain > 30.0 && gain < 38.0, juce::String::formatted("and gains %.1f dB (a bypassed 12AX7: about 34)", gain));
        stage.reset();
        const double lowGain = sineLevel([&](double x) { return stage.process(x); }, fs, 30.0, 0.01) - db(0.01);
        check(lowGain < gain - 3.0, juce::String::formatted("less in the deep lows, where the cathode cap lets go (%.1f dB at 30 Hz)", lowGain));

        // Push it hard: the positive half clips (grid current) sooner than the negative.
        stage.reset();
        double hi = -1e9, lo = 1e9;
        for (int i = 0; i < (int)fs / 10; ++i)
        {
            const double y = stage.process(8.0 * std::sin(juce::MathConstants<double>::twoPi * 200.0 * i / fs));
            if (i > (int)fs / 20) { hi = juce::jmax(hi, y); lo = juce::jmin(lo, y); }
        }
        check(std::abs(hi + lo) > 5.0, juce::String::formatted("and clips unevenly when driven (+%.0f / %.0f V)", hi, lo));

        StageCircuit cold;
        cold.rCathode = 0.0; cold.cCathode = 0.0; cold.rCathodeBare = 10e3; cold.cCoupling = 0.0;
        TriodeStage clipper;
        clipper.setCircuit(cold, std::make_shared<StageTable>(cold));
        clipper.prepare(fs);
        const double coldGain = sineLevel([&](double x) { return clipper.process(x); }, fs, 1000.0, 0.01) - db(0.01);
        check(coldGain > 12.0 && coldGain < 22.0, juce::String::formatted("the cold clipper gains far less (%.1f dB)", coldGain));
    }

    // ---- The whole amp ----
    LeadAmp amp;
    amp.prepare(fs);
    {
        double worst = 0.0;
        amp.reset();
        for (int i = 0; i < (int)fs; ++i)
        {
            const double y = amp.process(0.0);
            if (i > (int)fs / 2) worst = juce::jmax(worst, std::abs(y));
        }
        check(worst < 1e-4, juce::String::formatted("silent when nothing is played (%.1e)", worst));

        // Stable: a loud burst, then silence, must die away.
        bool finite = true;
        double tail = 0.0;
        for (int i = 0; i < (int)fs; ++i)
        {
            const double x = i < (int)fs / 10 ? 0.8 * std::sin(juce::MathConstants<double>::twoPi * 82.0 * i / fs) : 0.0;
            const double y = amp.process(x);
            finite = finite && std::isfinite(y);
            if (i > (int)(fs * 0.7)) tail = juce::jmax(tail, std::abs(y));
        }
        check(finite && tail < 1e-3, juce::String::formatted("settles after a loud note (%.1e left after 0.6 s)", tail));
    }

    // Gain: the higher the GAIN, the more the preamp squeezes. Played 20 dB harder,
    // a clean preamp comes out 20 dB louder; a saturated one hardly louder at all.
    {
        const auto preampLevel = [&](double gain, double input)
        {
            LeadAmp::Knobs k;
            k.gain = gain;
            amp.setKnobs(k);
            amp.reset();
            const int n = (int)fs;
            double sum = 0.0;
            for (int i = 0; i < n; ++i)
            {
                amp.process(input * std::sin(juce::MathConstants<double>::twoPi * 110.0 * i / fs));
                if (i >= n / 2) sum += amp.taps[3] * amp.taps[3];
            }
            return 10.0 * std::log10(sum / (n - n / 2) + 1e-20);
        };
        double last = 99.0;
        bool squeezing = true;
        juce::String growth;
        for (double g : { 0.1, 0.3, 0.5, 0.7, 0.85, 1.0 })
        {
            const double grow = preampLevel(g, 0.1) - preampLevel(g, 0.01);
            growth << juce::String(grow, 1) << " ";
            squeezing = squeezing && grow <= last + 0.3;
            last = grow;
        }
        check(squeezing, "more GAIN, more squeeze (dB louder for 20 dB harder, gain 1, 3, 5, 7, 8.5, 10): " + growth);
    }

    // Tone and power-amp knobs push the right way (sines, so it's the response, not clipping).
    {
        const auto levelAt = [&](LeadAmp::Knobs k, double hz)
        {
            k.gain = 0.0;      // keep it clean enough to measure
            k.master = 0.3;
            amp.setKnobs(k);
            amp.reset();
            return sineLevel([&](double x) { return amp.process(x); }, fs, hz, 0.005);
        };
        LeadAmp::Knobs flat;
        auto withKnob = [&](double LeadAmp::Knobs::*field, double v) { auto k = flat; k.*field = v; return k; };
        struct Case { const char* name; double LeadAmp::Knobs::*field; double hz; };
        for (const Case& c : { Case { "BASS", &LeadAmp::Knobs::bass, 100.0 }, Case { "MIDDLE", &LeadAmp::Knobs::mid, 500.0 },
                               Case { "TREBLE", &LeadAmp::Knobs::treble, 3000.0 }, Case { "PRESENCE", &LeadAmp::Knobs::presence, 5000.0 },
                               Case { "DEPTH", &LeadAmp::Knobs::depth, 90.0 } })
        {
            const double down = levelAt(withKnob(c.field, 0.1), c.hz), up = levelAt(withKnob(c.field, 0.9), c.hz);
            check(up > down + 2.0, juce::String::formatted("%s lifts %.0f Hz (%+.1f dB from 1 to 9)", c.name, c.hz, up - down));
        }
    }

    // Fast enough: one second at the oversampled rate.
    {
        LeadAmp::Knobs k;
        k.gain = 0.8;
        amp.setKnobs(k);
        const auto start = juce::Time::getHighResolutionTicks();
        double sink = 0.0;
        for (int i = 0; i < (int)fs; ++i)
            sink += amp.process(0.3 * std::sin(juce::MathConstants<double>::twoPi * 82.0 * i / fs));
        const double sec = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
        check(sec < 0.25 && std::isfinite(sink), juce::String::formatted("fast enough: %.1f%% of one core at 4x oversampling", 100.0 * sec));
    }

    // ---- The clean amp ----
    {
        CleanAmp clean;
        clean.prepare(fs);
        double worst = 0.0;
        for (int i = 0; i < (int)fs; ++i)
        {
            const double y = clean.process(0.0);
            if (i > (int)fs / 2) worst = juce::jmax(worst, std::abs(y));
        }
        check(worst < 1e-4, juce::String::formatted("clean amp: silent when nothing is played (%.1e)", worst));
        bool finite = true;
        double tail = 0.0;
        for (int i = 0; i < (int)fs; ++i)
        {
            const double x = i < (int)fs / 10 ? 0.8 * std::sin(juce::MathConstants<double>::twoPi * 82.0 * i / fs) : 0.0;
            const double y = clean.process(x);
            finite = finite && std::isfinite(y);
            if (i > (int)(fs * 0.7)) tail = juce::jmax(tail, std::abs(y));
        }
        check(finite && tail < 1e-3, juce::String::formatted("clean amp: settles after a loud note (%.1e left after 0.6 s)", tail));

        // Headroom: clean when played normally at sensible settings, breaking up only
        // when VOLUME (or MASTER) goes up and you dig in. Real DIs average about a 0.05
        // sine when played normally and 0.12 for hard chugs; 0.15 is digging in.
        const auto thd = [&](double gain, double master, double input)
        {
            CleanAmp::Knobs k;
            k.gain = gain;
            k.master = master;
            clean.setKnobs(k);
            clean.reset();
            return distortion([&](double x) { return clean.process(x); }, fs, 110.0, input);
        };
        if (std::getenv("CLEAN_DEBUG") != nullptr)
            for (double g : { 0.5, 1.0 })
                for (double in : { 0.05, 0.15, 0.3 })
                {
                    CleanAmp::Knobs k;
                    k.gain = g;
                    clean.setKnobs(k);
                    for (int t = 0; t < 4; ++t)
                    {
                        clean.reset();
                        double peak = 0.0;
                        const double d = distortion([&](double x)
                        {
                            const double y = clean.process(x);
                            const double v = t < 3 ? clean.taps[(size_t)t] : y;
                            peak = juce::jmax(peak, std::abs(v));
                            return v;
                        }, fs, 110.0, in);
                        std::printf("     volume %.1f in %.2f  %s: %5.1f%%  peak %.2f\n", g, in, t < 3 ? (t == 0 ? "V1" : t == 1 ? "V2" : "V3") : "out", d, peak);
                    }
                }
        juce::String row;
        double last = 0.0;
        bool rising = true;
        for (double g : { 0.3, 0.5, 0.7, 0.85, 1.0 })
        {
            const double d = thd(g, 0.5, 0.15);
            row << juce::String(d, 1) << "% ";
            rising = rising && d >= last - 0.2;
            last = d;
        }
        std::printf("     clean amp distortion, digging in (VOLUME 3, 5, 7, 8.5, 10): %s\n", row.toRawUTF8());
        const double soft = thd(0.5, 0.5, 0.05), noon = thd(0.5, 0.5, 0.15), full = thd(1.0, 0.5, 0.15);
        check(soft < 1.0, juce::String::formatted("clean amp: clean at noon, played normally (%.2f%%)", soft));
        check(noon < 5.0, juce::String::formatted("clean amp: still clean at noon, digging in (%.1f%%)", noon));
        check(full > 8.0, juce::String::formatted("clean amp: breaks up with VOLUME flat out (%.1f%%)", full));
        check(rising, "clean amp: more VOLUME, more breakup");
        const double hot = thd(0.5, 1.0, 0.15), lowMaster = thd(0.5, 0.2, 0.15);
        check(hot > noon + 3.0 && lowMaster < noon + 0.5,
              juce::String::formatted("clean amp: MASTER up pushes the power tubes (%.1f%% at 2, %.1f%% at 5, %.1f%% at 10)", lowMaster, noon, hot));

        const auto levelAt = [&](CleanAmp::Knobs k, double hz)
        {
            k.gain = 0.3;
            k.master = 0.3;
            clean.setKnobs(k);
            clean.reset();
            return sineLevel([&](double x) { return clean.process(x); }, fs, hz, 0.01);
        };
        CleanAmp::Knobs flat;
        auto withKnob = [&](double CleanAmp::Knobs::*field, double v) { auto k = flat; k.*field = v; return k; };
        struct Case { const char* name; double CleanAmp::Knobs::*field; double hz; };
        for (const Case& c : { Case { "BASS", &CleanAmp::Knobs::bass, 100.0 }, Case { "MIDDLE", &CleanAmp::Knobs::mid, 500.0 },
                               Case { "TREBLE", &CleanAmp::Knobs::treble, 3000.0 }, Case { "PRESENCE", &CleanAmp::Knobs::presence, 5000.0 },
                               Case { "DEPTH", &CleanAmp::Knobs::depth, 90.0 } })
        {
            const double down = levelAt(withKnob(c.field, 0.1), c.hz), up = levelAt(withKnob(c.field, 0.9), c.hz);
            check(up > down + 2.0, juce::String::formatted("clean amp: %s lifts %.0f Hz (%+.1f dB from 1 to 9)", c.name, c.hz, up - down));
        }

        CleanAmp::Knobs k;
        clean.setKnobs(k);
        const auto start = juce::Time::getHighResolutionTicks();
        double sink = 0.0;
        for (int i = 0; i < (int)fs; ++i)
            sink += clean.process(0.3 * std::sin(juce::MathConstants<double>::twoPi * 82.0 * i / fs));
        const double sec = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
        check(sec < 0.25 && std::isfinite(sink), juce::String::formatted("clean amp: %.1f%% of one core at 4x oversampling", 100.0 * sec));
    }

    std::printf("%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
