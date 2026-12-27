#pragma once
#include <array>
#include <algorithm>
#include <atomic>
#include <cmath>

namespace pm
{
enum Key
{
    gain,
    bass,
    middle,
    treble,
    presence,
    depth,
    master,
    tight,
    flesh,
    guts,
    teeth,
    viscosity,
    damping,
    channel,
    rectifier,
    power,
    inputTrim,
    outputTrim,
    bypass,
    dynamicTight,
    quality,
    gateOn,
    threshold,
    attack,
    hold,
    release,
    boostOn,
    boostType,
    drive,
    tone,
    level,
    cabMode,
    cabType,
    micA,
    positionA,
    distanceA,
    micB,
    positionB,
    distanceB,
    blend,
    eqOn,
    lowCut,
    highCut,
    oversamplingEnabled,
    count
};
using Values = std::array<float, count>;
struct Spec
{
    const char *id, *name;
    float initial, min, max, step, skew;
    const char *unit, *menu = nullptr;
    bool boolean = false;
};
inline constexpr Spec specs[] = {
    {"gain", "Gain", 6, 0, 10, 0.1f, 1, ""},
    {"bass", "Bass", 5.5f, 0, 10, 0.1f, 1, ""},
    {"middle", "Middle", 3.8f, 0, 10, 0.1f, 1, ""},
    {"treble", "Treble", 5.8f, 0, 10, 0.1f, 1, ""},
    {"presence", "Presence", 5.5f, 0, 10, 0.1f, 1, ""},
    {"depth", "Depth", 7, 0, 10, 0.1f, 1, ""},
    {"master", "Master", 4, 0, 10, 0.1f, 1, ""},
    {"tight", "Tight", 7.5f, 0, 10, 0.1f, 1, ""},
    {"flesh", "Flesh", 7.5f, 0, 10, 0.1f, 1, ""},
    {"guts", "Guts", 6.5f, 0, 10, 0.1f, 1, ""},
    {"teeth", "Teeth", 7, 0, 10, 0.1f, 1, ""},
    {"viscosity", "Viscosity", 5.5f, 0, 10, 0.1f, 1, ""},
    {"damping", "Damping", 8, 0, 10, 0.1f, 1, ""},
    {"channel", "Channel", 0, 0, 2, 1, 1, "", "PARASITE|ANOMALY|EXCISION"},
    {"rectifier", "Rectifier", 0, 0, 1, 1, 1, "", "DIODE|TUBE"},
    {"power", "Power", 2, 0, 2, 1, 1, "", "50 W|100 W|150 W"},
    {"inputTrim", "Input Trim", 0, -24, 24, 0.1f, 1, "dB"},
    {"outputTrim", "Output Trim", 0, -36, 12, 0.1f, 1, "dB"},
    {"bypass", "Bypass", 0, 0, 1, 1, 1, "", nullptr, true},
    {"dynamicTight", "Dynamic Tight", 0, 0, 1, 1, 1, "", nullptr, true},
    {"quality", "Oversampling", 0, 0, 1, 1, 1, "", "4x|8x"},
    {"gateOn", "Gate Enabled", 0, 0, 1, 1, 1, "", nullptr, true},
    {"threshold", "Gate Threshold", -55, -90, -15, 0.1f, 1, "dB"},
    {"attack", "Gate Attack", 0.5f, 0.1f, 20, 0.1f, 0.45f, "ms"},
    {"hold", "Gate Hold", 32, 0, 250, 1, 1, "ms"},
    {"release", "Gate Release", 75, 5, 600, 1, 0.5f, "ms"},
    {"boostOn", "Inoculator Enabled", 1, 0, 1, 1, 1, "", nullptr, true},
    {"boostType", "Inoculator Mode", 1, 0, 2, 1, 1, "", "CLASSIC|MODERN|SERRATED"},
    {"drive", "Inoculator Drive", 0.5f, 0, 10, 0.1f, 1, ""},
    {"tone", "Inoculator Tone", 5.5f, 0, 10, 0.1f, 1, ""},
    {"level", "Inoculator Level", 8.5f, 0, 10, 0.1f, 1, ""},
    {"cabMode", "Cabinet Mode", 0, 0, 2, 1, 1, "", "BUILT-IN|USER IR|BYPASS"},
    {"cabType", "Cabinet Model", 0, 0, 3, 1, 1, "", "PARASITE OS 412|ANOMALY OS 412|HYBRID OS 412|EXCISION 412"},
    {"micA", "Mic A", 0, 0, 3, 1, 1, "", "D57|D421|R121|D906"},
    {"positionA", "Mic A Position", 3, 0, 10, 0.1f, 1, ""},
    {"distanceA", "Mic A Distance", 1, 0, 10, 0.1f, 1, ""},
    {"micB", "Mic B", 1, 0, 3, 1, 1, "", "D57|D421|R121|D906"},
    {"positionB", "Mic B Position", 5, 0, 10, 0.1f, 1, ""},
    {"distanceB", "Mic B Distance", 2, 0, 10, 0.1f, 1, ""},
    {"blend", "Mic Blend", 40, 0, 100, 1, 1, "% B"},
    {"eqOn", "Post EQ Enabled", 1, 0, 1, 1, 1, "", nullptr, true},
    {"lowCut", "Low Cut", 65, 20, 400, 1, 0.5f, "Hz"},
    {"highCut", "High Cut", 9500, 2500, 20000, 10, 0.65f, "Hz"},
    {"oversamplingEnabled", "Oversampling Enabled", 0, 0, 1, 1, 1, "", nullptr, true},
};
static_assert(std::size(specs) == count);
inline Values defaults()
{
    Values v{};
    for (int i = 0; i < count; ++i)
        v[i] = specs[i].initial;
    return v;
}
inline float growth(const Values& v)
{
    return std::clamp(3 * v[gain] + 2.5f * v[flesh] + 2 * v[viscosity] + 1.5f * v[guts] + v[teeth], 0.f, 100.f);
}
inline int stage(float g)
{
    return std::clamp(int(g / 20), 0, 4);
}
struct Display
{
    std::atomic<float> input{}, output{}, hit{}, sustain{}, opening{};
    std::atomic<int> motion{1}, preset{0};
    std::atomic<unsigned> restored{};
};
} // namespace pm
