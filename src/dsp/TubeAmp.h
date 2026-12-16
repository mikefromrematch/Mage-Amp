#pragma once
// A circuit model of a classic American high-gain lead amp (the SLO-100 family):
// four 12AX7 gain stages, one of them a cold clipper, a cathode follower, the
// treble/bass/mid tone stack, then a push-pull power amp with negative feedback
// (presence and depth) and a sagging supply. Runs at the oversampled rate.
//
// Each triode stage is solved from Koren's 12AX7 equations with its plate load,
// cathode resistor and grid current, ahead of time into a table. What changes from
// moment to moment is modelled live: the coupling capacitor charging when the grid
// conducts (blocking), and the bypassed cathode drifting with the signal (bias shift).
#include <JuceHeader.h>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace mage::dsp::tube
{
// ---------------------------------------------------------------------------
// 12AX7 (Koren): plate current in amps for grid-cathode and plate-cathode volts.
inline double triodePlateCurrent(double vgk, double vpk) noexcept
{
    constexpr double mu = 100.0, ex = 1.4, kg1 = 1060.0, kp = 600.0, kvb = 300.0;
    if (vpk <= 0.0)
        return 0.0;
    const double z = kp * (1.0 / mu + vgk / std::sqrt(kvb + vpk * vpk));
    const double soft = z > 30.0 ? z : std::log1p(std::exp(z));
    const double e1 = vpk / kp * soft;
    return e1 > 0.0 ? 2.0 * std::pow(e1, ex) / kg1 : 0.0;
}

// Grid current once the grid goes positive of the cathode (a soft diode).
inline double triodeGridCurrent(double vgk) noexcept
{
    constexpr double k = 4.0;
    const double x = k * vgk;
    const double soft = (x > 30.0 ? x : std::log1p(std::exp(x))) / k;
    return 2.0e-4 * std::pow(soft, 1.5);
}

// ---------------------------------------------------------------------------
struct StageCircuit
{
    double bPlus = 330.0;      // supply at the top of the plate resistor
    double rPlate = 100e3;
    double rCathode = 1.5e3;   // the part of the cathode resistor that's bypassed
    double cCathode = 1e-6;    // its bypass capacitor (0: none)
    double rCathodeBare = 0.0; // the unbypassed part (a cold clipper has only this)
    double rStopper = 68e3;    // source resistance the grid current flows through
    double rGridLeak = 1e6;
    double cCoupling = 22e-9;  // capacitor into this stage's grid (0: direct)
};

// A triode stage's currents as a function of u: the volts at the grid stopper's
// far end, relative to the bypassed part of the cathode.
class StageTable
{
public:
    static constexpr double uMin = -250.0, uMax = 150.0;
    static constexpr int size = 4096;

    explicit StageTable(const StageCircuit& c)
    {
        // Sweep the grid-cathode voltage, solving the plate current on the load line,
        // then resample onto an even grid in u (u only ever rises with vgk).
        std::vector<double> us, ips, igs;
        const int sweep = 24000;
        for (int k = 0; k <= sweep; ++k)
        {
            const double vgk = -260.0 + 300.0 * k / sweep;
            const double ig = triodeGridCurrent(vgk);
            double lo = 0.0, hi = c.bPlus / (c.rPlate + c.rCathodeBare);
            for (int it = 0; it < 48; ++it)
            {
                const double ip = 0.5 * (lo + hi);
                const double vpk = c.bPlus - ip * c.rPlate - (ip + ig) * c.rCathodeBare;
                (ip - triodePlateCurrent(vgk, vpk) > 0.0 ? hi : lo) = ip;
            }
            const double ip = 0.5 * (lo + hi);
            us.push_back(vgk + (ip + ig) * c.rCathodeBare + ig * c.rStopper);
            ips.push_back(ip);
            igs.push_back(ig);
        }
        ip.resize(size);
        ig.resize(size);
        size_t j = 0;
        for (int k = 0; k < size; ++k)
        {
            const double u = uMin + (uMax - uMin) * k / (size - 1);
            while (j + 2 < us.size() && us[j + 1] < u)
                ++j;
            const double t = juce::jlimit(0.0, 1.0, (u - us[j]) / juce::jmax(1e-12, us[j + 1] - us[j]));
            ip[(size_t)k] = (float)(ips[j] + (ips[j + 1] - ips[j]) * t);
            ig[(size_t)k] = (float)(igs[j] + (igs[j + 1] - igs[j]) * t);
        }
    }

    // Plate and grid current (amps) at u, linearly interpolated.
    void lookup(double u, double& plate, double& grid) const noexcept
    {
        const double x = (juce::jlimit(uMin, uMax, u) - uMin) * ((size - 1) / (uMax - uMin));
        const int i = juce::jmin((int)x, size - 2);
        const double t = x - i;
        plate = ip[(size_t)i] + (ip[(size_t)i + 1] - ip[(size_t)i]) * t;
        grid = ig[(size_t)i] + (ig[(size_t)i + 1] - ig[(size_t)i]) * t;
    }

private:
    std::vector<float> ip, ig;
};

// One live triode stage. Input and output are AC volts (the plate's swing).
class TriodeStage
{
public:
    void setCircuit(const StageCircuit& c, std::shared_ptr<const StageTable> t)
    {
        circuit = c;
        table = std::move(t);
        // Resting point: the bypassed cathode sits where its own current puts it.
        double lo = 0.0, hi = 20.0;
        for (int it = 0; it < 60; ++it)
        {
            const double vk = 0.5 * (lo + hi);
            double ipq, igq;
            table->lookup(-vk, ipq, igq);
            ((ipq + igq) * circuit.rCathode - vk > 0.0 ? lo : hi) = vk;
        }
        restCathode = circuit.cCathode > 0.0 ? 0.5 * (lo + hi) : 0.0;
        double igq;
        table->lookup(-restCathode, restPlate, igq);
        reset();
    }

    void prepare(double sampleRate) { dt = 1.0 / sampleRate; }

    void reset() noexcept
    {
        vCoupling = 0.0;
        vCathode = restCathode;
    }

    double restingPlateVolts() const { return circuit.bPlus - restPlate * circuit.rPlate; }

    double process(double vin) noexcept
    {
        const double grid = circuit.cCoupling > 0.0 ? vin - vCoupling : vin;
        double ip, ig;
        table->lookup(grid - vCathode, ip, ig);
        if (circuit.cCoupling > 0.0)   // charged by the grid leak and, when it conducts, the grid
            vCoupling += dt / circuit.cCoupling * (grid / circuit.rGridLeak + ig);
        if (circuit.cCathode > 0.0)
            vCathode += dt / circuit.cCathode * (ip + ig - vCathode / circuit.rCathode);
        return -(ip - restPlate) * circuit.rPlate;
    }

private:
    StageCircuit circuit;
    std::shared_ptr<const StageTable> table;
    double dt = 1.0 / 192000.0, vCoupling = 0.0, vCathode = 0.0, restCathode = 0.0, restPlate = 0.0;
};

// The tables depend only on the circuit, so every amp shares them.
inline std::shared_ptr<const StageTable> sharedTable(const StageCircuit& c)
{
    static juce::CriticalSection lock;
    static std::vector<std::pair<std::array<double, 4>, std::shared_ptr<const StageTable>>> cache;
    const std::array<double, 4> key { c.bPlus, c.rPlate, c.rCathodeBare, c.rStopper };
    const juce::ScopedLock sl(lock);
    for (auto& [k, t] : cache)
        if (k == key)
            return t;
    cache.emplace_back(key, std::make_shared<const StageTable>(c));
    return cache.back().second;
}

// ---------------------------------------------------------------------------
// Treble / bass / mid tone stack (Yeh & Smith's analysis of the classic passive
// network), its three positions from 0 to 1, discretised with the bilinear transform.
struct ToneStackParts
{
    double r1 = 250e3, r2 = 1e6, r3 = 25e3, r4 = 47e3;   // treble, bass, mid pots, slope resistor
    double c1 = 470e-12, c2 = 20e-9, c3 = 20e-9;
};

// Continuous-time coefficients: H(s) = (b0 + b1 s + b2 s^2 + b3 s^3) / (1 + a1 s + a2 s^2 + a3 s^3).
inline void toneStackAnalog(const ToneStackParts& p, double t, double m, double l,
                            std::array<double, 4>& b, std::array<double, 4>& a) noexcept
{
    const double R1 = p.r1, R2 = p.r2, R3 = p.r3, R4 = p.r4, C1 = p.c1, C2 = p.c2, C3 = p.c3;
    b[0] = 0.0;
    b[1] = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
    b[2] = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
         + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
         + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
         + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
         + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
    b[3] = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
         - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
         + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
         + t * C1 * C2 * C3 * R1 * R3 * R4 - t * m * C1 * C2 * C3 * R1 * R3 * R4
         + t * l * C1 * C2 * C3 * R1 * R2 * R4;
    a[0] = 1.0;
    a[1] = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
    a[2] = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
         + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
         - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
         + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
         + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
    a[3] = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
         - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
         + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3 - C1 * C2 * C3 * R1 * R3 * R4)
         + l * C1 * C2 * C3 * R1 * R2 * R4
         + C1 * C2 * C3 * R1 * R3 * R4;
}

