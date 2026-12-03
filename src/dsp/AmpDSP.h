#pragma once
#include <JuceHeader.h>
#include <cmath>

// Small, real-time-safe building blocks for the MAGE signal chain.
// Everything here processes one mono sample at a time and never allocates
// after prepare() has been called.
namespace mage::dsp
{
using Coeffs = juce::dsp::IIR::Coefficients<float>;
using ArrayCoeffs = juce::dsp::IIR::ArrayCoefficients<float>;

inline float dbToGain(float db) noexcept { return std::pow(10.0f, db * 0.05f); }

// Biquad whose coefficients can be replaced from the audio thread without
// heap allocation (same-size assignment into the existing coefficient array).
class Biquad
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        filter.coefficients = new Coeffs(1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
        filter.reset();
    }
    void reset() { filter.reset(); }

    template <size_t N>
    void set(const std::array<float, N>& c) { *filter.coefficients = c; }

    void setLowPass(float hz, float q = 0.7071f)  { set(ArrayCoeffs::makeLowPass(sampleRate, clampHz(hz), q)); }
    void setHighPass(float hz, float q = 0.7071f) { set(ArrayCoeffs::makeHighPass(sampleRate, clampHz(hz), q)); }
    void setPeak(float hz, float q, float db)     { set(ArrayCoeffs::makePeakFilter(sampleRate, clampHz(hz), q, dbToGain(db))); }
    void setLowShelf(float hz, float q, float db) { set(ArrayCoeffs::makeLowShelf(sampleRate, clampHz(hz), q, dbToGain(db))); }
    void setHighShelf(float hz, float q, float db){ set(ArrayCoeffs::makeHighShelf(sampleRate, clampHz(hz), q, dbToGain(db))); }

    float process(float x) noexcept { return filter.processSample(x); }

private:
    float clampHz(float hz) const noexcept
    {
        return juce::jlimit(10.0f, static_cast<float>(sampleRate * 0.45), hz);
    }
    double sampleRate = 44100.0;
    juce::dsp::IIR::Filter<float> filter;
};

// One-pole low-pass, used for envelope smoothing and gentle tone controls.
class OnePole
{
public:
    void setCutoff(double sampleRate, float hz) noexcept
    {
        a = std::exp(-juce::MathConstants<float>::twoPi * hz / static_cast<float>(sampleRate));
    }
    float process(float x) noexcept { z = x + a * (z - x); return z; }
    void reset() noexcept { z = 0.0f; }
private:
    float a = 0.0f, z = 0.0f;
};

// DC blocker (leaky differentiator).
class DCBlocker
{
public:
    void prepare(double sampleRate) noexcept { r = 1.0f - (juce::MathConstants<float>::twoPi * 12.0f / (float)sampleRate); reset(); }
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process(float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
private:
    float r = 0.999f, x1 = 0.0f, y1 = 0.0f;
};

// Asymmetric tube-style soft clipper. Bias shifts the operating point so the
// positive and negative halves clip differently, adding even harmonics.
inline float tubeClip(float x, float bias) noexcept
{
    return std::tanh(x + bias) - std::tanh(bias);
}

// ---------------------------------------------------------------------------
// Noise gate with hysteresis and hold. The detector always listens to the
// raw guitar input so the gate tracks your picking, not the distorted tail;
// the resulting gain can be applied before or after the amp.
class NoiseGate
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        envAttack  = std::exp(-1.0f / (float)(sampleRate * 0.0005));
        envRelease = std::exp(-1.0f / (float)(sampleRate * 0.030));
        gainAttack = std::exp(-1.0f / (float)(sampleRate * 0.0008));
        reset();
    }
    void reset() { env = 0.0f; gain = 0.0f; holdCounter = 0; open = false; }

    void setParameters(float thresholdDb, float releaseMs) noexcept
    {
        openThreshold  = dbToGain(thresholdDb);
        closeThreshold = dbToGain(thresholdDb - 6.0f);
        gainRelease = std::exp(-1.0f / (float)(sampleRate * juce::jmax(1.0f, releaseMs) * 0.001));
        holdSamples = (int)(sampleRate * 0.025);
    }

    // Returns the gate gain (0..1) for this detector sample.
    float process(float key) noexcept
    {
        const float mag = std::abs(key);
        const float coeff = mag > env ? envAttack : envRelease;
        env = mag + coeff * (env - mag);

        if (env >= openThreshold)       { open = true; holdCounter = holdSamples; }
        else if (env < closeThreshold)  { if (holdCounter > 0) --holdCounter; else open = false; }

        const float target = open ? 1.0f : 0.0f;
        const float g = target > gain ? gainAttack : gainRelease;
        gain = target + g * (gain - target);
        return gain;
    }
    bool isOpen() const noexcept { return open; }

