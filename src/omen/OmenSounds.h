#pragma once
#include "omen/OmenDSP.h"

// The built-in sounds (six of each type) and the kits made from them.
namespace mage::omen
{
struct Sound
{
    const char* name;
    PadSettings settings;
};

inline const char* typeName(Type t)
{
    static constexpr const char* names[numTypes] = { "Riser", "Drop", "Impact", "Atmosphere" };
    return names[(int)t];
}

// What the six main knobs do for each type.
struct MacroInfo { const char* name; const char* tip; };
inline const MacroInfo& macroInfo(Type t, int i)
{
    static constexpr MacroInfo info[numTypes][numMacros] = {
        { { "CLIMB",   "How far the pitch climbs (up to 3 octaves). It arrives on the key note at the peak." },
          { "TONE",    "From pure noise sweep to pure climbing synth" },
          { "BRIGHT",  "How far the filter opens by the peak" },
          { "STUTTER", "Chops the sound in time: 1/8 notes, then 1/16, then 1/32" },
          { "REVERSE", "Adds a reversed metal hit rushing into the peak" },
          { "SWELL",   "Low: rises steadily. High: stays quiet, then surges at the end" } },
        { { "HEIGHT",  "How far above the key note the fall starts (up to 4 octaves)" },
          { "CURVE",   "Low: falls evenly. High: falls fast, then settles onto the note" },
          { "GRIT",    "Adds harmonics so the drop can be heard on small speakers" },
          { "PUNCH",   "Click and knock at the start" },
          { "TAIL",    "How long the low note rings after the fall" },
          { "RUMBLE",  "Rolling low noise underneath" } },
        { { "WEIGHT",  "The low thump and boom" },
          { "CRACK",   "The sharp transient on top" },
          { "METAL",   "Ringing struck metal" },
          { "TAIL",    "How long everything takes to die away" },
          { "SIZE",    "Low: small and tight. High: huge and deep" },
          { "DEBRIS",  "Wreckage falling after the hit" } },
        { { "DRONE",   "Low synth drone on the key note and its fifth" },
          { "CHOIR",   "Wordless voices" },
          { "WIND",    "Howling air" },
          { "TENSION", "Uneasy clashing notes that breathe in and out" },
          { "MOTION",  "How much and how fast everything shifts" },
          { "DARK",    "Closes the sound down from open to buried" } } };
    return info[(int)t][i];
}

inline const std::vector<Sound>& sounds()
{
    const auto make = [](const char* name, Type type, int length, std::array<float, numMacros> m,
                         float drive, float filter, float space, float width, float level, int variation = 1, int tune = 0)
    {
        PadSettings p;
        p.type = type; p.length = length; p.macro = m; p.drive = drive; p.filterHz = filter;
        p.space = space; p.width = width; p.levelDb = level; p.variation = variation; p.tune = tune;
        return Sound { name, p };
    };
    constexpr auto R = Type::riser, D = Type::drop, I = Type::impact, A = Type::atmosphere;
    constexpr float open = 20000.0f;
    static const std::vector<Sound> list {
        // length: 0 = 1 beat, 1 = 2 beats, 2 = 1 bar, 3 = 2 bars, 4 = 4 bars, 5 = 8 bars
        //                              climb  tone  bright stutter reverse swell
        make("Ascension",        R, 4, { 0.67f, 0.50f, 0.75f, 0.00f, 0.35f, 0.40f }, 0.10f, open, 0.35f, 1.2f, -1.5f, 1),
        make("White Gale",       R, 3, { 0.00f, 0.00f, 0.90f, 0.00f, 0.00f, 0.45f }, 0.00f, open, 0.30f, 1.4f, -4.0f, 2),
        make("Serrated",         R, 3, { 0.33f, 0.60f, 0.80f, 0.90f, 0.10f, 0.30f }, 0.35f, open, 0.20f, 1.1f, 0.5f, 3),
        make("Backmask",         R, 2, { 0.10f, 0.15f, 0.55f, 0.00f, 1.00f, 0.80f }, 0.05f, open, 0.45f, 1.3f, -2.0f, 4),
        make("Siren Call",       R, 4, { 1.00f, 0.95f, 0.60f, 0.00f, 0.00f, 0.30f }, 0.25f, open, 0.40f, 1.0f, -4.0f, 5),
        make("Breath In",        R, 2, { 0.00f, 0.10f, 0.40f, 0.00f, 0.15f, 0.65f }, 0.00f, 9000, 0.50f, 1.5f, -1.0f, 6),
        //                              height curve  grit   punch  tail   rumble
        make("Abyss",            D, 2, { 0.50f, 0.35f, 0.25f, 0.20f, 0.45f, 0.20f }, 0.00f, open, 0.05f, 1.0f, -0.5f, 1),
        make("808 Grave",        D, 1, { 0.30f, 0.90f, 0.40f, 0.70f, 0.70f, 0.00f }, 0.10f, open, 0.00f, 1.0f, 0.5f, 2),
        make("Trapdoor",         D, 0, { 0.75f, 0.45f, 0.50f, 0.45f, 0.30f, 0.10f }, 0.15f, open, 0.05f, 1.0f, 0.5f, 3),
        make("Leviathan Dive",   D, 3, { 0.65f, 0.15f, 0.60f, 0.10f, 0.60f, 0.45f }, 0.30f, 6000, 0.15f, 1.1f, -2.5f, 4),
        make("Pure Sub",         D, 2, { 0.40f, 0.50f, 0.00f, 0.00f, 0.55f, 0.00f }, 0.00f, open, 0.00f, 1.0f, 1.0f, 5),
        make("Tectonic",         D, 3, { 0.35f, 0.25f, 0.35f, 0.30f, 0.75f, 1.00f }, 0.40f, 3000, 0.20f, 1.3f, -2.0f, 6),
        //                              weight crack  metal  tail   size   debris
        make("Gates of Iron",    I, 2, { 0.80f, 0.55f, 0.65f, 0.60f, 0.50f, 0.15f }, 0.15f, open, 0.40f, 1.2f, 0.5f, 1),
        make("Colossus",         I, 2, { 1.00f, 0.35f, 0.15f, 0.65f, 0.95f, 0.20f }, 0.25f, open, 0.45f, 1.1f, -2.5f, 2),
        make("Bonebreak",        I, 2, { 0.65f, 1.00f, 0.10f, 0.15f, 0.20f, 0.35f }, 0.30f, open, 0.15f, 1.0f, 2.5f, 3),
        make("Anvil Rite",       I, 2, { 0.30f, 0.45f, 1.00f, 0.70f, 0.15f, 0.00f }, 0.05f, open, 0.35f, 1.3f, 2.0f, 4),
        make("Collapse",         I, 2, { 0.85f, 0.70f, 0.30f, 0.75f, 0.70f, 1.00f }, 0.20f, open, 0.40f, 1.4f, -1.5f, 5),
        make("Distant Thunder",  I, 2, { 1.00f, 0.10f, 0.00f, 0.85f, 0.85f, 0.10f }, 0.10f, 900,  0.80f, 1.4f, -6.5f, 6),
        //                              drone  choir  wind   tension motion dark
        make("Crypt Drone",      A, 4, { 0.90f, 0.15f, 0.15f, 0.10f, 0.35f, 0.55f }, 0.10f, open, 0.40f, 1.2f, -1.5f, 1),
        make("Choir of Ash",     A, 4, { 0.20f, 1.00f, 0.10f, 0.05f, 0.45f, 0.25f }, 0.00f, open, 0.65f, 1.3f, 0.5f, 2),
        make("Barrow Wind",      A, 4, { 0.00f, 0.00f, 1.00f, 0.05f, 0.65f, 0.30f }, 0.00f, open, 0.40f, 1.5f, -3.5f, 3),
        make("Dread",            A, 4, { 0.45f, 0.20f, 0.20f, 1.00f, 0.50f, 0.45f }, 0.10f, open, 0.55f, 1.3f, -2.0f, 4),
        make("Machine Hum",      A, 4, { 1.00f, 0.00f, 0.10f, 0.25f, 0.15f, 0.70f }, 0.65f, 4000, 0.15f, 0.9f, -5.5f, 5),
        make("Veil",             A, 4, { 0.30f, 0.55f, 0.45f, 0.15f, 0.75f, 0.10f }, 0.00f, open, 0.75f, 1.5f, -3.0f, 6),
    };
    return list;
}

inline int soundIndex(const char* name)
{
    for (size_t i = 0; i < sounds().size(); ++i)
        if (std::string(sounds()[i].name) == name)
            return (int)i;
    return 0;
}

struct Kit
{
    const char* name;
    std::array<const char*, numPads> pads;   // pads 1-2 risers, 3-4 drops, 5-6 impacts, 7-8 atmospheres
    float spaceSize, spaceTone;
    int buildPad;                            // 0-based
    std::array<int, numHits> hitPads;
};

inline const std::vector<Kit>& kits()
{
    static const std::vector<Kit> list {
        { "First Omen", { "Ascension", "Backmask", "Abyss", "808 Grave", "Gates of Iron", "Colossus", "Crypt Drone", "Choir of Ash" },
          0.50f, 0.50f, 0, { 4, 2 } },
        { "Breakdown", { "Serrated", "White Gale", "808 Grave", "Trapdoor", "Bonebreak", "Anvil Rite", "Machine Hum", "Dread" },
          0.28f, 0.55f, 0, { 4, 2 } },
        { "Trailer", { "Siren Call", "Ascension", "Leviathan Dive", "Pure Sub", "Colossus", "Collapse", "Dread", "Veil" },
          0.68f, 0.50f, 1, { 4, 3 } },
        { "Haunted", { "Breath In", "Backmask", "Tectonic", "Abyss", "Distant Thunder", "Anvil Rite", "Barrow Wind", "Choir of Ash" },
          0.75f, 0.32f, 1, { 4, 2 } },
    };
    return list;
}
} // namespace mage::omen