class ToneStack
{
public:
    void prepare(double sampleRate) { fs = sampleRate; reset(); }
    void reset() noexcept { z = {}; }

    // Knob positions 0..1; bass and mid are log-taper pots like the real ones.
    void setKnobs(double treble, double bass, double mid)
    {
        const auto taper = [](double x) { return (std::pow(10.0, 2.0 * juce::jlimit(0.0, 1.0, x)) - 1.0) / 99.0; };
        std::array<double, 4> b, a;
        toneStackAnalog(parts, juce::jlimit(0.0, 1.0, treble), taper(mid), taper(bass), b, a);
        // Bilinear transform, s = c (1 - z^-1) / (1 + z^-1).
        const double c = 2.0 * fs;
        const double c2 = c * c, c3 = c2 * c;
        const double B0 = b[0] + b[1] * c + b[2] * c2 + b[3] * c3;
        const double B1 = 3 * b[0] + b[1] * c - b[2] * c2 - 3 * b[3] * c3;
        const double B2 = 3 * b[0] - b[1] * c - b[2] * c2 + 3 * b[3] * c3;
        const double B3 = b[0] - b[1] * c + b[2] * c2 - b[3] * c3;
        const double A0 = a[0] + a[1] * c + a[2] * c2 + a[3] * c3;
        const double A1 = 3 * a[0] + a[1] * c - a[2] * c2 - 3 * a[3] * c3;
        const double A2 = 3 * a[0] - a[1] * c - a[2] * c2 + 3 * a[3] * c3;
        const double A3 = a[0] - a[1] * c + a[2] * c2 - a[3] * c3;
        nb = { B0 / A0, B1 / A0, B2 / A0, B3 / A0 };
        na = { 1.0, A1 / A0, A2 / A0, A3 / A0 };
    }