private:
    double sampleRate = 44100.0;
    float env = 0.0f, gain = 0.0f;
    float envAttack = 0.0f, envRelease = 0.0f, gainAttack = 0.0f, gainRelease = 0.0f;
    float openThreshold = 0.001f, closeThreshold = 0.0005f;
    int holdSamples = 0, holdCounter = 0;
    bool open = false;
};

// ---------------------------------------------------------------------------
// Octave-up pedal: full-wave rectifier with DC removed, then a tone filter.
class OctavePedal
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        dc.prepare(sampleRate);
        reset();
    }
    void reset() { dc.reset(); tone.reset(); }

    void setTone(float knob0to10) noexcept
    {
        tone.setCutoff(sampleRate, 350.0f * std::pow(2.0f, knob0to10 * 0.45f)); // ~350 Hz .. ~7.6 kHz
    }

    float process(float x) noexcept { return tone.process(dc.process(std::abs(x) * 1.6f)); }

private:
    double sampleRate = 44100.0;
    OnePole tone;
    DCBlocker dc;
};

// ---------------------------------------------------------------------------
// Overdrive pedal in the spirit of classic mid-hump drives: only the
// high-passed part of the signal is clipped and summed back with the dry
// signal, which tightens the low end in front of a high-gain amp.
class DrivePedal
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        clipHP.prepare(sampleRate);
        clipHP.setHighPass(650.0f, 0.6f);
        toneLP.prepare(sampleRate);
        setTone(5.0f);
    }
    void reset() { clipHP.reset(); toneLP.reset(); }

    void setTone(float knob0to10) { toneLP.setLowPass(700.0f * std::pow(2.0f, knob0to10 * 0.32f), 0.6f); }

    float process(float x, float drive, float level, bool boost) noexcept
    {
        const float pre = boost ? 2.0f : 1.0f;
        const float hp = clipHP.process(x * pre);
        const float gainAmt = 1.0f + drive * drive * 2.2f;          // 1x .. ~221x on the HP band
        const float clipped = std::tanh(hp * gainAmt) * 0.55f;
        const float y = x * pre * 0.9f + clipped;
        return toneLP.process(y) * level;
    }

private:
    double sampleRate = 44100.0;
    Biquad clipHP, toneLP;
};

// ---------------------------------------------------------------------------
// Three-stage high-gain preamp with interstage filtering. Runs oversampled.
class Preamp
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        for (auto* b : filters())
            b->prepare(sampleRate);
        // Tight voicing, matched against a reference metal rhythm tone: lows are cut
        // before the first clipping stage (like a boost pedal in front of a high-gain
        // head) so palm mutes stay punchy; later stages pass more of the lows so the
        // riff keeps its weight. The power amp adds the low-end thump back after all the clipping.
        inputHP.setHighPass(35.0f);
        tightPre.setHighPass(160.0f, 0.6f);
        midPush.setPeak(500.0f, 0.8f, 3.5f);
        brightPeak.setPeak(2800.0f, 0.6f, 2.0f);
        tightHP.setHighPass(100.0f, 0.5f);
        smooth1.setLowPass(9000.0f, 0.6f);
        stage2HP.setHighPass(90.0f, 0.6f);
        smooth2.setLowPass(6500.0f, 0.6f);
        stage3HP.setHighPass(60.0f, 0.6f);
        smooth3.setLowPass(6000.0f, 0.6f);         // tames fizz
        dc.prepare(sampleRate);
    }
    void reset()
    {
        for (auto* b : filters())
            b->reset();
        dc.reset();
    }

    // g1/g2/g3 are linear stage gains (smoothed by the caller).
    float process(float x, float g1, float g2, float g3) noexcept
    {
        x = inputHP.process(x);
        x = tightPre.process(x);
        x = midPush.process(x);
        x = brightPeak.process(x);
        x = tubeClip(x * g1, 0.08f);
        x = tightHP.process(x);
        x = smooth1.process(x);
        x = tubeClip(x * g2, -0.06f);
        x = stage2HP.process(x);
        x = smooth2.process(x);
        x = tubeClip(x * g3, 0.04f);
        x = stage3HP.process(x);
        x = smooth3.process(x);
        x = tubeClip(x * 1.8f, 0.04f) * 0.8f;
        return dc.process(x);
    }

