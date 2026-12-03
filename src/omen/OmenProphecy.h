#pragma once
#include "omen/OmenConjure.h"

// PROPHECY: CONJURE for a whole transition. One roll makes a build, the hit it lands on, a
// drop under that and a tail to leave behind, all cut from the same mood.
namespace mage::omen
{
enum Role { roleBuild = 0, roleHit, roleDrop, roleTail, numRoles };     // hit, drop and tail are Build and hit's three landing pads

struct Mood
{
    float drive, filterHz, space;                          // where the parts are pulled towards
    float spaceSize, spaceTone;
    std::array<std::array<const char*, 4>, numRoles> from; // sounds to start from
};

inline const std::vector<Mood>& moods()
{
    static const std::vector<Mood> list {
        // Cathedral
        { 0.08f, 16000.0f, 0.60f, 0.72f, 0.48f, { { { "Siren Call", "Ascension", "Event Horizon", "Crystal Spiral" },
            { "Gates of Iron", "Colossus", "Collapse", "Anvil Rite" }, { "Abyss", "Deepest Hell", "Pure Sub", "Ruined Cathedral" },
            { "Choir of Ash", "Monastery", "Veil", "Last Light" } } } },
        // Machine
        { 0.50f, 14000.0f, 0.18f, 0.28f, 0.55f, { { { "Serrated", "Chainsaw Psalm", "Acid Ritual", "Strobe Gale" },
            { "Bonebreak", "Scrapyard", "Short Fuse", "Anvil Rite" }, { "Breakdown Bomb", "808 Grave", "Trapdoor", "Deepest Hell" },
            { "Machine Hum", "Swarm", "Dread", "Crypt Drone" } } } },
        // Haunted
        { 0.05f, 7000.0f, 0.65f, 0.78f, 0.30f, { { { "White Gale", "Breath In", "Backmask", "Ghost Intake" },
            { "Distant Thunder", "Tomb Door", "Colossus", "Gates of Iron" }, { "Tectonic", "Abyss", "Ruined Cathedral", "Pure Sub" },
            { "Choir of Ash", "Barrow Wind", "Beneath the Ice", "Crypt Drone" } } } },
        // Feral
        { 0.40f, 12000.0f, 0.35f, 0.45f, 0.45f, { { { "Acid Ritual", "Chainsaw Psalm", "Siren Call", "Serrated" },
            { "Colossus", "Tomb Door", "World Ender", "Bonebreak" }, { "Leviathan Dive", "Deepest Hell", "Breakdown Bomb", "Tectonic" },
            { "Crypt Drone", "Swarm", "Dread", "Machine Hum" } } } },
        // Neon
        { 0.12f, 20000.0f, 0.35f, 0.48f, 0.68f, { { { "Neon Ascent", "Stargate", "Victory Lap", "Siren Call" },
            { "Short Fuse", "World Ender", "Gates of Iron", "Colossus" }, { "808 Grave", "Laser Fall", "Pure Sub", "Breakdown Bomb" },
            { "Last Light", "Veil", "Choir of Ash", "Swarm" } } } },
        // Collapse
        { 0.28f, 18000.0f, 0.45f, 0.62f, 0.50f, { { { "Event Horizon", "Ascension", "White Gale", "Panic Circuit" },
            { "World Ender", "Collapse", "Colossus", "Scrapyard" }, { "Deepest Hell", "Leviathan Dive", "Trapdoor", "Breakdown Bomb" },
            { "Dread", "Beneath the Ice", "Crypt Drone", "Swarm" } } } },
        // Blockbuster
        { 0.30f, 20000.0f, 0.50f, 0.66f, 0.48f, { { { "Red Alert", "Event Horizon", "Ascension", "Siren Call" },
            { "Doom Herald", "Fallen Titan", "March of Iron", "Sun Eater" }, { "Deepest Hell", "Abyss", "Wormquake", "Pure Sub" },
            { "Dread", "Air Raid", "Drowned Radio", "Choir of Ash" } } } },
        // Foundry
        { 0.40f, 16000.0f, 0.28f, 0.36f, 0.52f, { { { "Assembly Line", "Spin Up", "Serrated", "Dead Channel" },
            { "Steel Trap", "Press Plate", "Jackboot", "Tin Cathedral" }, { "Breakdown Bomb", "Wormquake", "Signal Lost", "Trapdoor" },
            { "Factory Floor", "Rust Choir", "Idle Engine", "Machine Hum" } } } },
    };
    return list;
}

// Whether what's on a pad can already play the part.
inline bool suits(const PadSettings& p, int role)
{
    switch (role)
    {
        case roleBuild: return risesToPeak(p);
        case roleHit:   return isHit(p);
        case roleDrop:  return p.type == Type::drop;
        default:        return holdsOn(p);
    }
}

struct Prophecy
{
    Settings settings;
    std::array<int, numRoles> pads { -1, -1, -1, -1 };     // the pad it changed for each part, -1 = left alone
};

// `kept` has a bit for each part to leave alone. `padLocks` are the pads' own padlocks,
// which hold as long as the pad keeps the same kind of sound.
inline Prophecy prophesy(const Settings& now, Strength strength, uint32_t kept, const std::array<uint32_t, numPads>& padLocks, Random& rng)
{
    Prophecy out;
    auto& s = out.settings;
    s = now;
    const auto padOf = [&](int role) { return role == roleBuild ? s.buildPad : s.hitPads[(size_t)(role - 1)]; };

    // Every part needs a pad of its own. Kept parts choose first; a part without one takes a
    // spare pad that already has the right kind of sound, or else the last spare one.
    std::array<bool, numPads> taken {};
    std::array<int, numRoles> pad { -1, -1, -1, -1 };
    for (int role = 0; role < numRoles; ++role)
        if (isLocked(kept, role) && padOf(role) >= 0)
            taken[(size_t)padOf(role)] = true;
    for (int role = 0; role < numRoles; ++role)
        if (const int p = padOf(role); !isLocked(kept, role) && p >= 0 && !taken[(size_t)p])
        {
            pad[(size_t)role] = p;
            taken[(size_t)p] = true;
        }
    for (int role = 0; role < numRoles; ++role)
    {
        if (isLocked(kept, role) || pad[(size_t)role] >= 0) continue;
        int best = -1;
        for (int p = numPads - 1; p >= 0; --p)
            if (!taken[(size_t)p] && (best < 0 || (suits(now.pads[(size_t)p], role) && !suits(now.pads[(size_t)best], role))))
                best = p;
        pad[(size_t)role] = best;
        taken[(size_t)best] = true;
    }

    const auto& mood = moods()[(size_t)(rng.uni() * (double)moods().size()) % moods().size()];
    for (int role = 0; role < numRoles; ++role)
    {
        const int at = pad[(size_t)role];
        if (at < 0) continue;
        auto& p = s.pads[(size_t)at];
        const auto was = p;
        // The user's own audio stays the centre of things: it gets a new treatment, not replaced.
        const bool mine = was.type == Type::swallow && was.clip != nullptr && suits(was, role);
        if (!mine && !(strength == Strength::subtle && suits(was, role)))
        {
            int from = (int)(rng.uni() * 4.0) % 4;
            if (strength == Strength::wild && rng.uni() < 0.5)
            {
                // Any sound that can play the part.
                std::vector<int> all;
                for (size_t i = 0; i < sounds().size(); ++i)
                    if (suits(sounds()[i].settings, role) && sounds()[i].settings.type != Type::swallow) all.push_back((int)i);
                p = sounds()[(size_t)all[(size_t)(rng.uni() * (double)all.size()) % all.size()]].settings;
            }
            else
                p = sounds()[(size_t)soundIndex(mood.from[(size_t)role][(size_t)from])].settings;
            p.clip = was.clip;
            // The song's timing is the user's: a build keeps its length.
            if (role == roleBuild) p.length = was.length;
        }
        const bool sameKind = p.type == was.type && (!hasShape(p.type) || p.shape == was.shape);
        const uint32_t locks = sameKind ? padLocks[(size_t)at] : 0u;
        if (sameKind)                                       // what's locked stays, even if the rest is new
        {
            for (int m = 0; m < numMacros; ++m) if (isLocked(locks, lockMacro + m)) p.macro[(size_t)m] = was.macro[(size_t)m];
            if (isLocked(locks, lockDrive))     p.drive = was.drive;
            if (isLocked(locks, lockFilter))    p.filterHz = was.filterHz;
            if (isLocked(locks, lockSpace))     p.space = was.space;
            if (isLocked(locks, lockWidth))     p.width = was.width;
            if (isLocked(locks, lockLevel))     p.levelDb = was.levelDb;
            if (isLocked(locks, lockSub))       p.sub = was.sub;
            if (isLocked(locks, lockSubLength)) p.subSeconds = was.subSeconds;
            if (isLocked(locks, lockArpSynth))   p.arpSynth = was.arpSynth;
            if (isLocked(locks, lockArpPattern)) p.arpPattern = was.arpPattern;
            if (isLocked(locks, lockArpChord))   p.arpChord = was.arpChord;
            if (isLocked(locks, lockArpRate))    p.arpRate = was.arpRate;
            if (isLocked(locks, lockRing))         p.ring = was.ring;
            if (isLocked(locks, lockRingTone))     p.ringTone = was.ringTone;
            if (isLocked(locks, lockReson))        p.reson = was.reson;
            if (isLocked(locks, lockResonTune))    p.resonTune = was.resonTune;
            if (isLocked(locks, lockShift))        p.shift = was.shift;
            if (isLocked(locks, lockCrush))        p.crush = was.crush;
            if (isLocked(locks, lockWobble))       p.wobble = was.wobble;
            if (isLocked(locks, lockWobbleRate))   p.wobbleRate = was.wobbleRate;
            if (isLocked(locks, lockWobbleTarget)) p.wobbleTarget = was.wobbleTarget;
        }
        p = conjure(p, strength == Strength::wild ? Strength::bold : Strength::subtle, locks, rng);

        // Pull the parts together.
        const double pull = strength == Strength::subtle ? 0.25 : 0.5;
        if (!isLocked(locks, lockDrive))  p.drive = (float)mix(p.drive, mood.drive, pull);
        if (!isLocked(locks, lockSpace))  p.space = role == roleDrop ? std::min(p.space, 0.15f) : (float)mix(p.space, mood.space, pull);
        if (!isLocked(locks, lockFilter)) p.filterHz = (float)std::exp(mix(std::log(p.filterHz), std::log(mood.filterHz), pull));
        // One sub, and it's the drop's.
        if (role == roleHit && pad[(size_t)roleDrop] >= 0 && !isLocked(locks, lockSub)) p.sub = 0.0f;
        if (role == roleDrop && !isLocked(locks, lockSub)) p.sub = std::max(p.sub, 0.6f);
        if (role == roleBuild) s.buildPad = at; else s.hitPads[(size_t)(role - 1)] = at;
        out.pads[(size_t)role] = at;
    }
    if (kept == 0)
    {
        s.spaceSize = (float)mix(now.spaceSize, mood.spaceSize, strength == Strength::subtle ? 0.25 : 1.0);
        s.spaceTone = (float)mix(now.spaceTone, mood.spaceTone, strength == Strength::subtle ? 0.25 : 1.0);
    }
    return out;
}
} // namespace mage::omen
