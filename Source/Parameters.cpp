#include "Parameters.h"
#include "Language.h"

namespace viperhost
{
const std::array<Definition, numKeys> defs {{
    #define SWITCH(k,n,l,...) {Definition::toggle,#k,n,l,0,1,1,float{__VA_ARGS__},"",""},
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

std::optional<float> parseValue(Key key, juce::String text, InputRange range)
{
    const auto& d = defs[key];
    text = text.trim().replaceCharacter(',', '.').replaceCharacter(0x2212, '-').replaceCharacter(0xff1a, ':');
    if (key == diffLP)
        for (int language=0; language<style::languageCount; ++language)
            if (text.equalsIgnoreCase(style::translate(language,"state.off"))) return 0.0f;

    float scale = 1.0f;
    if (key == pan && (text.startsWithIgnoreCase("L") || text.startsWithIgnoreCase("R")))
    {
        if (text.startsWithIgnoreCase("L")) scale = -1.0f;
        text = text.substring(1).trimStart();
        if (text.startsWithChar('-') || text.startsWithChar('+')) return {};
    }
    const auto numeric = text.initialSectionContainingOnly("+-0123456789.");
    const auto digits = numeric.trimCharactersAtStart("+-");
    if (numeric.length() - digits.length() > 1 || !digits.containsAnyOf("0123456789")
        || !digits.containsOnly("0123456789.") || digits.retainCharacters(".").length() > 1)
        return {};
    const auto suffix = text.substring(numeric.length()).trim().toLowerCase();
    const auto unit = juce::String(d.unit).trim().toLowerCase();
    if (unit == "hz" && (suffix == "k" || suffix == "khz")) scale = 1000.0f;
    else if (unit == "ms" && suffix == "s") scale = 1000.0f;
    else if (unit == "s" && suffix == "ms") scale = 0.001f;
    else if (suffix.isNotEmpty() && suffix != unit
             && !(unit == ":1" && suffix.startsWithChar(':') && suffix.substring(1).trim() == "1"))
        return {};
    const float value = numeric.getFloatValue() * scale;
    if (!std::isfinite(value)) return {};
    if (range == InputRange::reject && (value < d.min || value > d.max)) return {};
    return juce::jlimit(d.min, d.max, value);
}

namespace
{
struct NumericParameter final : juce::AudioParameterFloat
{
    NumericParameter(Key k, const juce::ParameterID& id, juce::NormalisableRange<float> range)
        : AudioParameterFloat(id,defs[k].name,range,defs[k].initial,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                [k](float v,int) { return defs[k].format(v); })), key(k) {}

    float getValueForText(const juce::String& text) const override
    {
        return convertTo0to1(parseValue(key,text).value_or(get()));
    }

    // VST3 requires both the discrete flag and the step count. Keep 2..5 in saved states.
    bool isDiscrete() const override { return key == psyOrder; }
    int getNumSteps() const override
    {
        return isDiscrete() ? RangedAudioParameter::getNumSteps() : AudioProcessorParameter::getNumSteps();
    }

    const Key key;
};
}

State::ParameterLayout makeLayout()
{
    State::ParameterLayout layout;
    for (int i=0; i<numKeys; ++i)
    {
        const auto key = static_cast<Key>(i);
        const auto& d = defs[key];
        const juce::ParameterID id { d.id, 1 };
        if (d.kind == Definition::toggle)
            layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, d.initial != 0));
        else if (d.kind == Definition::choice)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name,
                juce::StringArray::fromTokens(d.items, "|", ""), (int) d.initial));
        else
        {
            juce::NormalisableRange<float> range(d.min, d.max, d.step);
            if (dynamicField(key,filterFreq))
                range.setSkewForCentre(1000.0f);
            layout.add(std::make_unique<NumericParameter>(key,id,range));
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