private:
    std::array<Biquad*, 10> filters() noexcept
    {
        return { &inputHP, &tightPre, &midPush, &brightPeak, &tightHP, &smooth1, &stage2HP, &smooth2, &stage3HP, &smooth3 };
    }
    double sampleRate = 44100.0;
    Biquad inputHP, tightPre, midPush, brightPeak, tightHP, smooth1, stage2HP, smooth2, stage3HP, smooth3;
    DCBlocker dc;
};

// ---------------------------------------------------------------------------
// Fae clean channel: one gentle stage with lots of headroom, a glassy bright
// lift and its own scooped, chimey tone stack. Gain adds warmth and, near the
// top, soft breakup rather than saturation. Runs oversampled.
class CleanPreamp
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        for (auto* b : { &inputHP, &bright, &smooth, &stageHP, &bass, &mid, &treble, &sparkle })
            b->prepare(sampleRate);
        inputHP.setHighPass(30.0f);
        bright.setHighShelf(3200.0f, 0.7f, 3.5f);   // glassy top
        smooth.setLowPass(13000.0f, 0.6f);
        stageHP.setHighPass(45.0f);
        sparkle.setPeak(4800.0f, 0.9f, 2.5f);
        setTone(5.0f, 5.0f, 5.0f);
        dc.prepare(sampleRate);
    }
    void reset()
    {
        for (auto* b : { &inputHP, &bright, &smooth, &stageHP, &bass, &mid, &treble, &sparkle })
            b->reset();
        dc.reset();
    }
    // 0..10 knobs. The middle sits in a gentle scoop at noon, like classic clean amps.
    void setTone(float bassKnob, float midKnob, float trebleKnob)
    {
        bass.setLowShelf(130.0f, 0.7f, (bassKnob - 5.0f) * 2.2f);
        mid.setPeak(480.0f, 0.75f, -3.0f + (midKnob - 5.0f) * 1.8f);
        treble.setHighShelf(2400.0f, 0.7f, (trebleKnob - 5.0f) * 2.2f);
    }
    float process(float x, float g1) noexcept
    {
        x = inputHP.process(x);
        x = bright.process(x);
        x = tubeClip(x * g1, 0.12f);   // nearly linear until pushed
        x = smooth.process(x);
        x = stageHP.process(x);
        x = bass.process(x);
        x = mid.process(x);
        x = treble.process(x);
        x = sparkle.process(x);
        return dc.process(x);
    }

private:
    double sampleRate = 44100.0;
    Biquad inputHP, bright, smooth, stageHP, bass, mid, treble, sparkle;
    DCBlocker dc;
};