    double process(double x) noexcept
    {
        // Transposed direct form II.
        const double y = nb[0] * x + z[0];
        z[0] = nb[1] * x - na[1] * y + z[1];
        z[1] = nb[2] * x - na[2] * y + z[2];
        z[2] = nb[3] * x - na[3] * y;
        return y;
    }

    ToneStackParts parts;

private:
    double fs = 192000.0;
    std::array<double, 4> nb {}, na { 1.0, 0.0, 0.0, 0.0 }, z {};
};

// ---------------------------------------------------------------------------
// Simple first-order sections for the passive networks around the tubes.
class OnePoleLP
{
public:
    void set(double fs, double hz) { a = std::exp(-juce::MathConstants<double>::twoPi * hz / fs); }
    double process(double x) noexcept { return y = x + (y - x) * a; }
    void reset() noexcept { y = 0.0; }
private:
    double a = 0.0, y = 0.0;
};

// Any first-order network, (b0 + b1 s) / (a0 + a1 s), through the bilinear transform.
class FirstOrder
{
public:
    void setAnalog(double fs, double b0, double b1, double a0, double a1)
    {
        const double c = 2.0 * fs;
        const double n = a0 + a1 * c;
        k0 = (b0 + b1 * c) / n;
        k1 = (b0 - b1 * c) / n;
        p1 = (a0 - a1 * c) / n;
    }
    double process(double x) noexcept
    {
        const double y = k0 * x + z;
        z = k1 * x - p1 * y;
        return y;
    }
    void reset() noexcept { z = 0.0; }
private:
    double k0 = 1.0, k1 = 0.0, p1 = 0.0, z = 0.0;
};

