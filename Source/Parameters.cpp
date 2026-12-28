#include "Parameters.h"

namespace sakura
{
const std::array<Definition, numKeys> defs {{
    #define SWITCH(k,n,l) {Definition::toggle,#k,n,l,0,1,1,0,"",""},
    #define CHOICE(k,n,l,c,d) {Definition::choice,#k,n,l,0,0,1,d,"",c},
    #define KNOB(k,n,l,a,b,s,d,u) {Definition::knob,#k,n,l,a,b,s,d,u,""},
    #include "ParameterList.inc"
    #undef SWITCH
    #undef CHOICE
    #undef KNOB
}};

juce::String Definition::format(float value) const
{
    const int digits = step >= 1 ? 0 : (step >= 0.1f ? 1 : 2);
    return juce::String(std::abs(value) < 0.5f * step ? 0.0f : value, digits) + unit;
}

State::ParameterLayout makeLayout()
{
    State::ParameterLayout layout;
    for (const auto& d : defs)
    {
        const juce::ParameterID id { d.id, 1 };
        if (d.kind == Definition::toggle)
            layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, false));
        else if (d.kind == Definition::choice)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name,
                juce::StringArray::fromTokens(d.items, "|", ""), (int) d.initial));
        else
        {
            juce::NormalisableRange<float> range(d.min, d.max, d.step);
            if (&d == &defs[filterFreq])
                range.setSkewForCentre(1000.0f);
            auto attributes = juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([&d](float v, int) { return d.format(v); })
                .withValueFromStringFunction([](const juce::String& s) { return s.getFloatValue(); });
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, d.name, range, d.initial, attributes));
        }
    }
    return layout;
}

void setValue(State& state, Key key, float value)
{
    auto* param = state.getParameter(defs[key].id);
    const auto normalised = param->convertTo0to1(value);
    if (std::abs(param->getValue() - normalised) < 1.0e-6f)
        return;
    param->beginChangeGesture();
    param->setValueNotifyingHost(normalised);
    param->endChangeGesture();
}

struct Setting { Key key; float value; };

static Preset makePreset(const char* name, std::initializer_list<Setting> changes)
{
    Preset p { juce::String::fromUTF8(name), {} };
    for (int i = 0; i < numKeys; ++i)
        p.values[i] = defs[i].initial;
    for (auto [key, value] : changes)
        p.values[key] = value;
    return p;
}

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> bank {
        makePreset("原声  ·  Original", {}),
        makePreset("樱花汽水  ·  Pop", { {bassOn,1}, {bassGain,0.8f}, {clarityOn,1},
            {clarityGain,0.2f}, {tubeOn,1}, {tubeMix,16}, {output,-2} }),
        makePreset("晴空人声  ·  Vocal", { {clarityOn,1}, {clarityMode,1}, {clarityGain,0.5f},
            {eqOn,1}, {eq62,-2}, {eq250,-1}, {eq1k,1}, {eq2k,2.5f}, {eq4k,1.5f}, {output,-2} }),
        makePreset("深海低音  ·  Bass", { {bassOn,1}, {bassGain,2.2f}, {bassFreq,72},
            {psyOn,1}, {psyIntensity,24}, {psyOriginal,95}, {output,-4} }),
        makePreset("星夜剧场  ·  Cinema", { {imageOn,1}, {highWidth,135}, {midWidth,120},
            {reverbOn,1}, {room,61}, {wet,18}, {output,-2} }),
        makePreset("午后唱片  ·  Warm", { {tubeOn,1}, {tubeType,1}, {tubeDrive,60}, {tubeMix,48},
            {cureOn,1}, {curePreset,0}, {output,-1} }),
        makePreset("晚安电台  ·  Night", { {fetOn,1}, {fetThreshold,-22}, {fetRatio,4},
            {lufsOn,1}, {target,-21}, {ceiling,-3}, {output,-2} })
    };
    return bank;
}

void applyPreset(State& state, int index)
{
    if (!juce::isPositiveAndBelow(index, (int) presets().size())) return;
    const auto& values = presets()[(size_t) index].values;
    // Keep host bypass independent of preset selection.
    for (int i = 1; i < numKeys; ++i)
        setValue(state, (Key) i, values[i]);
}

int matchingPreset(const Values& values)
{
    int index = 0;
    for (const auto& preset : presets())
    {
        if (std::equal(values.begin() + 1, values.end(), preset.values.begin() + 1,
                       [](float a, float b) { return std::abs(a - b) < 0.001f; }))
            return index;
        ++index;
    }
    return -1;
}
}
