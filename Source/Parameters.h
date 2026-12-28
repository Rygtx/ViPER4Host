#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace sakura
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
struct Preset
{
    juce::String name;
    Values values;
};

extern const std::array<Definition, numKeys> defs;
const std::vector<Preset>& presets();
State::ParameterLayout makeLayout();
void setValue(State&, Key, float);
void applyPreset(State&, int index);
int matchingPreset(const Values&);
}