class OnePoleHP
{
public:
    void set(double fs, double hz) { lp.set(fs, hz); }
    double process(double x) noexcept { return x - lp.process(x); }
    void reset() noexcept { lp.reset(); }
private:
    OnePoleLP lp;
};

// ---------------------------------------------------------------------------
// Push-pull pentode power amp with phase inverter, output transformer, speaker
// load, negative feedback (presence and depth act on it) and supply sag.
// Works in normalised units: about 1 at the output is full power.
// The voicing: transformer, speaker, feedback, tubes and supply. Set it before prepare().
struct PowerVoicing
{
    double otLowHz = 38.0, otHighHz = 9000.0;                   // what the output transformer passes
    double speakerLowHz = 105.0, speakerLowQ = 1.3, speakerLowGain = 1.3;   // the speaker's bass resonance
    double speakerBodyHz = 250.0, speakerBodyQ = 0.9, speakerBodyGain = 1.0; // cone and cab's low-mid weight (acoustic)
    double speakerMidHz = 1600.0, speakerMidQ = 0.9, speakerMidGain = 1.4;  // the cone's upper-mid bark
    double speakerHighHz = 2500.0, speakerHighGain = 1.1;       // its rising top
    double presenceHz = 3200.0, presenceDb = 16.0;              // most PRESENCE takes out of the feedback
    double depthHz = 110.0, depthDb = 14.0;                     // most DEPTH takes out of the feedback
    double feedbackAmount = 2.5;                                // 2.5: about 12 dB of negative feedback
    double bias = 0.08;                                         // idle current, relative
    double sagDepth = 0.08, sagAttackSec = 0.004, sagReleaseSec = 0.040;   // supply: how far and how fast it sags
};

