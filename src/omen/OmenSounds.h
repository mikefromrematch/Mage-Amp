#pragma once
#include "omen/OmenDSP.h"
#include <string>

// The built-in sounds and the kits made from them.
namespace mage::omen
{
struct Sound
{
    const char* name;
    PadSettings settings;
};

inline const char* typeName(Type t)
{
    static constexpr const char* names[numTypes] = { "Riser", "Drop", "Impact", "Atmosphere", "Arp", "Swallow", "Braam", "Machine" };
    return names[(int)t];
}
inline const char* pluralName(Type t)
{
    static constexpr const char* names[numTypes] = { "Risers", "Drops", "Impacts", "Atmospheres", "Arps", "Swallowed audio", "Braams", "Machines" };
    return names[(int)t];
}
inline const char* shapeName(Shape s)
{
    static constexpr const char* names[numShapes] = { "Rise", "Hit", "Hold", "Die" };
    return names[(int)s];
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
          { "DARK",    "Closes the sound down from open to buried" } },
        { { "BUILD",   "Low: plays at full strength throughout. High: starts quiet and dark, and grows into the peak" },
          { "BRIGHT",  "How open the synth is" },
          { "CLIMB",   "How far the pattern walks up the chord by the peak (up to 3 octaves)" },
          { "SPEED UP", "Doubles the note rate part way through, then again before the peak. Higher starts sooner" },
          { "PLUCK",   "Low: held notes. High: short plucks" },
          { "SPREAD",  "Detunes the synth and bounces the notes left and right" } },
        { { "BEND",    "Rise: how far the pitch climbs. Hit: how far it falls. Hold: how out of tune the layers drift. "
                       "Die: low slows steadily, high hangs on and then collapses" },
          { "SMEAR",   "From clear to a blur of tiny pieces" },
          { "REVERSE", "How much plays backwards. A rise at 100 % sucks the sound back into its own attack, right on the peak" },
          { "GIANT",   "Adds the same sound an octave down" },
          { "BRIGHT",  "How open the sound is. A rise opens up to it" },
          { "SURGE",   "Rise: stays quiet, then surges at the end. Hit: dies away sooner. Die: the tape wobbles" } },
        { { "BITE",    "How bright and brassy each blast gets" },
          { "GROWL",   "A rough, throaty flutter" },
          { "STACK",   "Adds octaves and a fifth on top, for size" },
          { "SWELL",   "Low: hits at once. High: grows into the blast" },
          { "BEND",    "How far the pitch sags towards the end (up to an octave)" },
          { "PULSE",   "One long blast, or one every 2 beats, every beat, or every half beat" } },
        { { "MOTOR",   "A growling engine on the key note" },
          { "GEARS",   "Metal teeth landing in time with the song" },
          { "SIREN",   "Hold: wails between the key note and its fifth. Rise: climbs into the key note. Hit and die: falls" },
          { "SCRAPE",  "Metal dragged over metal" },
          { "SPEED",   "How often the teeth land (1/4 to 1/32) and how fast the siren wails" },
          { "RUST",    "Low: smooth and new. High: dirty, uneven and falling apart" } } };
    return info[(int)t][i];
}

