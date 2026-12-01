#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "AmpDSP.h"

// The Cab Room: up to three cabinet slots (A, B, C) blended into a stereo pair.
// Each slot is either an impulse response or MAGE's built-in cab voicing, heard
// through a modelled mic position, with its own level, pan, fine delay and polarity.
namespace mage::cab
{
constexpr int numSlots = 3;

// Parameter IDs: cabAOn, cabALevel, cabAPan, cabADelay, cabAInvert, cabAMicX, cabAMicDist (and B, C).
inline juce::String paramID(int slot, const char* name)
{
    return "cab" + juce::String::charToString((juce::juce_wchar)('A' + slot)) + name;
}
inline const juce::String& paramPrefix() { static const juce::String p { "cab" }; return p; }

// Mic position: x runs from the dust cap (0) to the edge of the cone (1); distance
// from touching the grille (0) to a foot back (1). The tone model is flat at the
// reference spot, so a slot left there sounds exactly like its IR or the built-in cab.
constexpr float refMicX = 0.35f, refMicDist = 0.1f;
constexpr float maxUserDelayMs = 2.0f;
inline float micInches(float dist) { return 0.25f + 11.75f * juce::jlimit(0.0f, 1.0f, dist); }
inline juce::String micPlaceName(float x)
{
    return x < 0.15f ? "Cap" : x < 0.45f ? "Cap edge" : x < 0.75f ? "Cone" : "Cone edge";
}

// Short fractional delay (4-point Lagrange; exact at whole-sample delays).
class FracDelay
{
public:
    void prepare(int maxDelaySamples)
    {
        int size = 8;
        while (size < maxDelaySamples + 8) size <<= 1;
        buffer.assign((size_t)size, 0.0f);
        mask = size - 1;
        write = 0;
    }
    void reset() { std::fill(buffer.begin(), buffer.end(), 0.0f); }
    void push(float x) noexcept { buffer[(size_t)write] = x; write = (write + 1) & mask; }
    // Delay in samples behind the newest pushed sample (0 = that sample).
    float read(float d) const noexcept
    {
        d = juce::jlimit(0.0f, (float)(mask - 4), d);
        const int i = (int)d;
        const float f = d - (float)i;
        if (f < 1.0e-6f) return at(i);
        if (i == 0) return at(0) + (at(1) - at(0)) * f;
        const float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
        return -f * (f - 1.0f) * (f - 2.0f) / 6.0f * xm1
             + (f + 1.0f) * (f - 1.0f) * (f - 2.0f) * 0.5f * x0
             - (f + 1.0f) * f * (f - 2.0f) * 0.5f * x1
             + (f + 1.0f) * f * (f - 1.0f) / 6.0f * x2;
    }
private:
    float at(int k) const noexcept { return buffer[(size_t)((write - 1 - k) & mask)]; }
    std::vector<float> buffer;
    int mask = 0, write = 0;
};

// A tone model of moving one mic in front of a speaker, relative to the reference spot:
//  - towards the cap: brighter and more present; towards the cone edge: darker, fuller low mids
//  - closer: proximity-effect bass; further: less bass, softer top, a floor reflection,
//    and the extra time of flight (so blended mics at different distances interact
//    like real ones).
// It's an approximation, not a capture: real positions need IRs recorded there.
class MicModel
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        for (auto* b : { &proximity, &lowMid, &presenceBand, &air })
            b->prepare(sampleRate);
        const auto ms = [this](float v) { return (int)std::ceil(v * 0.001 * sampleRate); };
        flight.prepare(ms(1.2f));
        reflection.prepare(ms(6.0f));
        reflectionTone.setCutoff(sampleRate, 3200.0f);
        setPosition(refMicX, refMicDist, true);
        reset();
    }
    void reset()
    {
        for (auto* b : { &proximity, &lowMid, &presenceBand, &air })
            b->reset();
        flight.reset();
        reflection.reset();
        reflectionTone.reset();
        flightSamples = targetFlight;
    }

    // Call once per block (cheap when nothing moved).
    void setPosition(float x, float dist, bool force = false)
    {
        if (!force && juce::exactlyEqual(x, lastX) && juce::exactlyEqual(dist, lastDist))
            return;
        lastX = x; lastDist = dist;
        const float dx = x - refMicX;
        const float inches = micInches(dist), refInches = micInches(refMicDist);
        const float far = juce::jmax(0.0f, dist - refMicDist);

        proximity.setLowShelf(160.0f, 0.7f, 1.5f * std::log2(refInches / inches));
        lowMid.setPeak(350.0f, 0.9f, 3.0f * dx);
        presenceBand.setPeak(4200.0f, 0.8f, -10.0f * dx);
        air.setHighShelf(7000.0f, 0.7f, -6.0f * dx - 5.0f * far);

        // Sound travels about 13,500 inches a second. Closer than the reference adds nothing.
        targetFlight = juce::jmax(0.0f, (inches - refInches) / 13504.0f * (float)sampleRate);
        const float roomAmount = juce::jmax(0.0f, dist - 0.2f);
        reflectionGain = 0.28f * std::pow(roomAmount, 1.3f);
        reflectionSamples = (float)((0.0022 + 0.0025 * dist) * sampleRate);
    }

    float process(float x) noexcept
    {
        float y = air.process(presenceBand.process(lowMid.process(proximity.process(x))));
        flightSamples += 0.002f * (targetFlight - flightSamples);
        flight.push(y);
        y = flight.read(flightSamples);
        if (reflectionGain > 0.0f || reflectionLive > 1.0e-5f)
        {
            reflectionLive += 0.002f * (reflectionGain - reflectionLive);
            reflection.push(y);
            y += reflectionLive * reflectionTone.process(reflection.read(reflectionSamples));
        }
        return y;
    }