class PowerAmp
{
    using Coeffs = juce::dsp::IIR::ArrayCoefficients<double>;
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        for (auto* f : { &otLow1, &otLow2 }) f->set(fs, voicing.otLowHz);
        otHigh.set(fs, voicing.otHighHz);
        fbLow.set(fs, 22000.0);
        auto spec = juce::dsp::ProcessSpec { fs, 1, 1 };
        for (auto* f : { &speakerLow, &speakerBody, &speakerMid, &speakerHigh, &presenceFb, &depthFb })
        {
            f->prepare(spec);
            f->reset();
        }
        // The speaker's impedance bump and rising top end, seen through modest damping.
        const auto& v = voicing;
        *speakerLow.coefficients = Coeffs::makePeakFilter(fs, v.speakerLowHz, v.speakerLowQ, v.speakerLowGain);
        *speakerBody.coefficients = Coeffs::makePeakFilter(fs, v.speakerBodyHz, v.speakerBodyQ, v.speakerBodyGain);
        *speakerMid.coefficients = Coeffs::makePeakFilter(fs, v.speakerMidHz, v.speakerMidQ, v.speakerMidGain);
        *speakerHigh.coefficients = Coeffs::makeHighShelf(fs, v.speakerHighHz, 0.6, v.speakerHighGain);
        sagAttack = std::exp(-1.0 / (fs * v.sagAttackSec));
        sagRelease = std::exp(-1.0 / (fs * v.sagReleaseSec));
        setKnobs(0.5, 0.5);
        reset();
    }

    void reset() noexcept
    {
        for (auto* f : { &otLow1, &otLow2 }) f->reset();
        otHigh.reset();
        fbLow.reset();
        for (auto* f : { &speakerLow, &speakerBody, &speakerMid, &speakerHigh, &presenceFb, &depthFb }) f->reset();
        feedback = 0.0;
        supply = 1.0;
        draw = idleDraw();
    }

    // Presence and depth take treble / bass out of the feedback, so they come up at the speaker.
    // Doesn't allocate, so it's fine on the audio thread.
    void setKnobs(double presence, double depth)
    {
        *presenceFb.coefficients = Coeffs::makeHighShelf(
            fs, voicing.presenceHz, 0.6, juce::Decibels::decibelsToGain(-voicing.presenceDb * juce::jlimit(0.0, 1.0, presence)));
        *depthFb.coefficients = Coeffs::makeLowShelf(
            fs, voicing.depthHz, 0.7, juce::Decibels::decibelsToGain(-voicing.depthDb * juce::jlimit(0.0, 1.0, depth)));
    }

    double process(double x) noexcept
    {
        // Phase inverter: a long-tailed pair, soft at the extremes.
        const double in = x - voicing.feedbackAmount * feedback;
        const double drive = 1.6 * std::tanh(in / 1.6);
        // Two output tubes, each conducting on its half (class AB, so they overlap a little).
        const double a = tubeCurrent(voicing.bias + drive), b = tubeCurrent(voicing.bias - drive);
        double y = (a - b) * supply;
        // Supply sag: the more current, the lower the voltage (fast down, slow back).
        const double now = a + b;
        draw = now > draw ? now + (draw - now) * sagAttack : now + (draw - now) * sagRelease;
        supply = 1.0 - voicing.sagDepth * juce::jmax(0.0, draw - idleDraw());
        // Output transformer (it can't pass the deepest lows or the highest highs).
        y = otHigh.process(otLow2.process(otLow1.process(y)));
        y = speakerHigh.processSample(speakerMid.processSample(speakerLow.processSample(y)));
        feedback = fbLow.process(depthFb.processSample(presenceFb.processSample(y)));
        // The cone and cabinet's own acoustic weight: the feedback only sees the voltage at
        // the speaker terminals, so this is outside the loop and isn't flattened by it.
        return speakerBody.processSample(y);
    }

    PowerVoicing voicing;

private:
    static double tubeCurrent(double v) noexcept
    {
        const double x = 7.0 * v;
        const double on = (x > 30.0 ? x : std::log1p(std::exp(x))) / 7.0;
        const double i = std::pow(on, 1.5);
        return i / std::pow(1.0 + i * i * i * i, 0.25);   // the plate can only pull so much
    }
    double idleDraw() const noexcept { return 2.0 * tubeCurrent(voicing.bias); }

    double fs = 192000.0;
    OnePoleHP otLow1, otLow2;
    OnePoleLP otHigh, fbLow;
    juce::dsp::IIR::Filter<double> speakerLow, speakerBody, speakerMid, speakerHigh, presenceFb, depthFb;
    double feedback = 0.0, supply = 1.0, draw = 0.0, sagAttack = 0.0, sagRelease = 0.0;
};

// ---------------------------------------------------------------------------
// The whole amp, guitar in, speaker out.
class LeadAmp
{
public:
    // Digital full scale at the input is this many volts from the guitar.
    static constexpr double inputVolts = 2.0;

