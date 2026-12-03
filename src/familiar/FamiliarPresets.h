#pragma once
#include "PresetManager.h"

namespace mage::familiar
{
// Layers in order: SUB, GROWL, STRINGS, HAUNT, each { on, level, tone, interval }.
// Intervals: 0 two octaves down, 1 octave down, 2 same, 3 fifth up, 4 octave up, 5 octave and a fifth, 6 two octaves up.
inline std::vector<PresetManager::Factory> factoryPresets()
{
    struct L { int on; float level, tone; int interval; };
    const auto make = [](const char* name, L a, L b, L c, L d, float leash, float hunger, float glide, float linger, float drive, float familiar)
    {
        PresetManager::Factory f { name, {} };
        const char* ids[] = { "sub", "growl", "strings", "haunt" };
        const L layers[] = { a, b, c, d };
        for (int i = 0; i < 4; ++i)
        {
            const juce::String id(ids[i]);
            f.values.push_back({ id + "On", (float)layers[i].on });
            f.values.push_back({ id + "Level", layers[i].level });
            f.values.push_back({ id + "Tone", layers[i].tone });
            f.values.push_back({ id + "Pitch", (float)layers[i].interval });
        }
        for (const auto& v : std::initializer_list<std::pair<const char*, float>> {
                 { "leash", leash }, { "hunger", hunger }, { "glide", glide }, { "linger", linger }, { "drive", drive }, { "familiar", familiar } })
            f.values.push_back({ v.first, v.second });
        return f;
    };
    //                          SUB                     GROWL                   STRINGS                 HAUNT                   leash  hunger glide linger drive  level
    return {
        make("Iron Hound",    { 1, 0.75f, 0.35f, 1 }, { 1, 0.70f, 0.55f, 2 }, { 0, 0.50f, 0.40f, 4 }, { 0, 0.40f, 0.60f, 4 }, 0.80f, 0.60f, 3.0f, 70.0f, 0.35f, -7.5f),
        make("Second Shadow", { 1, 0.55f, 0.20f, 1 }, { 1, 0.50f, 0.30f, 2 }, { 0, 0.50f, 0.30f, 2 }, { 0, 0.40f, 0.30f, 4 }, 1.00f, 0.70f, 2.0f, 50.0f, 0.20f, -3.0f),
        make("Below the Floor", { 1, 0.90f, 0.15f, 1 }, { 0, 0.50f, 0.20f, 2 }, { 0, 0.50f, 0.30f, 4 }, { 0, 0.40f, 0.30f, 4 }, 0.70f, 0.30f, 4.0f, 90.0f, 0.10f, -10.0f),
        make("Cathedral Cat", { 1, 0.45f, 0.10f, 1 }, { 0, 0.50f, 0.20f, 2 }, { 1, 0.80f, 0.70f, 4 }, { 1, 0.35f, 0.05f, 6 }, 0.90f, 0.30f, 12.0f, 1400.0f, 0.10f, -7.0f),
        make("Rust Witch",    { 1, 0.60f, 0.70f, 1 }, { 1, 0.60f, 0.80f, 2 }, { 0, 0.50f, 0.40f, 4 }, { 1, 0.60f, 0.85f, 2 }, 0.80f, 0.80f, 2.0f, 60.0f, 0.70f, -6.5f),
        make("Swarm",         { 0, 0.60f, 0.30f, 1 }, { 1, 0.70f, 0.90f, 4 }, { 1, 0.60f, 0.10f, 4 }, { 0, 0.40f, 0.60f, 6 }, 1.00f, 0.75f, 6.0f, 120.0f, 0.50f, -5.5f),
        make("Grave Bells",   { 1, 0.50f, 0.10f, 1 }, { 0, 0.50f, 0.40f, 2 }, { 1, 0.35f, 0.60f, 4 }, { 1, 0.80f, 0.70f, 4 }, 0.50f, 0.40f, 1.0f, 900.0f, 0.15f, -6.5f),
        make("Night Orchestra", { 1, 0.50f, 0.20f, 1 }, { 1, 0.35f, 0.25f, 2 }, { 1, 0.85f, 0.45f, 4 }, { 0, 0.40f, 0.20f, 6 }, 0.90f, 0.50f, 8.0f, 450.0f, 0.20f, -7.0f),
        make("Prowl",         { 1, 0.65f, 0.50f, 1 }, { 1, 0.75f, 0.45f, 1 }, { 0, 0.50f, 0.30f, 2 }, { 0, 0.40f, 0.60f, 4 }, 0.85f, 0.90f, 90.0f, 160.0f, 0.45f, -7.0f),
        make("Nine Lives",    { 1, 0.45f, 0.20f, 1 }, { 1, 0.40f, 0.35f, 2 }, { 1, 0.70f, 0.80f, 5 }, { 1, 0.45f, 0.40f, 6 }, 0.70f, 0.35f, 20.0f, 3000.0f, 0.25f, -7.5f),
    };
}
} // namespace mage::familiar