private:
    double sampleRate = 48000.0;
    mage::dsp::Biquad proximity, lowMid, presenceBand, air;
    FracDelay flight, reflection;
    mage::dsp::OnePole reflectionTone;
    float lastX = -1.0f, lastDist = -1.0f;
    float targetFlight = 0.0f, flightSamples = 0.0f;
    float reflectionGain = 0.0f, reflectionLive = 0.0f, reflectionSamples = 100.0f;
};

class CabRoom
{
public:
    struct SlotParams
    {
        bool on = false, invert = false;
        float levelDb = 0.0f, pan = 0.0f, delayMs = 0.0f, micX = refMicX, micDist = refMicDist;
    };

    void prepare(double newSampleRate, int maxBlockSize)
    {
        sampleRate = newSampleRate;
        maxBlock = maxBlockSize;
        work.setSize(1, maxBlock, false, true, true);
        micGlide = 1.0f - std::exp(-32.0f / (0.03f * (float)sampleRate));
        const juce::dsp::ProcessSpec mono { sampleRate, (juce::uint32)maxBlock, 1 };
        for (auto& s : slots)
        {
            s.conv.prepare(mono);
            s.builtIn.prepare(sampleRate);
            s.mic.prepare(sampleRate);
            s.delay.prepare((int)std::ceil(maxUserDelayMs * 0.001 * sampleRate) + 2);
            s.gainL.reset(sampleRate, 0.03);
            s.gainR.reset(sampleRate, 0.03);
            s.gainL.setCurrentAndTargetValue(0.0f);
            s.gainR.setCurrentAndTargetValue(0.0f);
            s.running = false;
        }
    }

    void reset()
    {
        for (auto& s : slots)
        {
            s.conv.reset();
            s.builtIn.reset();
            s.mic.reset();
            s.delay.reset();
        }
    }

    // Audio thread, once per block before process().
    void setSlots(const std::array<SlotParams, numSlots>& p, int soloMask)
    {
        int audible = 0;
        std::array<bool, numSlots> hear {};
        for (int i = 0; i < numSlots; ++i)
        {
            hear[(size_t)i] = soloMask != 0 ? ((soloMask >> i) & 1) != 0 : p[(size_t)i].on;
            audible += hear[(size_t)i] ? 1 : 0;
        }
        // Equal-power make-up so switching on a second or third mic doesn't jump in level.
        const float comp = audible > 1 ? 1.0f / std::sqrt((float)audible) : 1.0f;
        for (int i = 0; i < numSlots; ++i)
        {
            auto& s = slots[(size_t)i];
            const auto& sp = p[(size_t)i];
            const float g = hear[(size_t)i] ? mage::dsp::dbToGain(sp.levelDb) * comp * (sp.invert ? -1.0f : 1.0f) : 0.0f;
            const float pan = juce::jlimit(-1.0f, 1.0f, sp.pan);
            // Balance law: centre is 0 dB on both sides, so a single centred slot sounds as before.
            s.gainL.setTargetValue(g * (pan > 0.0f ? 1.0f - pan : 1.0f));
            s.gainR.setTargetValue(g * (pan < 0.0f ? 1.0f + pan : 1.0f));
            s.targetDelay = juce::jlimit(0.0f, maxUserDelayMs, sp.delayMs) * 0.001f * (float)sampleRate;
            s.micXTarget = sp.micX;
            s.micDistTarget = sp.micDist;
        }
    }

    // Message thread. The convolution swaps the new IR in on its own background thread.
    void loadIR(int slot, juce::AudioBuffer<float>&& ir, double irSampleRate)
    {
        auto& s = slots[(size_t)slot];
        s.conv.loadImpulseResponse(std::move(ir), irSampleRate, juce::dsp::Convolution::Stereo::no,
                                   juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::yes);
        s.useIR.store(true);
    }
    void useBuiltIn(int slot) { slots[(size_t)slot].useIR.store(false); }