// ---------------------------------------------------------------------------
// Power-of-two circular buffer used by the pitch shifter, shimmer and freeze.
class RingBuffer
{
public:
    void prepare(int minLength)
    {
        int size = 1;
        while (size < minLength + 4)
            size <<= 1;
        data.assign(static_cast<size_t>(size), 0.0f);
        mask = size - 1;
        writePos = 0;
    }
    void reset() { std::fill(data.begin(), data.end(), 0.0f); writePos = 0; }
    void push(float x) noexcept { data[static_cast<size_t>(writePos)] = x; writePos = (writePos + 1) & mask; }
    // Sample written `delay` samples ago (1 = most recent), linearly interpolated.
    float read(float delay) const noexcept
    {
        const float pos = static_cast<float>(writePos) - delay;
        const float fl = std::floor(pos);
        const int i0 = static_cast<int>(fl);
        const float frac = pos - fl;
        const float a = data[static_cast<size_t>(i0 & mask)];
        const float b = data[static_cast<size_t>((i0 + 1) & mask)];
        return a + (b - a) * frac;
    }
    float readInt(int delay) const noexcept { return data[static_cast<size_t>((writePos - delay) & mask)]; }
    float at(int absoluteIndex) const noexcept { return data[static_cast<size_t>(absoluteIndex & mask)]; }
    int position() const noexcept { return writePos; }
    int capacity() const noexcept { return mask + 1; }

private:
    std::vector<float> data { 0.0f };
    int mask = 0, writePos = 0;
};

// ---------------------------------------------------------------------------
// Two-tap delay-line pitch shifter: two read heads sweep across a short
// window at the pitch ratio, crossfaded with complementary sin^2 windows.
class PitchShifter
{
public:
    void prepare(double sampleRate, float windowMs)
    {
        window = static_cast<float>(sampleRate * windowMs * 0.001);
        buffer.prepare(static_cast<int>(window) + 8);
        phase = 0.0f;
    }
    void reset() { buffer.reset(); phase = 0.0f; }
    void setRatio(float ratio) noexcept { increment = (ratio - 1.0f) / window; }

    float process(float x) noexcept
    {
        buffer.push(x);
        phase += increment;
        phase -= std::floor(phase);
        float pb = phase + 0.5f;
        pb -= std::floor(pb);
        const float da = 1.0f + window * (1.0f - phase);
        const float db = 1.0f + window * (1.0f - pb);
        const float wa = std::sin(juce::MathConstants<float>::pi * phase);
        const float wb = std::sin(juce::MathConstants<float>::pi * pb);
        return buffer.read(da) * wa * wa + buffer.read(db) * wb * wb;
    }

private:
    RingBuffer buffer;
    float window = 2048.0f, phase = 0.0f, increment = 0.0f;
};

// ---------------------------------------------------------------------------
// Transpose: low-latency pitch shift for the guitar input (+/-12 semitones).
// One read head runs through a short delay line at the pitch ratio. When it
// drifts out of its window it jumps by whole waveform cycles (the jump length
// is picked by correlation, so the splice lands on a matching cycle) and the
// old and new heads are crossfaded briefly. The window shrinks to fit the note
// being played, so higher notes get less delay; it opens back up as soon as a
// splice can't find a good match (a lower note arrived). Splicing on matching
// cycles is what keeps single notes and riffs clean at ~10-20 ms of delay; big
// chords warble a little, as with any low-latency shifter.
class Transposer
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        fadeLength = juce::jmax(16, juce::roundToInt(sampleRate * 0.006));
        corrLength = juce::jmax(16, juce::roundToInt(sampleRate * 0.004));
        minJump = juce::jmax(8, juce::roundToInt(sampleRate * 0.004));
        maxJump = juce::jmax(minJump * 2 + 8, juce::roundToInt(sampleRate * 0.017));
        glide = static_cast<float>(std::exp(-1.0 / (sampleRate * 0.02)));
        buffer.prepare(static_cast<int>(sampleRate * 0.08) + maxJump);
        coarse.assign(static_cast<size_t>(maxJump / 2 + 2), 0.0f);
        reset();
    }

    void reset()
    {
        buffer.reset();
        ratio = targetRatio;
        engage();
    }

    void setSemitones(float semitones) noexcept { targetRatio = std::pow(2.0f, semitones / 12.0f); }

    // Restart the read head mid-window (call before resuming after feed()).
    void engage() noexcept
    {
        window = maxJump;
        delay = static_cast<float>(minDelay() + window / 2);
        fadeLeft = 0;
    }

    // While transpose is off, keep the delay line filled so switching on is seamless.
    void feed(float x) noexcept { buffer.push(x); }

    float currentDelay() const noexcept { return delay; }

    float process(float x) noexcept
    {
        buffer.push(x);
        ratio = targetRatio + (ratio - targetRatio) * glide;
        const float drift = 1.0f - ratio;   // > 0: shifting down, the delay grows
        delay += drift;

        float y = buffer.read(delay);
        if (fadeLeft > 0)
        {
            oldDelay += drift;
            const float t = static_cast<float>(fadeLeft) / static_cast<float>(fadeLength);   // 1 -> 0
            const float w = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::pi * t);
            y += (buffer.read(oldDelay) - y) * w;
            --fadeLeft;
            return y;
        }

        const int lo = minDelay();
        if (delay > static_cast<float>(lo + window))
            splice(-1, lo);
        else if (delay < static_cast<float>(lo))
            splice(1, lo);
        return y;
    }

