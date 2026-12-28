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

}
