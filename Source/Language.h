#pragma once
#include <juce_core/juce_core.h>
#include <unordered_map>

namespace viperhost::style
{
extern const int languageCount;
using Dictionary = std::unordered_map<juce::String,juce::String>;

const Dictionary& translations(int language);
juce::String translate(int language, const juce::String& key);
}