// Saved kits remember sounds by their place in this list, so add new ones at the end.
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
    const auto withSub = [](Sound s, float amount, float seconds)
    {
        s.settings.sub = amount;
        s.settings.subSeconds = seconds;
        return s;
    };
    const auto arp = [](Sound s, ArpSynth synth, ArpPattern pattern, int chord, int rate)
    {
        s.settings.arpSynth = (int)synth;
        s.settings.arpPattern = (int)pattern;
        s.settings.arpChord = chord;
        s.settings.arpRate = rate;
        return s;
    };
    const auto shaped = [](Sound s, Shape shape) { s.settings.shape = shape; return s; };
    // WARP
    const auto ring = [](Sound s, float amount, float tone) { s.settings.ring = amount; s.settings.ringTone = tone; return s; };
    const auto reson = [](Sound s, float amount, int tune) { s.settings.reson = amount; s.settings.resonTune = tune; return s; };
    const auto shifted = [](Sound s, float amount) { s.settings.shift = amount; return s; };
    const auto crush = [](Sound s, float amount) { s.settings.crush = amount; return s; };
    // rate: 0 = 1 bar, 1 = 1/2, 2 = 1/4, 3 = 1/4 triplet, 4 = 1/8, 5 = 1/8 triplet, 6 = 1/16, 7 = 1/32
    const auto wobble = [](Sound s, float amount, int rate, WobbleTarget target)
    {
        s.settings.wobble = amount;
        s.settings.wobbleRate = rate;
        s.settings.wobbleTarget = target;
        return s;
    };
    constexpr auto wPitch = WobbleTarget::pitch, wFilter = WobbleTarget::filter, wVolume = WobbleTarget::volume;
    constexpr auto P = Type::arp, W = Type::swallow, B = Type::braam, M = Type::machine;
    constexpr auto rise = Shape::rise, hit = Shape::hit, hold = Shape::hold, die = Shape::die;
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

        // ---- more of each, with sub on some drops and impacts ----
        //                              climb  tone  bright stutter reverse swell
        make("Event Horizon",    R, 5, { 0.85f, 0.70f, 0.85f, 0.00f, 0.50f, 0.65f }, 0.20f, open, 0.45f, 1.4f, -3.5f, 7),
        make("Chainsaw Psalm",   R, 3, { 0.45f, 0.85f, 0.90f, 0.35f, 0.00f, 0.25f }, 0.85f, open, 0.15f, 1.0f, -4.0f, 8),
        make("Ghost Intake",     R, 1, { 0.00f, 0.05f, 0.70f, 0.00f, 0.55f, 0.90f }, 0.00f, open, 0.60f, 1.6f, -3.0f, 9),
        make("Strobe Gale",      R, 2, { 0.00f, 0.00f, 0.95f, 1.00f, 0.00f, 0.20f }, 0.10f, open, 0.20f, 1.5f, 0.0f, 10),
        //                              height curve  grit   punch  tail   rumble
        withSub(make("Deepest Hell", D, 2, { 0.45f, 0.40f, 0.20f, 0.25f, 0.50f, 0.15f }, 0.10f, open, 0.05f, 1.0f, -4.0f, 7), 0.90f, 2.5f),
        withSub(make("Breakdown Bomb", D, 1, { 0.35f, 0.85f, 0.30f, 0.85f, 0.45f, 0.00f }, 0.15f, open, 0.00f, 1.0f, -4.5f, 8), 1.00f, 1.8f),
        withSub(make("Ruined Cathedral", D, 3, { 0.55f, 0.20f, 0.70f, 0.15f, 0.50f, 0.50f }, 0.55f, 4500, 0.30f, 1.4f, -6.5f, 9), 0.60f, 3.0f),
        make("Laser Fall",       D, 0, { 1.00f, 0.60f, 0.10f, 0.10f, 0.15f, 0.00f }, 0.00f, open, 0.30f, 1.0f, -3.5f, 10),
        //                              weight crack  metal  tail   size   debris
        withSub(make("World Ender", I, 2, { 1.00f, 0.60f, 0.35f, 0.70f, 0.85f, 0.45f }, 0.25f, open, 0.45f, 1.4f, -6.0f, 7), 0.90f, 3.0f),
        withSub(make("Tomb Door",   I, 2, { 0.75f, 0.40f, 0.20f, 0.35f, 0.65f, 0.25f }, 0.20f, 5000, 0.50f, 1.1f, -4.5f, 8), 0.75f, 1.6f),
        withSub(make("Short Fuse",  I, 2, { 0.85f, 0.90f, 0.05f, 0.05f, 0.35f, 0.00f }, 0.35f, open, 0.08f, 1.0f, -4.0f, 9), 1.00f, 0.9f),
        make("Scrapyard",        I, 2, { 0.35f, 0.70f, 0.85f, 0.45f, 0.30f, 0.90f }, 0.35f, open, 0.25f, 1.5f, 2.0f, 10),
        //                              drone  choir  wind   tension motion dark
        make("Last Light",       A, 4, { 0.55f, 0.65f, 0.15f, 0.00f, 0.30f, 0.05f }, 0.00f, open, 0.70f, 1.4f, -1.0f, 7),
        make("Beneath the Ice",  A, 5, { 0.60f, 0.05f, 0.45f, 0.30f, 0.20f, 0.95f }, 0.05f, 2500, 0.70f, 1.5f, -1.0f, 8),
        make("Swarm",            A, 4, { 0.25f, 0.00f, 0.35f, 0.90f, 1.00f, 0.15f }, 0.55f, open, 0.30f, 1.6f, -7.5f, 9),
        make("Monastery",        A, 4, { 0.10f, 1.00f, 0.00f, 0.00f, 0.15f, 0.70f }, 0.00f, 5000, 0.85f, 1.2f, 0.0f, 10),

        // ---- arps: chord 0 minor, 1 major, 2 minor 7, 3 sus 2, 4 fifths, 5 phrygian, 6 diminished ----
        //       rate 0 = 1/8, 1 = 1/8 triplet, 2 = 1/16, 3 = 1/16 triplet, 4 = 1/32
        //                              build bright climb speedup pluck spread
        arp(make("Neon Ascent",     P, 4, { 0.85f, 0.85f, 0.35f, 0.35f, 0.35f, 0.60f }, 0.05f, open, 0.30f, 1.3f, 2.5f, 1), ArpSynth::saws,  ArpPattern::up,     0, 2),
        arp(make("Nightdrive",      P, 4, { 0.30f, 0.65f, 0.00f, 0.00f, 0.45f, 0.35f }, 0.10f, open, 0.25f, 1.2f, -2.0f, 2), ArpSynth::pulse, ArpPattern::upDown, 2, 2),
        arp(make("Crystal Spiral",  P, 4, { 0.70f, 0.50f, 0.67f, 0.30f, 0.40f, 0.80f }, 0.00f, open, 0.60f, 1.4f, -2.5f, 3), ArpSynth::glass, ArpPattern::skip,   3, 2),
        arp(make("Acid Ritual",     P, 3, { 0.75f, 0.80f, 0.20f, 0.50f, 0.50f, 0.20f }, 0.45f, open, 0.15f, 1.0f, -3.0f, 4), ArpSynth::acid,  ArpPattern::pedal,  5, 2),
        arp(make("Clockwork Curse", P, 3, { 0.55f, 0.45f, 0.00f, 0.00f, 0.90f, 0.50f }, 0.00f, open, 0.35f, 1.2f, 0.0f, 5), ArpSynth::pulse, ArpPattern::pedal,  6, 1),
        arp(make("Stargate",        P, 5, { 1.00f, 1.00f, 1.00f, 0.60f, 0.25f, 0.90f }, 0.15f, open, 0.45f, 1.5f, -2.5f, 6), ArpSynth::saws,  ArpPattern::upDown, 4, 2),
        arp(make("Falling Runes",   P, 3, { 0.00f, 0.40f, 0.00f, 0.00f, 0.50f, 0.70f }, 0.00f, open, 0.70f, 1.4f, -4.0f, 7), ArpSynth::glass, ArpPattern::down,   0, 2),
        arp(make("Panic Circuit",   P, 2, { 0.65f, 0.90f, 0.50f, 1.00f, 0.60f, 0.55f }, 0.40f, open, 0.15f, 1.2f, -1.5f, 8), ArpSynth::acid,  ArpPattern::random, 6, 2),
        arp(make("Victory Lap",     P, 4, { 0.60f, 0.80f, 0.33f, 0.25f, 0.30f, 0.65f }, 0.05f, open, 0.30f, 1.3f, 1.5f, 9), ArpSynth::saws,  ArpPattern::skip,   1, 2),
        arp(make("Wasp Nest",       P, 2, { 0.80f, 0.70f, 0.25f, 0.00f, 0.55f, 0.75f }, 0.30f, open, 0.20f, 1.4f, -0.5f, 10), ArpSynth::pulse, ArpPattern::up,    5, 4),

        // ---- swallowed audio: treatments for whatever is on the pad ----
        //                                     bend  smear  reverse giant bright surge
        shaped(make("Devour",              W, 3, { 0.50f, 0.35f, 0.50f, 0.30f, 0.90f, 0.45f }, 0.15f, open, 0.35f, 1.3f, 1.0f, 1), rise),
        shaped(make("Drag Back",           W, 2, { 0.00f, 0.10f, 1.00f, 0.00f, 1.00f, 0.60f }, 0.00f, open, 0.40f, 1.2f, 1.0f, 2), rise),
        shaped(make("Digest",              W, 4, { 1.00f, 0.90f, 0.30f, 0.50f, 0.75f, 0.30f }, 0.35f, open, 0.45f, 1.5f, -4.0f, 3), rise),
        withSub(shaped(make("Spit Out",    W, 2, { 0.15f, 0.30f, 0.00f, 0.50f, 1.00f, 0.25f }, 0.20f, open, 0.40f, 1.2f, -3.0f, 4), hit), 0.60f, 1.5f),
        withSub(shaped(make("Titan Step",  W, 3, { 0.50f, 0.50f, 0.10f, 1.00f, 0.60f, 0.15f }, 0.40f, open, 0.55f, 1.2f, -8.0f, 5), hit), 0.90f, 2.5f),
        shaped(make("Splinter",            W, 1, { 0.00f, 0.80f, 0.60f, 0.00f, 1.00f, 0.50f }, 0.25f, open, 0.50f, 1.7f, -2.5f, 6), hit),
        shaped(make("Belly of the Beast",  W, 4, { 0.35f, 0.80f, 0.50f, 0.80f, 0.35f, 0.20f }, 0.20f, 5000, 0.65f, 1.4f, -10.5f, 7), hold),
        shaped(make("Frozen Moment",       W, 4, { 0.05f, 0.60f, 0.30f, 0.10f, 0.85f, 0.00f }, 0.00f, open, 0.75f, 1.6f, -10.5f, 8), hold),
        shaped(make("Power Cut",           W, 1, { 0.00f, 0.00f, 0.00f, 0.00f, 1.00f, 0.00f }, 0.00f, open, 0.05f, 1.0f, -3.0f, 9), die),
        shaped(make("Chewed Tape",         W, 2, { 0.40f, 0.15f, 0.15f, 0.20f, 0.80f, 0.90f }, 0.20f, open, 0.20f, 1.1f, -1.5f, 10), die),

        // ---- braams ----
        //                                      bite   growl  stack  swell  bend   pulse
        withSub(make("Doom Herald",      B, 2, { 0.65f, 0.35f, 0.60f, 0.00f, 0.00f, 0.00f }, 0.25f, open, 0.45f, 1.3f, -4.5f, 1), 0.70f, 1.5f),
        withSub(make("Fallen Titan",     B, 3, { 0.50f, 0.55f, 0.40f, 0.00f, 0.75f, 0.00f }, 0.35f, open, 0.50f, 1.2f, -8.0f, 2), 0.90f, 2.0f),
        make("Warhorn",                  B, 2, { 0.45f, 0.10f, 0.15f, 0.25f, 0.00f, 0.00f }, 0.10f, 9000, 0.60f, 1.1f, -3.0f, 3),
        withSub(make("March of Iron",    B, 3, { 0.75f, 0.30f, 0.55f, 0.00f, 0.00f, 0.25f }, 0.40f, open, 0.30f, 1.2f, -4.5f, 4), 0.50f, 1.0f),
        make("Dragon's Throat",          B, 3, { 0.60f, 1.00f, 0.30f, 0.15f, 0.40f, 0.00f }, 0.50f, open, 0.35f, 1.3f, -5.5f, 5),
        make("Sun Eater",                B, 3, { 0.85f, 0.20f, 1.00f, 0.75f, 0.00f, 0.00f }, 0.20f, open, 0.50f, 1.5f, -7.0f, 6),
        withSub(make("Last Trumpet",     B, 4, { 0.55f, 0.15f, 0.85f, 0.45f, 0.30f, 0.00f }, 0.10f, open, 0.75f, 1.4f, -9.5f, 7), 0.50f, 3.0f),
        withSub(make("Jackboot",         B, 2, { 0.90f, 0.45f, 0.35f, 0.00f, 0.00f, 0.60f }, 0.60f, open, 0.15f, 1.0f, -2.5f, 8), 0.60f, 0.8f),
        withSub(make("Buried Giant",     B, 3, { 0.20f, 0.65f, 0.10f, 0.10f, 0.50f, 0.00f }, 0.30f, 1800, 0.65f, 1.0f, -6.5f, 9), 1.00f, 2.5f),
        reson(make("Burning Organ", B, 3, { 0.70f, 0.20f, 0.80f, 0.10f, 0.00f, 0.00f }, 0.35f, open, 0.65f, 1.4f, -10.0f, 10), 0.45f, 12),

        // ---- machines ----
        //                                      motor  gears  siren  scrape speed  rust
        shaped(make("Air Raid",          M, 4, { 0.10f, 0.00f, 1.00f, 0.05f, 0.30f, 0.15f }, 0.20f, open, 0.60f, 1.2f, -8.0f, 1), hold),
        shaped(make("Factory Floor",     M, 4, { 0.70f, 0.80f, 0.00f, 0.25f, 0.55f, 0.45f }, 0.25f, open, 0.30f, 1.4f, -6.5f, 2), hold),
        shaped(make("Rust Choir",        M, 4, { 0.25f, 0.10f, 0.15f, 1.00f, 0.15f, 0.70f }, 0.10f, open, 0.70f, 1.6f, -7.5f, 3), hold),
        shaped(make("Idle Engine",       M, 4, { 1.00f, 0.15f, 0.00f, 0.05f, 0.30f, 0.60f }, 0.35f, 5000, 0.20f, 1.0f, -7.0f, 4), hold),
        shaped(make("Spin Up",           M, 3, { 0.80f, 0.55f, 0.40f, 0.15f, 0.55f, 0.35f }, 0.25f, open, 0.25f, 1.2f, 0.5f, 5), rise),
        shaped(make("Red Alert",         M, 4, { 0.15f, 0.20f, 1.00f, 0.10f, 0.30f, 0.20f }, 0.30f, open, 0.45f, 1.3f, -0.5f, 6), rise),
        shaped(make("Assembly Line",     M, 4, { 0.40f, 1.00f, 0.10f, 0.35f, 0.80f, 0.40f }, 0.35f, open, 0.25f, 1.5f, -1.5f, 7), rise),
        withSub(shaped(make("Steel Trap", M, 1, { 0.30f, 1.00f, 0.00f, 0.35f, 0.10f, 0.30f }, 0.40f, open, 0.40f, 1.4f, -0.5f, 8), hit), 0.80f, 1.2f),
        withSub(shaped(make("Press Plate", M, 2, { 0.90f, 0.90f, 0.10f, 0.20f, 0.30f, 0.80f }, 0.55f, open, 0.30f, 1.2f, -2.5f, 9), hit), 0.90f, 1.5f),
        shaped(make("Blackout",          M, 2, { 0.90f, 0.25f, 0.45f, 0.10f, 0.55f, 0.30f }, 0.20f, open, 0.35f, 1.2f, -1.5f, 10), die),
        shaped(make("Reactor Fails",     M, 3, { 0.55f, 0.40f, 1.00f, 0.30f, 0.80f, 0.60f }, 0.35f, open, 0.50f, 1.4f, -7.0f, 11), die),
        shaped(make("Grind to a Halt",   M, 3, { 0.50f, 0.90f, 0.00f, 0.80f, 0.80f, 0.90f }, 0.35f, open, 0.30f, 1.4f, -4.0f, 12), die),

        // ---- the other types, warped ----
        crush(wobble(make("Dead Channel", R, 3, { 0.30f, 0.25f, 0.85f, 0.00f, 0.20f, 0.40f }, 0.15f, open, 0.30f, 1.4f, -0.5f, 11), 0.60f, 6, wVolume), 0.55f),
        shifted(reson(make("Black Siren", R, 4, { 0.67f, 0.90f, 0.70f, 0.00f, 0.30f, 0.50f }, 0.20f, open, 0.45f, 1.3f, -4.0f, 12), 0.18f, 7), 0.15f),
        wobble(withSub(make("Wormquake", D, 3, { 0.40f, 0.30f, 0.90f, 0.20f, 0.60f, 0.40f }, 0.55f, open, 0.10f, 1.2f, -2.5f, 11), 0.60f, 2.0f), 0.65f, 4, wFilter),
        ring(make("Signal Lost",         D, 2, { 0.85f, 0.40f, 0.40f, 0.10f, 0.50f, 0.10f }, 0.20f, open, 0.35f, 1.3f, -4.5f, 12), 0.65f, 0.55f),
        reson(withSub(make("Tin Cathedral", I, 2, { 0.60f, 0.85f, 0.35f, 0.40f, 0.40f, 0.50f }, 0.20f, open, 0.50f, 1.5f, -2.0f, 11), 0.70f, 1.8f), 0.80f, 0),
        crush(make("8-Bit Apocalypse",   I, 2, { 0.90f, 0.80f, 0.10f, 0.55f, 0.50f, 0.60f }, 0.30f, open, 0.20f, 1.3f, 0.0f, 12), 0.70f),
        ring(wobble(make("Drowned Radio", A, 4, { 0.35f, 0.70f, 0.40f, 0.30f, 0.50f, 0.20f }, 0.15f, 6000, 0.55f, 1.4f, -1.0f, 11), 0.50f, 1, wFilter), 0.45f, 0.35f),
        reson(make("Pipe Dream",         A, 4, { 0.15f, 0.25f, 0.90f, 0.10f, 0.60f, 0.10f }, 0.00f, open, 0.70f, 1.6f, -10.0f, 12), 0.85f, 12),
        wobble(arp(make("Broken Arcade", P, 3, { 0.60f, 0.75f, 0.33f, 0.40f, 0.60f, 0.50f }, 0.10f, open, 0.25f, 1.3f, 1.0f, 11), ArpSynth::pulse, ArpPattern::up, 5, 2), 0.35f, 2, wPitch),
        reson(arp(make("Frost Machine",  P, 4, { 0.70f, 0.55f, 0.33f, 0.30f, 0.80f, 0.80f }, 0.05f, open, 0.55f, 1.5f, -7.0f, 12), ArpSynth::glass, ArpPattern::random, 0, 2), 0.55f, 19),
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
    std::array<const char*, numPads> pads;   // pads 1-2 build, 3-4 drop, 5-6 hit, 7-8 atmosphere or arp
    float spaceSize, spaceTone;
    int buildPad;                            // 0-based
    std::array<int, numHits> hitPads;        // -1 = off
    int silence = 0, stutter = 0;            // see silenceInBeats and stutterInBeats
    TapeBuild tapeBuild = TapeBuild::off;
};