    LeadAmp()
    {
        // The four gain stages. V1A: input; then the PREAMP (gain) control; V1B; V2A: the
        // cold clipper; V2B: last stage, into the cathode follower.
        // Small cathode and coupling caps keep the low end out of the clipping stages: tight, not loose.
        StageCircuit v1a;   v1a.rCathode = 1.5e3;  v1a.cCathode = 0.47e-6; v1a.rStopper = 68e3;  v1a.cCoupling = 0.0;
        StageCircuit v1b;   v1b.rCathode = 1.5e3;  v1b.cCathode = 0.68e-6; v1b.rStopper = 68e3;  v1b.cCoupling = 2.2e-9;  v1b.rGridLeak = 1e6;
        StageCircuit v2a;   v2a.rCathode = 0.0;    v2a.cCathode = 0.0;     v2a.rCathodeBare = 10e3;
                            v2a.rStopper = 470e3;  v2a.cCoupling = 2.2e-9; v2a.rGridLeak = 470e3;
        StageCircuit v2b;   v2b.rCathode = 1.5e3;  v2b.cCathode = 0.47e-6; v2b.rStopper = 68e3;  v2b.cCoupling = 22e-9;  v2b.rGridLeak = 1e6;
        const StageCircuit circuits[] = { v1a, v1b, v2a, v2b };
        for (size_t k = 0; k < stages.size(); ++k)
            stages[k].setCircuit(circuits[k], sharedTable(circuits[k]));
        // Body: low-mid weight added after the distortion (power amp, transformer and a
        // closed-back cab), so it fills out the sound without loosening the chugs.
        power.voicing.speakerBodyGain = 1.7;   // +4.6 dB around 250 Hz
    }

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        for (auto& s : stages) s.prepare(fs);
        tone.prepare(fs);
        power.prepare(fs);
        millerA.set(fs, 6000.0);     // grid stoppers into each grid's Miller capacitance
        millerB.set(fs, 4500.0);
        millerC.set(fs, 3500.0);
        coldBleed.set(fs, 5000.0);   // the 470k / 470pF network after the cold clipper
        // Caps across the late stages' plate resistors shave treble as it's made: the
        // classic cure for fizz. (Plate load with the tube's own resistance, about 40k.)
        plateCapCold.set(fs, 1.0 / (juce::MathConstants<double>::twoPi * 40e3 * 1e-9));    // 1 nF: ~4 kHz
        plateCapLast.set(fs, 1.0 / (juce::MathConstants<double>::twoPi * 40e3 * 1.5e-9));  // 1.5 nF: ~2.7 kHz
        setKnobs(knobs);
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : stages) s.reset();
        tone.reset();
        power.reset();
        for (auto* f : { &millerA, &millerB, &millerC, &coldBleed, &plateCapCold, &plateCapLast }) f->reset();
        gainPot.reset();
        dcOut.reset();
    }

    struct Knobs { double gain = 0.6, bass = 0.5, mid = 0.5, treble = 0.5, presence = 0.5, depth = 0.5, master = 0.5; };

    // All 0..1. Doesn't allocate; call it when a knob moves.
    void setKnobs(const Knobs& k)
    {
        knobs = k;
        tone.setKnobs(k.treble, k.bass, k.mid);
        power.setKnobs(k.presence, k.depth);
        // PREAMP: a log pot between V1A and V1B, with a bright cap across its top half
        // that lets treble past as it's turned down (and does nothing flat out).
        // Its taper eases off past 6, so the top of the knob adds saturation more gently
        // (half the dB per turn): 10 lands about where 8 used to.
        const double g = juce::jlimit(0.0, 1.0, k.gain);
        const auto logPot = [](double x) { return (std::pow(10.0, 2.0 * x) - 1.0) / 99.0; };
        constexpr double knee = 0.6;
        gainAmount = g <= knee ? logPot(g)
                               : logPot(knee) * std::sqrt(logPot(g) / logPot(knee));
        // Wiper volts = lower / (lower + (upper || bright cap)):
        //   (lower + s lower upper C) / ((lower + upper) + s lower upper C).
        const double pot = 1e6, cap = 470e-12;
        const double lower = juce::jmax(1.0, gainAmount * pot), upper = juce::jmax(1.0, pot - lower);
        gainPot.setAnalog(fs, lower, lower * upper * cap, lower + upper, lower * upper * cap);
        const double m = juce::jlimit(0.0, 1.0, k.master);
        masterAmount = (std::pow(10.0, 2.0 * m) - 1.0) / 99.0;
        dcOut.set(fs, 8.0);
    }

    // What each stage put out last (volts), for tests: V1A, V1B, cold clipper, cathode follower.
    std::array<double, 4> taps {};

    double process(double guitar) noexcept
    {
        double v = taps[0] = stages[0].process(guitar * inputVolts);
        v = gainPot.process(v);                                              // PREAMP control, with its bright cap
        v = taps[1] = stages[1].process(millerA.process(v));
        v = taps[2] = plateCapCold.process(stages[2].process(millerB.process(v * interstage1)));   // divider into the cold clipper
        v = plateCapLast.process(stages[3].process(millerC.process(coldBleed.process(v) * interstage2)));   // divider into the last stage
        v = taps[3] = cathodeFollower(v);
        v = tone.process(v);
        v = power.process(v * masterAmount * 0.05);
        return dcOut.process(v);
    }

