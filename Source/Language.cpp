#include "Language.h"
#include <ViPER4HostLanguages.h>

namespace viperhost::style
{
const int languageCount = ViPER4HostLanguages::namedResourceListSize;

static Dictionary readDictionary(const char* resource)
{
    int size = 0;
    const auto* data = ViPER4HostLanguages::getNamedResource(resource,size);
    const auto json = juce::JSON::parse(juce::String::fromUTF8(data,size));
    Dictionary entries;
    if (const auto* object = json.getDynamicObject())
    {
        const auto& properties = object->getProperties();
        entries.reserve(properties.size());
        for (const auto& [name,value] : properties)
        {
            if (!value.isString()) continue;
            auto text = value.toString();
            if (text.isNotEmpty()) entries.emplace(name.toString(),std::move(text));
        }
    }
    jassert(!entries.empty());
    return entries;
}

const Dictionary& translations(int language)
{
    static const auto languages = []
    {
        std::array<Dictionary,languageCount> result;
        for (int i=0; i<languageCount; ++i)
            result[i] = readDictionary(ViPER4HostLanguages::namedResourceList[i]);
        return result;
    }();
    return languages[juce::isPositiveAndBelow(language,languageCount) ? language : 0];
}

// Each editor selects its own language. Never change JUCE's global translations in a host.
juce::String translate(int language, const juce::String& key)
{
    if (key.isEmpty()) return {};
    const auto& entries = translations(language);
    if (const auto it = entries.find(key); it != entries.end()) return it->second;
    if (language != 0) return translate(0,key);
    return key; // Numeric labels and model names pass through unchanged.
}
}