inline const std::vector<Kit>& kits()
{
    static const std::vector<Kit> list {
        { "First Omen", { "Ascension", "Backmask", "Abyss", "808 Grave", "Gates of Iron", "Colossus", "Crypt Drone", "Choir of Ash" },
          0.50f, 0.50f, 0, { 4, 2, -1 } },
        { "Breakdown", { "Serrated", "White Gale", "808 Grave", "Trapdoor", "Bonebreak", "Anvil Rite", "Machine Hum", "Dread" },
          0.28f, 0.55f, 0, { 4, 2, -1 } },
        { "Trailer", { "Siren Call", "Ascension", "Leviathan Dive", "Pure Sub", "Colossus", "Collapse", "Dread", "Veil" },
          0.68f, 0.50f, 1, { 4, 3, -1 } },
        { "Haunted", { "Breath In", "Backmask", "Tectonic", "Abyss", "Distant Thunder", "Anvil Rite", "Barrow Wind", "Choir of Ash" },
          0.75f, 0.32f, 1, { 4, 2, -1 } },
        { "Neon Rite", { "Neon Ascent", "Stargate", "808 Grave", "Laser Fall", "Short Fuse", "World Ender", "Nightdrive", "Crystal Spiral" },
          0.45f, 0.65f, 0, { 4, 2, -1 } },
        { "Machine Cult", { "Acid Ritual", "Chainsaw Psalm", "Breakdown Bomb", "Ruined Cathedral", "Scrapyard", "Tomb Door", "Clockwork Curse", "Swarm" },
          0.35f, 0.50f, 0, { 4, 2, -1 } },
        { "Extinction", { "Event Horizon", "Strobe Gale", "Deepest Hell", "Breakdown Bomb", "World Ender", "Tomb Door", "Beneath the Ice", "Last Light" },
          0.62f, 0.45f, 0, { 4, 2, -1 } },
        { "Dead Air", { "Serrated", "Neon Ascent", "Breakdown Bomb", "808 Grave", "Bonebreak", "World Ender", "Machine Hum", "Swarm" },
          0.30f, 0.50f, 0, { 4, 2, -1 }, 3, 2 },
        { "Blockbuster", { "Red Alert", "Event Horizon", "Deepest Hell", "Wormquake", "Doom Herald", "Fallen Titan", "Last Trumpet", "Dread" },
          0.65f, 0.48f, 0, { 4, 2, -1 }, 2, 0 },
        { "Foundry", { "Assembly Line", "Spin Up", "Breakdown Bomb", "Blackout", "Steel Trap", "Press Plate", "Factory Floor", "Rust Choir" },
          0.35f, 0.52f, 0, { 4, 2, -1 } },
        { "Lost Signal", { "Dead Channel", "Black Siren", "Signal Lost", "Wormquake", "Tin Cathedral", "8-Bit Apocalypse", "Drowned Radio", "Broken Arcade" },
          0.45f, 0.45f, 0, { 4, 3, -1 }, 1, 1 },
    };
    return list;
}
} // namespace mage::omen
