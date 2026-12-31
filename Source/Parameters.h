#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <optional>

namespace viperhost
{
enum Key
{
    #define SWITCH(key, ...) key,
    #define KNOB(key, ...) key,
    #define CHOICE(key, ...) key,
    #include "ParameterList.inc"
    #undef SWITCH
    #undef KNOB
    #undef CHOICE
    numKeys
};

struct Definition
{
    enum Kind { toggle, knob, choice } kind;
    const char* id;
    const char* name;
    const char* label;
    float min, max, step, initial;
    const char* unit;
    const char* items;
    juce::String format(float value) const;
};

using State = juce::AudioProcessorValueTreeState;
using Values = std::array<float, numKeys>;
extern const std::array<Definition, numKeys> defs;
constexpr Key offsetKey(Key base, int offset) { return static_cast<Key>(base + offset); }
struct GraphicBank { Key start; int size; };
constexpr GraphicBank graphicBanks[] {{eq31,10}, {eq15_1,15}, {eq25_1,25}, {eq31_1,31}};
constexpr bool graphicGain(Key k) { return (k >= eq31 && k <= eq16k) || (k >= eq15_1 && k <= eq31_31); }
constexpr Key dynamicStart[] {filterType,dyn2Type,dyn3Type,dyn4Type,dyn5Type,dyn6Type,dyn7Type,dyn8Type,dyn9Type,dyn10Type};
constexpr Key dynamicKey(int band, Key original) { return offsetKey(dynamicStart[band], original-filterType); }
constexpr bool dynamicField(Key k, Key original)
{
    return k == original || (k >= dyn2Type && k <= dyn10Release && (k-dyn2Type)%7 == original-filterType);
}
struct CompressorKeys
{
    Key threshold, ratio, attack, release, options;
    constexpr Key field(Key original) const { return offsetKey(options,original-fetKnee); }
    constexpr Key enabled() const { return offsetKey(ratio,-1); }
};
constexpr CompressorKeys fetKeys {fetThreshold,fetRatio,fetAttack,fetRelease,fetKnee};
constexpr CompressorKeys multiKeys[] {
    {lowThreshold,compLowRatio,compLowAttack,compLowRelease,compLowKnee},
    {lowMidThreshold,compLowMidRatio,compLowMidAttack,compLowMidRelease,compLowMidKnee},
    {midThreshold,compMidRatio,compMidAttack,compMidRelease,compMidKnee},
    {highMidThreshold,compHighMidRatio,compHighMidAttack,compHighMidRelease,compHighMidKnee},
    {highThreshold,compHighRatio,compHighAttack,compHighRelease,compHighKnee}
};
constexpr int bandIndex(int count,int band) { return count == 3 ? 2*band : band; }
constexpr Key crossoverKey(int count,int i) { return offsetKey(count == 3 ? split3a : split5a,i); }
inline float crossover(const Values& v,int count,int i)
{
    float hz = v[crossoverKey(count,0)];
    for (int n=1; n<=i; ++n) hz = std::max(hz+1,v[crossoverKey(count,n)]);
    return hz;
}
// MultiBiquad uses Q for peaks and shelf slope S for shelves. At +/-12 dB,
// (A + 1/A) * (1/S - 1) + 2 stays positive through S = 5.0 (0.1 steps).
// The envelope can still be at 12 dB immediately after a parameter change.
inline float maxFilterQ(int shape) { return shape == 0 ? defs[filterQ].max : 5.0f; }
enum class InputRange { clamp, reject };
std::optional<float> parseValue(Key, juce::String, InputRange = InputRange::clamp);
State::ParameterLayout makeLayout();
void setValue(State&, Key, float);
}