private:
    // Keep the head far enough from "now" for the correlation window and, when
    // shifting up, for the head to keep closing in during a crossfade.
    int minDelay() const noexcept
    {
        return corrLength + 4 + static_cast<int>(static_cast<float>(fadeLength) * juce::jmax(0.0f, targetRatio - 1.0f));
    }

    // dir -1: jump towards "now" (shifting down); +1: jump back in time (shifting up).
    void splice(int dir, int lo) noexcept
    {
        const int base = static_cast<int>(delay);
        // Shifting up, the head closes in by (ratio - 1) per sample, so a jump has to
        // outlast its own crossfade or the shifter would be crossfading all the time.
        const int shortest = dir < 0 ? minJump
                                     : juce::jmax(minJump, juce::roundToInt(fadeLength * 1.5f * juce::jmax(0.0f, targetRatio - 1.0f)));
        // Land inside [lo, lo + maxJump].
        const int longest = juce::jmin(maxJump, dir < 0 ? base - lo : lo + maxJump - base);
        int best = juce::jlimit(shortest, juce::jmax(shortest, longest), (shortest + longest) / 2);
        double match = 0.0;
        int period = best;

        double energyA = 0.0;
        for (int k = 0; k < corrLength; k += 2)
        {
            const float a = buffer.readInt(base - k);
            energyA += static_cast<double>(a) * a;
        }
        if (energyA > 1.0e-9 && longest > shortest)
        {
            auto correlation = [&](int L)
            {
                const int b0 = base + dir * L;
                double cross = 0.0, energyB = 0.0;
                for (int k = 0; k < corrLength; k += 2)
                {
                    const float a = buffer.readInt(base - k);
                    const float b = buffer.readInt(b0 - k);
                    cross += static_cast<double>(a) * b;
                    energyB += static_cast<double>(b) * b;
                }
                return cross / std::sqrt(energyA * energyB + 1.0e-12);
            };
            // Shifting down, prefer longer jumps (fewer splices); shifting up, prefer
            // shorter ones (lower delay). Coarse search on every other lag, then refine.
            const double bias = dir < 0 ? 0.02 : -0.02;
            auto score = [&](int L) { return correlation(L) + bias * L / maxJump; };
            double bestScore = -1.0e9, bestCorr = -1.0;
            for (int L = shortest, n = 0; L <= longest; L += 2, ++n)
            {
                const double c = correlation(L);
                coarse[static_cast<size_t>(n)] = static_cast<float>(c);
                bestCorr = juce::jmax(bestCorr, c);
                const double s = c + bias * L / maxJump;
                if (s > bestScore) { bestScore = s; best = L; }
            }
            // The note's period: the shortest lag that matches about as well as the best one.
            period = best;
            for (int L = shortest, n = 0; L <= longest; L += 2, ++n)
                if (coarse[static_cast<size_t>(n)] >= juce::jmax(0.8, bestCorr * 0.95)) { period = L; break; }
            for (int L = juce::jmax(shortest, best - 1); L <= juce::jmin(longest, best + 1); ++L)
            {
                const double s = score(L);
                if (s > bestScore) { bestScore = s; best = L; }
            }
            match = correlation(best);
        }

        // A clean match means `best` is (a multiple of) the note's period: size the
        // window to it. A poor match usually means a lower note: open the window up.
        window = match > 0.8 ? juce::jlimit(minJump * 2, maxJump, juce::roundToInt(period * 1.25f)) : maxJump;

        oldDelay = delay;
        delay += static_cast<float>(dir * best);
        fadeLeft = fadeLength;
    }

    RingBuffer buffer;
    std::vector<float> coarse;   // correlation per coarse lag, reused by every splice
    double sampleRate = 44100.0;
    int fadeLength = 288, corrLength = 288, minJump = 192, maxJump = 816, window = 816, fadeLeft = 0;
    float ratio = 1.0f, targetRatio = 1.0f, glide = 0.999f, delay = 600.0f, oldDelay = 600.0f;
};

