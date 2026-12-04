#pragma once
#include "hex/HexDSP.h"
#include <initializer_list>
#include <utility>

namespace mage::hex
{
struct Patch { const char* name; Settings settings; };

// The first one is what the plugin opens with.
inline const std::vector<Patch>& patches()
{
    enum { quarter, eighth, eighthT, sixteenth, sixteenthT, thirtySecond };
    enum { every1, every2, every4, every8, never };
    enum { echoSixteenth, echoEighthT, echoEighth, echoDotted, echoQuarter };
    const auto on = [](std::initializer_list<float> steps, int speed, float amount, float slide, float tone)
    {
        LaneSettings l { true, (int)steps.size(), speed, amount, slide, tone, {} };
        std::copy(steps.begin(), steps.end(), l.steps.begin());
        return l;
    };
    // Curses a preset leaves off wait with a pattern of their own, so switching one on does something.
    const auto make = [&](const char* name, int lock, std::initializer_list<std::pair<Lane, LaneSettings>> lanes, int echoTime = echoDotted)
    {
        Settings s;
        s.lanes = { on({ 1, 1, 0, 1, 1, 0, 1, 0 }, eighth, 1.0f, 0.05f, 0.8f), on({ 0.4f, 0.6f, 0.8f, 0.6f }, quarter, 0.9f, 0.5f, 0.5f),
                    on({ 1, 0, 0, 0 }, eighth, 0.7f, 0.1f, 0.6f), on({ 1, 0, 0, 0, 0, 0, 0 }, sixteenth, 0.7f, 0.1f, 0.5f),
                    on({ 0, 0, 0, 1 }, eighth, 0.8f, 0.05f, 0.4f), on({ 0, 0, 0, 0, 0, 0, 0, 1 }, eighth, 0.7f, 0.1f, 0.5f) };
        for (auto& l : s.lanes) l.on = false;
        for (const auto& l : lanes) s.lanes[l.first] = l.second;
        s.lock = lock;
        s.echoTime = echoTime;
        return Patch { name, s };
    };
    static const std::vector<Patch> all {
        make("Five Against Four", every4, { { chop, on({ 1, 0, 0.75f, 1, 0 }, sixteenth, 1.0f, 0.04f, 0.8f) },
                                            { maw, on({ 0.95f, 0.5f, 0.65f, 0.4f, 0.8f, 0.45f, 0.6f }, eighth, 0.85f, 0.35f, 0.45f) },
                                            { echo, on({ 0, 0, 0, 0, 1 }, quarter, 0.5f, 0.1f, 0.4f) } }),
        make("Wolf Breathing", every2, { { chop, on({ 0.35f, 1, 0.75f, 0.35f }, eighth, 0.6f, 0.6f, 1.0f) },
                                         { maw, on({ 0.25f, 0.5f, 0.75f, 0.95f, 0.6f, 0.35f }, eighth, 1.0f, 0.85f, 0.75f) } }),
        make("Machine Gospel", every2, { { chop, on({ 1, 1, 0, 1, 1, 0, 1, 0 }, sixteenth, 1.0f, 0.02f, 0.6f) },
                                         { rust, on({ 0.9f, 0, 0 }, sixteenth, 0.55f, 0.05f, 0.7f) },
                                         { metal, on({ 0, 0, 0, 0.8f, 0, 0, 0.6f }, sixteenth, 0.7f, 0.05f, 0.62f) } }),
        make("Broken Transmission", every4, { { chop, on({ 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1 }, sixteenth, 1.0f, 0.02f, 0.9f) },
                                              { shatter, on({ 0, 0.6f, 0, 0, 1, 0.35f, 0 }, eighth, 0.85f, 0.03f, 0.45f) },
                                              { maw, on({ 1, 0.6f, 0.75f }, quarter, 0.7f, 0.1f, 0.6f) },
                                              { echo, on({ 0, 0, 0, 0, 0, 0, 1 }, eighth, 0.6f, 0.05f, 0.55f) } }),
        make("Sunken Disco", every1, { { chop, on({ 0, 0.45f, 1, 0.9f }, sixteenth, 0.95f, 0.35f, 1.0f) },
                                       { maw, on({ 0.5f, 0.75f, 0.95f, 0.75f }, eighth, 0.8f, 0.5f, 0.35f) } }),
        make("Triplet Teeth", every4, { { chop, on({ 1, 0, 1, 1, 0 }, sixteenthT, 1.0f, 0.03f, 0.75f) },
                                        { rust, on({ 0, 0, 0.85f, 0 }, eighthT, 0.5f, 0.1f, 0.5f) },
                                        { maw, on({ 0.9f, 0.4f, 0.6f }, eighthT, 0.8f, 0.25f, 0.6f) } }),
        make("Black Strobe", every1, { { chop, on({ 1, 1, 1, 1, 1, 1, 1, 0 }, thirtySecond, 1.0f, 0.0f, 0.55f) } }),
        make("Rust Never Sleeps", every4, { { rust, on({ 0.2f, 0.5f, 0.1f, 0.8f, 0.3f, 0.9f, 0.2f }, eighth, 0.5f, 0.6f, 0.4f) },
                                            { maw, on({ 0.85f, 0.7f, 0.5f, 0.65f, 0.8f }, quarter, 0.9f, 0.7f, 0.3f) } }),
        make("Haunted Radio", every8, { { metal, on({ 0.5f, 0.15f, 0.7f, 0, 0.3f }, quarter, 0.8f, 0.7f, 0.3f) },
                                        { shatter, on({ 0.3f, 0.5f, 0.2f }, eighth, 0.7f, 0.4f, 0.7f) },
                                        { echo, on({ 0, 0, 1 }, quarter, 0.6f, 0.2f, 0.7f) } }, echoQuarter),
        make("Thrown Knives", every4, { { echo, on({ 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0 }, sixteenth, 0.8f, 0.0f, 0.45f) },
                                        { shatter, on({ 0, 0, 0, 0, 0, 0, 0, 0, 0.7f, 0, 0 }, sixteenth, 0.7f, 0.03f, 0.3f) } }),
        make("Slow Eclipse", never, { { maw, on({ 0.95f, 0.8f, 0.65f, 0.5f, 0.4f, 0.5f, 0.65f, 0.8f, 0.9f }, quarter, 1.0f, 1.0f, 0.4f) },
                                      { chop, on({ 1, 0.8f, 0.6f, 0.8f, 1, 0.7f, 0.5f }, eighth, 0.6f, 0.8f, 1.0f) } }),
        make("Every Curse at Once", every8, { { chop, on({ 1, 1, 0, 1, 0 }, sixteenth, 1.0f, 0.03f, 0.85f) },
                                              { maw, on({ 0.95f, 0.55f, 0.7f, 0.45f, 0.8f, 0.5f, 0.65f }, eighth, 0.8f, 0.3f, 0.6f) },
                                              { rust, on({ 0.8f, 0, 0 }, eighth, 0.5f, 0.1f, 0.6f) },
                                              { metal, on({ 0, 0, 0, 0, 0, 0, 0, 0, 0.9f, 0, 0.7f }, sixteenth, 0.65f, 0.05f, 0.55f) },
                                              { shatter, on({ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.8f }, sixteenth, 0.8f, 0.03f, 0.4f) },
                                              { echo, on({ 0, 0, 0, 0, 0, 0, 0, 0, 1 }, eighth, 0.55f, 0.1f, 0.5f) } }),
    };
    return all;
}
} // namespace mage::hex
