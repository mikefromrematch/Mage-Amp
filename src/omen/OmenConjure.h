#pragma once
#include "omen/OmenSounds.h"
#include <string>

// CONJURE: makes a new version of a pad's sound.
//
// New settings are bred from the built-in sounds of the same type instead of being
// picked blindly, so they stay in territory that works. Type, length and tune never
// change, and anything locked stays exactly as it is. The result is then rendered
// and levelled to sit with the built-in sounds.
namespace mage::omen
{
enum Lock { lockMacro = 0, lockDrive = numMacros, lockFilter, lockSpace, lockWidth, lockLevel, lockSub, lockSubLength,
            lockArpSynth, lockArpPattern, lockArpChord, lockArpRate, numLocks };
enum class Strength { subtle, bold, wild };
inline bool isLocked(uint32_t locks, int which) { return (locks >> which & 1u) != 0; }

inline PadSettings conjure(const PadSettings& now, Strength strength, uint32_t locks, Random& rng)
{
    std::vector<const PadSettings*> family;
    for (const auto& s : sounds())
        if (s.settings.type == now.type)
            family.push_back(&s.settings);
    const auto pick = [&] { return family[(size_t)(rng.uni() * (double)family.size()) % family.size()]; };
    const PadSettings &a = *pick(), &b = *pick();

    // `lo`..`hi` is the range the jitter is scaled to.
    const auto breed = [&](int lock, double v, double va, double vb, double lo, double hi)
    {
        if (isLocked(locks, lock))
            return v;
        const double jitter = (rng.bi() + rng.bi()) * 0.5 * (hi - lo);
        double out = v;
        switch (strength)
        {
            case Strength::subtle: out = mix(v, va, 0.30 * rng.uni()) + 0.14 * jitter; break;
            case Strength::bold:   out = mix(v, va, rng.range(0.25, 0.85)) + 0.18 * jitter; break;
            case Strength::wild:   out = (rng.uni() < 0.5 ? va : vb) + 0.35 * jitter; break;
        }
        return std::min(hi, std::max(lo, out));
    };
    const auto change = [&](int lock, int v, int va, int options)
    {
        const double chance = strength == Strength::subtle ? 0.12 : strength == Strength::bold ? 0.5 : 0.95;
        if (isLocked(locks, lock) || rng.uni() > chance)
            return v;
        return strength == Strength::wild ? (int)(rng.uni() * options) % options : va;
    };
    const auto tidy = [](double v) { return v < 0.035 ? 0.0 : v; };      // a whisker above off is just off

    PadSettings out = now;
    for (int m = 0; m < numMacros; ++m)
    {
        const auto i = (size_t)m;
        const double v = breed(lockMacro + m, now.macro[i], a.macro[i], b.macro[i], 0.0, 1.0);
        out.macro[i] = (float)(isLocked(locks, lockMacro + m) ? v : tidy(v));
    }
    const auto amount = [&](int lock, float v, float va, float vb, double hi)
    { return isLocked(locks, lock) ? v : (float)tidy(breed(lock, v, va, vb, 0.0, hi)); };
    out.drive = amount(lockDrive, now.drive, a.drive, b.drive, 1.0);
    out.space = amount(lockSpace, now.space, a.space, b.space, 1.0);
    out.width = amount(lockWidth, now.width, a.width, b.width, 1.7);
    if (!isLocked(locks, lockFilter))
    {
        const double hz = std::exp(breed(lockFilter, std::log(now.filterHz), std::log(a.filterHz), std::log(b.filterHz), std::log(700.0), std::log(20000.0)));
        out.filterHz = hz > 14000.0 ? 20000.0f : (float)hz;
    }
    if (now.type == Type::drop || now.type == Type::impact)
    {
        out.sub = amount(lockSub, now.sub, a.sub, b.sub, 1.0);
        if (!isLocked(locks, lockSubLength))
            out.subSeconds = (float)std::exp(breed(lockSubLength, std::log(now.subSeconds), std::log(a.subSeconds), std::log(b.subSeconds),
                                                   std::log(0.4), std::log(5.0)));
    }
    if (now.type == Type::arp)
    {
        out.arpSynth = change(lockArpSynth, now.arpSynth, a.arpSynth, 4);
        out.arpPattern = change(lockArpPattern, now.arpPattern, a.arpPattern, 6);
        out.arpRate = change(lockArpRate, now.arpRate, a.arpRate, 5);
        // The chord belongs to the song, so only WILD touches it.
        if (strength == Strength::wild)
            out.arpChord = change(lockArpChord, now.arpChord, a.arpChord, numChords);
    }

    // There has to be something to hear: bring up the strongest unlocked ingredient.
    const int ingredients = now.type == Type::impact ? 3 : now.type == Type::atmosphere ? 4 : 0;
    double total = 0.0;
    for (int m = 0; m < ingredients; ++m) total += out.macro[(size_t)m];
    if (ingredients > 0 && total < 0.8)
    {
        int best = -1;
        for (int m = 0; m < ingredients; ++m)
            if (!isLocked(locks, lockMacro + m) && (best < 0 || out.macro[(size_t)m] > out.macro[(size_t)best])) best = m;
        if (best >= 0)
            out.macro[(size_t)best] = (float)std::min(1.0, out.macro[(size_t)best] + 0.8 - total);
    }
    do out.variation = 1 + (int)(rng.uni() * 99.0) % 99; while (out.variation == now.variation);
    return out;
}

// The LEVEL that makes a pad as loud as the built-in sounds of its type.
inline float matchedLevel(Settings s, int pad, const Transport& t, double sampleRate = 44100.0)
{
    static constexpr double peakTarget[numTypes] = { -5.0, -6.0, -4.0, -8.0, -7.0 };
    static constexpr double rmsTarget[numTypes]  = { -15.5, -9.5, -11.5, -20.0, -17.0 };
    auto& p = s.pads[(size_t)pad];
    p.levelDb = 0.0f;
    s.outputDb = -40.0f;                        // keeps clear of the ceiling
    Engine e;
    constexpr int block = 512;
    e.prepare(sampleRate, block);
    e.trigger(pad, 1.0, s, t, true);
    // A drop or an impact is loudest early; a steady drone needn't be heard to the end.
    const double length = lengthInBeats(p.length, t.beatsPerBar) * 60.0 / t.bpm;
    const double seconds = p.type == Type::impact ? 2.0 : p.type == Type::atmosphere ? std::min(length, 12.0) : std::min(length, 60.0) + 0.5;
    float l[block], r[block];
    double peak = 0.0, loudest = 0.0, window[8] {};
    const int perSlot = std::max(1, (int)(0.05 * sampleRate));
    double slot = 0.0;
    int inSlot = 0, slots = 0;
    for (int at = 0, n = (int)(seconds * sampleRate); at < n; at += block)
    {
        e.render(l, r, block, s, t);
        for (int i = 0; i < block; ++i)
        {
            peak = std::max(peak, (double)std::max(std::abs(l[i]), std::abs(r[i])));
            slot += 0.5 * (l[i] * (double)l[i] + r[i] * (double)r[i]);
            if (++inSlot == perSlot)             // a sliding 400 ms window in 50 ms steps
            {
                window[slots++ % 8] = slot / perSlot;
                slot = 0.0;
                inSlot = 0;
                double sum = 0.0;
                for (double w : window) sum += w;
                loudest = std::max(loudest, sum / 8.0);
            }
        }
    }
    const double pk = 20.0 * std::log10(std::max(peak, 1.0e-9)) + 40.0, rms = 10.0 * std::log10(std::max(loudest, 1.0e-18)) + 40.0;
    const double db = std::min(peakTarget[(int)p.type] - pk, rmsTarget[(int)p.type] - rms);
    return (float)(std::round(std::min(12.0, std::max(-24.0, db)) * 2.0) * 0.5);
}

// Names for conjured sounds. The number carries the type, so a pad that is switched
// to another type stops using the name. 0 means "not conjured".
constexpr int numOmenWords = 28, maxConjured = numOmenWords * numOmenWords * numTypes;
inline int conjuredNumber(Type t, Random& rng)
{
    return 1 + (int)t + numTypes * ((int)(rng.uni() * numOmenWords * numOmenWords) % (numOmenWords * numOmenWords));
}
inline bool conjuredFits(int number, Type t) { return number > 0 && (number - 1) % numTypes == (int)t; }
// Numbers above maxConjured stand for sounds the user saved, worked out from the sound's name.
constexpr int numOwnNumbers = 200000, maxSoundNumber = maxConjured + numTypes * numOwnNumbers;
inline int ownNumber(Type t, uint32_t nameHash) { return maxConjured + 1 + (int)t + numTypes * (int)(nameHash % numOwnNumbers); }
inline std::string conjuredName(int number)
{
    static constexpr const char* first[numOmenWords] = {
        "Ashen", "Black", "Blind", "Bone", "Broken", "Burning", "Cold", "Crooked", "Drowned", "Feral", "Forgotten", "Gilded", "Grave", "Hollow",
        "Howling", "Iron", "Last", "Moonless", "Pale", "Red", "Restless", "Rotten", "Sacred", "Salt", "Silent", "Sunken", "Thorned", "Winter" };
    static constexpr const char* second[numOmenWords] = {
        "Altar", "Beacon", "Bell", "Choir", "Comet", "Covenant", "Crown", "Dagger", "Eclipse", "Furnace", "Gate", "Hex", "Hymn", "Idol",
        "Lantern", "Maw", "Mirror", "Oath", "Plague", "Prophet", "Raven", "Serpent", "Shrine", "Signal", "Storm", "Throne", "Tide", "Wraith" };
    const int k = std::max(0, number - 1) / numTypes;
    return std::string(first[k / numOmenWords % numOmenWords]) + " " + second[k % numOmenWords];
}
} // namespace mage::omen