// ---------------------------------------------------------------------------
// Shimmer: an 8-line feedback-delay-network reverb with a pitch shifter in its
// feedback path, so every pass round the tank climbs an octave (or a fifth)
// and the tail blooms into a choir-like halo. Mono in, stereo out.
class ShimmerReverb
{
public:
    static constexpr int numLines = 8;

    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        const float scale = static_cast<float>(sampleRate / 44100.0);
        static constexpr int base[numLines] = { 1031, 1327, 1523, 1801, 2063, 2381, 2647, 2903 };
        for (int i = 0; i < numLines; ++i)
        {
            lengths[i] = juce::jmax(16, static_cast<int>(static_cast<float>(base[i]) * scale));
            lines[i].prepare(lengths[i] + 2);
        }
        static constexpr int ap[2] = { 142, 379 };
        for (int i = 0; i < 2; ++i)
        {
            apLen[i] = juce::jmax(4, static_cast<int>(static_cast<float>(ap[i]) * scale));
            allpass[i].prepare(apLen[i] + 2);
        }
        shifter.prepare(sampleRate, 70.0f);
        shifterHP.prepare(sampleRate);
        shifterHP.setHighPass(280.0f, 0.6f);
        setParameters(0.6f, 0.5f, 0.6f, false);
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& a : allpass) a.reset();
        for (auto& d : damp) d.reset();
        shifter.reset();
        shifterHP.reset();
        shiftFeedback = 0.0f;
    }

    // All 0..1. `fifth` shifts up a perfect fifth instead of an octave.
    void setParameters(float decay, float shimmer, float tone, bool fifth) noexcept
    {
        const float d = juce::jlimit(0.0f, 1.0f, decay);
        feedback = 0.68f + 0.28f * d;
        // Fixed octave-loop gain: keeps the shimmer cascade decaying at every setting.
        loopGain = 3.4f;
        amount = 0.6f * juce::jlimit(0.0f, 1.0f, shimmer);
        const float cutoff = 1500.0f * std::pow(2.0f, juce::jlimit(0.0f, 1.0f, tone) * 3.1f);
        for (auto& lp : damp) lp.setCutoff(sampleRate, cutoff);
        shifter.setRatio(fifth ? 1.4983f : 2.0f);
    }

    void process(float in, float& outL, float& outR) noexcept
    {
        // The pitch-shifted tail is fed back into the tank input, so each pass
        // round the outer loop climbs another octave (or fifth).
        float x = in + shiftFeedback;
        for (int i = 0; i < 2; ++i)   // input diffusion
        {
            const float delayed = allpass[i].readInt(apLen[i]);
            const float v = x + 0.6f * delayed;
            allpass[i].push(v);
            x = delayed - 0.6f * v;
        }

        float outs[numLines];
        float sum = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            outs[i] = lines[i].readInt(lengths[i]);
            sum += outs[i];
        }
        const float house = sum * (2.0f / numLines);
        for (int i = 0; i < numLines; ++i)
        {
            float v = outs[i] - house;                    // Householder mixing
            v = std::tanh(damp[i].process(v) * feedback); // damping + safety limiter
            lines[i].push(std::tanh(v + x * 0.35f));
        }
        const float l = (outs[0] - outs[2] + outs[4] - outs[6]) * 0.5f;
        const float r = (outs[1] - outs[3] + outs[5] - outs[7]) * 0.5f;
        // The tank's output is ~-20 dB below its input, so the octave loop needs
        // make-up gain to bloom; damping and the limiter keep it from running away.
        shiftFeedback = shifter.process(shifterHP.process((l + r) * 0.5f)) * amount * loopGain;
        outL = l * 2.2f;
        outR = r * 2.2f;
    }