private:
    // The cathode follower driving the tone stack: unity gain until its grid
    // conducts on the way up or it cuts off on the way down.
    static double cathodeFollower(double v) noexcept
    {
        constexpr double up = 60.0, down = 150.0;
        return v > 0.0 ? up * std::tanh(v / up) : down * std::tanh(v / down);
    }

    double fs = 192000.0;
    Knobs knobs;
    std::array<TriodeStage, 4> stages;
    ToneStack tone;
    PowerAmp power;
    OnePoleLP millerA, millerB, millerC, coldBleed, plateCapCold, plateCapLast;
    FirstOrder gainPot;
    OnePoleHP dcOut;
    double gainAmount = 0.2, masterAmount = 0.2;
    double interstage1 = 0.5, interstage2 = 0.03;
};
// ---------------------------------------------------------------------------
// The clean amp: a boutique take on the black-panel circuit. Input stage, the
// treble / bass / mid tone stack, VOLUME (with a small bright cap), a recovery
// stage, a last stage into the phase inverter, then a pair of 6V6-style output
// tubes on a tube rectifier, so it sags and blooms when you dig in.
class CleanAmp
{
public:
    static constexpr double inputVolts = 2.0;   // digital full scale, in volts from the guitar

    CleanAmp()
    {
        // Lower supply than the lead amp, and big cathode caps: full lows, lots of headroom.
        StageCircuit v1;    v1.bPlus = 260.0; v1.rCathode = 1.5e3; v1.cCathode = 25e-6; v1.rStopper = 34e3;  v1.cCoupling = 0.0;
        StageCircuit v2;    v2.bPlus = 260.0; v2.rCathode = 1.5e3; v2.cCathode = 22e-6; v2.rStopper = 100e3; v2.cCoupling = 0.0;
        // Last stage: unbypassed cathode, so less gain and more headroom before the inverter.
        StageCircuit v3;    v3.bPlus = 260.0; v3.rCathode = 0.0;   v3.cCathode = 0.0;   v3.rCathodeBare = 1.5e3; v3.rStopper = 220e3;
                            v3.cCoupling = 47e-9; v3.rGridLeak = 1e6;
        const StageCircuit circuits[] = { v1, v2, v3 };
        for (size_t k = 0; k < stages.size(); ++k)
            stages[k].setCircuit(circuits[k], sharedTable(circuits[k]));

        // Black-panel tone stack: 250k treble and bass, a 25k middle (more mid range than
        // the usual fixed resistor), 100k slope, 250 pF / 100 nF / 47 nF.
        tone.parts = parts();

        // Output tubes and transformer: 6V6s with moderate feedback, a tube rectifier
        // (deeper, slower sag), a wider, sweeter top and a gentler speaker bark.
        auto& v = power.voicing;
        v.otLowHz = 45.0;        v.otHighHz = 12000.0;
        v.speakerLowHz = 100.0;  v.speakerLowQ = 1.0;  v.speakerLowGain = 1.25;
        v.speakerMidHz = 2000.0; v.speakerMidQ = 0.8;  v.speakerMidGain = 1.2;
        v.speakerHighHz = 3500.0; v.speakerHighGain = 1.2;
        v.presenceHz = 4000.0;   v.presenceDb = 10.0;
        v.depthHz = 100.0;       v.depthDb = 10.0;
        v.feedbackAmount = 1.5;  v.bias = 0.12;
        v.sagDepth = 0.18;       v.sagAttackSec = 0.008; v.sagReleaseSec = 0.150;
    }