    // Mono in, stereo out (both outputs are overwritten). n <= the prepared block size.
    void process(const float* in, float* L, float* R, int n)
    {
        juce::FloatVectorOperations::clear(L, n);
        juce::FloatVectorOperations::clear(R, n);
        auto* w = work.getWritePointer(0);
        for (auto& s : slots)
        {
            const bool active = !juce::exactlyEqual(s.gainL.getTargetValue(), 0.0f) || !juce::exactlyEqual(s.gainR.getTargetValue(), 0.0f);
            if (!active && !s.gainL.isSmoothing() && !s.gainR.isSmoothing())
            {
                s.running = false;
                continue;
            }
            if (!s.running)
            {
                // Starting up again: drop whatever was left in the slot from last time.
                s.conv.reset();
                s.builtIn.reset();
                s.mic.reset();
                s.delay.reset();
                s.delaySamples = s.targetDelay;
                s.micX = s.micXTarget;
                s.micDist = s.micDistTarget;
                s.mic.setPosition(s.micX, s.micDist);
                s.running = true;
            }

            juce::FloatVectorOperations::copy(w, in, n);
            if (s.useIR.load())
            {
                float* chans[] = { w };
                juce::dsp::AudioBlock<float> block(chans, 1, (size_t)n);
                s.conv.process(juce::dsp::ProcessContextReplacing<float>(block));
            }
            else
            {
                for (int i = 0; i < n; ++i)
                    w[i] = s.builtIn.process(w[i]);
            }

            for (int i = 0; i < n; ++i)
            {
                // The mic glides to a new spot over ~30 ms (filters updated every 32 samples),
                // so automation or a click across the pad doesn't click.
                if ((i & 31) == 0 && !(juce::exactlyEqual(s.micX, s.micXTarget) && juce::exactlyEqual(s.micDist, s.micDistTarget)))
                {
                    const auto glide = [this](float& v, float target)
                    {
                        v += micGlide * (target - v);
                        if (std::abs(target - v) < 1.0e-3f) v = target;
                    };
                    glide(s.micX, s.micXTarget);
                    glide(s.micDist, s.micDistTarget);
                    s.mic.setPosition(s.micX, s.micDist);
                }
                float y = s.mic.process(w[i]);
                s.delaySamples += 0.002f * (s.targetDelay - s.delaySamples);
                s.delay.push(y);
                y = s.delay.read(s.delaySamples);
                L[i] += y * s.gainL.getNextValue();
                R[i] += y * s.gainR.getNextValue();
            }
        }
    }

    // Message thread: the slot's response at `rate` (cab voice + mic model, no level,
    // pan, delay or polarity), used to line slots up. `ir` is empty for the built-in cab.
    static std::vector<float> responseOf(const std::vector<float>& ir, const SlotParams& sp, double rate, int length)
    {
        std::vector<float> out((size_t)length, 0.0f);
        if (ir.empty())
        {
            mage::dsp::CabSim cab;
            cab.prepare(rate);
            for (int i = 0; i < length; ++i)
                out[(size_t)i] = cab.process(i == 0 ? 1.0f : 0.0f);
        }
        else
        {
            for (int i = 0; i < length && i < (int)ir.size(); ++i)
                out[(size_t)i] = ir[(size_t)i];
        }
        MicModel mic;
        mic.prepare(rate);
        mic.setPosition(sp.micX, sp.micDist, true);
        mic.reset();
        for (auto& v : out)
            v = mic.process(v);
        return out;
    }

    // Finds the delay (in samples, positive = `other` arrives later) and polarity that best
    // line `other` up with `ref`, judged on the low and mid range where phase matters most.
    static std::pair<int, bool> bestAlignment(const std::vector<float>& ref, const std::vector<float>& other,
                                              double rate, int maxLag)
    {
        const auto lowpassed = [rate](const std::vector<float>& x)
        {
            mage::dsp::Biquad a, b;
            a.prepare(rate); b.prepare(rate);
            a.setLowPass(2000.0f, 0.54f); b.setLowPass(2000.0f, 1.31f);
            std::vector<float> y(x.size());
            for (size_t i = 0; i < x.size(); ++i) y[i] = b.process(a.process(x[i]));
            return y;
        };
        const auto r = lowpassed(ref), o = lowpassed(other);
        const int len = (int)juce::jmin(r.size(), o.size());
        double best = 0.0;
        int bestLag = 0;
        for (int lag = -maxLag; lag <= maxLag; ++lag)
        {
            double sum = 0.0;
            for (int i = juce::jmax(0, -lag); i < len && i + lag < len; ++i)
                sum += (double)r[(size_t)i] * o[(size_t)(i + lag)];
            if (std::abs(sum) > std::abs(best)) { best = sum; bestLag = lag; }
        }
        return { bestLag, best < 0.0 };
    }

private:
    struct Slot
    {
        juce::dsp::Convolution conv;
        mage::dsp::CabSim builtIn;
        MicModel mic;
        FracDelay delay;
        juce::SmoothedValue<float> gainL, gainR;
        float targetDelay = 0.0f, delaySamples = 0.0f;
        float micX = refMicX, micDist = refMicDist, micXTarget = refMicX, micDistTarget = refMicDist;
        std::atomic<bool> useIR { false };
        bool running = false;
    };

    double sampleRate = 48000.0;
    int maxBlock = 512;
    float micGlide = 0.1f;
    std::array<Slot, numSlots> slots;
    juce::AudioBuffer<float> work;
};
} // namespace mage::cab