private:
    double sampleRate = 44100.0;
    RingBuffer lines[numLines], allpass[2];
    int lengths[numLines] {}, apLen[2] {};
    OnePole damp[numLines];
    PitchShifter shifter;
    Biquad shifterHP;
    float feedback = 0.8f, amount = 0.4f, shiftFeedback = 0.0f, loopGain = 5.0f;
};

// ---------------------------------------------------------------------------
// Fixed speaker-cabinet voicing used when no impulse response is loaded:
// low resonance bump, a slight low-mid scoop, upper-mid "cone" peak and a
// steep top-end roll-off.
class CabSim
{
public:
    void prepare(double sampleRate)
    {
        for (auto* b : { &resonance, &scoop, &cone, &rolloff1, &rolloff2 })
            b->prepare(sampleRate);
        resonance.setPeak(110.0f, 0.8f, 2.5f);   // broad: weight without a boomy, ringing bump
        scoop.setPeak(420.0f, 0.9f, -3.5f);
        cone.setPeak(2300.0f, 1.4f, 3.0f);
        rolloff1.setLowPass(5600.0f, 0.65f);
        rolloff2.setLowPass(5600.0f, 0.9f);
    }
    void reset() { for (auto* b : { &resonance, &scoop, &cone, &rolloff1, &rolloff2 }) b->reset(); }
    float process(float x) noexcept
    {
        return rolloff2.process(rolloff1.process(cone.process(scoop.process(resonance.process(x)))));
    }
private:
    Biquad resonance, scoop, cone, rolloff1, rolloff2;
};
// ---------------------------------------------------------------------------
// Compressor for the front of the chain. Feed-forward, soft knee, with partial
// automatic make-up so SUSTAIN mostly changes feel rather than loudness.
class Compressor
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        attack = std::exp(-1.0f / (0.006f * (float)sampleRate));
        release = std::exp(-1.0f / (0.14f * (float)sampleRate));
        reset();
    }
    void reset() noexcept { env = 0.0f; }

    // sustain and level are 0..10 knobs.
    void setParameters(float sustain, float level, bool parallelMix) noexcept
    {
        threshold = -10.0f - sustain * 3.2f;
        slope = 1.0f / (3.0f + sustain * 0.5f) - 1.0f;
        const float makeup = -threshold * -slope * 0.42f;
        outGain = dbToGain(makeup + (level - 5.0f) * 2.4f);
        parallel = parallelMix;
    }

    float process(float x) noexcept
    {
        const float a = std::abs(x);
        env = a + (a > env ? attack : release) * (env - a);
        const float over = 20.0f * std::log10(env + 1.0e-9f) - threshold;
        constexpr float knee = 6.0f;
        float gr = 0.0f;
        if (over >= knee * 0.5f)
            gr = slope * over;
        else if (over > -knee * 0.5f)
            gr = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
        lastReduction = -gr;
        const float y = x * dbToGain(gr);
        return (parallel ? 0.5f * (x + y) : y) * outGain;
    }
    float getGainReductionDb() const noexcept { return lastReduction; }

private:
    double sampleRate = 44100.0;
    float attack = 0.0f, release = 0.0f, env = 0.0f;
    float threshold = -26.0f, slope = -0.75f, outGain = 1.0f, lastReduction = 0.0f;
    bool parallel = false;
};