    static ToneStackParts parts()
    {
        ToneStackParts p;
        p.r1 = 250e3; p.r2 = 250e3; p.r3 = 25e3; p.r4 = 100e3;
        p.c1 = 250e-12; p.c2 = 100e-9; p.c3 = 47e-9;
        return p;
    }

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        for (auto& s : stages) s.prepare(fs);
        tone.prepare(fs);
        power.prepare(fs);
        millerVolume.set(fs, 12000.0);   // the volume pot's resistance into V2's grid capacitance
        setKnobs(knobs);
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : stages) s.reset();
        tone.reset();
        power.reset();
        millerVolume.reset();
        volumePot.reset();
        dcOut.reset();
    }

    struct Knobs { double gain = 0.5, bass = 0.5, mid = 0.5, treble = 0.5, presence = 0.5, depth = 0.5, master = 0.5; };

    // All 0..1. Doesn't allocate; call it when a knob moves.
    void setKnobs(const Knobs& k)
    {
        knobs = k;
        tone.setKnobs(k.treble, k.bass, k.mid);
        power.setKnobs(k.presence, k.depth);
        // VOLUME: a 1M log pot after the tone stack, with a small bright cap across it.
        const double g = juce::jlimit(0.0, 1.0, k.gain);
        const double amount = (std::pow(10.0, 2.0 * g) - 1.0) / 99.0;
        const double pot = 1e6, cap = 47e-12;
        const double lower = juce::jmax(1.0, amount * pot), upper = juce::jmax(1.0, pot - lower);
        volumePot.setAnalog(fs, lower, lower * upper * cap, lower + upper, lower * upper * cap);
        const double m = juce::jlimit(0.0, 1.0, k.master);
        masterAmount = (std::pow(10.0, 2.0 * m) - 1.0) / 99.0;
        dcOut.set(fs, 8.0);
    }

    // What each stage put out last (volts), for tests: V1, V2, V3.
    std::array<double, 3> taps {};

    double process(double guitar) noexcept
    {
        double v = taps[0] = stages[0].process(guitar * inputVolts);
        v = tone.process(v);
        v = volumePot.process(v);
        v = taps[1] = stages[1].process(millerVolume.process(v));
        v = taps[2] = stages[2].process(v * mixLoss);    // through the mixing network
        v = power.process(v * masterAmount * powerScale);
        return dcOut.process(v);
    }

    // The 220k mixing resistor into a node the reverb recovery plate (about 38k) holds
    // down: only about an eighth gets through to the last stage.
    double mixLoss = 0.12, powerScale = 0.06;

private:
    double fs = 192000.0;
    Knobs knobs;
    std::array<TriodeStage, 3> stages;
    ToneStack tone;
    PowerAmp power;
    OnePoleLP millerVolume;
    FirstOrder volumePot;
    OnePoleHP dcOut;
    double masterAmount = 0.1;
};
} // namespace mage::dsp::tube