// ---------------------------------------------------------------------------
// Swept all-pass phaser (4 or 8 stages) with feedback. Stereo: the right
// channel's sweep runs a quarter cycle ahead.
class Phaser
{
public:
    void prepare(double newSampleRate) { sampleRate = newSampleRate; reset(); }
    void reset() noexcept
    {
        for (auto& c : chans) { std::fill(std::begin(c.z), std::end(c.z), 0.0f); c.fb = 0.0f; }
        phase = 0.0f;
    }
    void setParameters(float rateHz, float newDepth, float newFeedback, float newMix, bool eightStages) noexcept
    {
        increment = rateHz / (float)sampleRate;
        depth = newDepth; feedback = newFeedback; mix = newMix;
        stages = eightStages ? 8 : 4;
    }
    void process(float& l, float* r) noexcept
    {
        phase += increment;
        if (phase >= 1.0f) phase -= 1.0f;
        l = processChannel(chans[0], l, phase);
        if (r != nullptr)
            *r = processChannel(chans[1], *r, phase + 0.25f);
    }

private:
    struct Channel { float z[8] {}; float fb = 0.0f; };
    float processChannel(Channel& c, float in, float ph) noexcept
    {
        const float lfo = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * ph);
        const float hz = 160.0f * std::exp2(lfo * depth * 5.2f);
        const float t = std::tan(juce::MathConstants<float>::pi * juce::jmin(hz, (float)sampleRate * 0.45f) / (float)sampleRate);
        const float a = (t - 1.0f) / (t + 1.0f);
        float x = in + std::tanh(c.fb * feedback);
        for (int s = 0; s < stages; ++s)
        {
            const float y = a * x + c.z[s];
            c.z[s] = x - a * y;
            x = y;
        }
        c.fb = x;
        return in * (1.0f - mix) + x * mix;
    }
    double sampleRate = 44100.0;
    Channel chans[2];
    float phase = 0.0f, increment = 0.0f, depth = 0.7f, feedback = 0.4f, mix = 0.5f;
    int stages = 4;
};

// ---------------------------------------------------------------------------
// Modulated-delay chorus, or pure pitch vibrato. The chorus spreads the right
// channel's sweep a quarter cycle apart; vibrato keeps both in step.
class ChorusVibrato
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        for (auto& b : buffers) b.prepare((int)(sampleRate * 0.04));
        reset();
    }
    void reset()
    {
        for (auto& b : buffers) b.reset();
        for (auto& t : toneLP) t.reset();
        phase = 0.0f;
    }
    void setParameters(float rateHz, float newDepth, float tone, float newMix, bool vibratoMode) noexcept
    {
        increment = rateHz / (float)sampleRate;
        depth = newDepth; mix = newMix; vibrato = vibratoMode;
        const float cutoff = 2000.0f * std::exp2(tone * 2.8f);
        for (auto& t : toneLP) t.setCutoff(sampleRate, cutoff);
    }
    void process(float& l, float* r) noexcept
    {
        phase += increment;
        if (phase >= 1.0f) phase -= 1.0f;
        l = processChannel(0, l, phase);
        if (r != nullptr)
            *r = processChannel(1, *r, vibrato ? phase : phase + 0.25f);
    }

private:
    float processChannel(int ch, float in, float ph) noexcept
    {
        const float ms = (float)sampleRate * 0.001f;
        const float base = (vibrato ? 6.0f : 14.0f) * ms;
        const float swing = depth * (vibrato ? 4.5f : 7.0f) * ms;
        const float d = base + swing * std::sin(juce::MathConstants<float>::twoPi * ph);
        buffers[ch].push(in);
        const float wet = toneLP[ch].process(buffers[ch].read(juce::jmax(1.0f, d)));
        if (vibrato)
            return in * (1.0f - mix) + wet * mix;
        return (in + wet * mix * 0.9f) / (1.0f + 0.35f * mix);
    }
    double sampleRate = 44100.0;
    RingBuffer buffers[2];
    OnePole toneLP[2];
    float phase = 0.0f, increment = 0.0f, depth = 0.5f, mix = 0.5f;
    bool vibrato = false;
};
} // namespace mage::dsp
