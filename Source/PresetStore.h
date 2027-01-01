#pragma once
#include "Processor.h"
#include <algorithm>

namespace viperhost
{
// The three front ends share files, but each instance has its own current sound.
// Only files discovered in this directory are eligible for library operations.
struct PresetStore
{
    using File = juce::File;
    using String = juce::String;
    static constexpr auto extension = ".v4hpreset";
    File directory = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("ViPER4Host/Presets");
    juce::Array<File> entries;
    juce::StringArray favourites;

    static bool validName(const String& title)
    {
        if (title.isEmpty() || title.length()>64 || title.endsWithChar('.') || title.containsAnyOf("\\/:*?\"<>|"))
            return false;
        for (auto c : title)
            if (c<32) return false;
        const auto base = title.upToFirstOccurrenceOf(".",false,false).trimEnd().toUpperCase();
        if (base=="CON" || base=="NUL" || base=="AUX" || base=="PRN" || base=="CONIN$" || base=="CONOUT$")
            return false;
        return !(base.length()==4 && (base.startsWith("COM") || base.startsWith("LPT"))
                 && String(u8"0123456789¹²³").containsChar(base[3]));
    }
    File named(const String& title) const { return directory.getChildFile(title+extension); }
    File current(const String& title) const
    {
        if (title.isEmpty()) return {};
        for (const auto& file : entries)
            if (file.getFileNameWithoutExtension().equalsIgnoreCase(title)) return file;
        return {};
    }
    File neighbour(const String& title,int direction) const
    {
        if (entries.isEmpty()) return {};
        const int index = entries.indexOf(current(title));
        const int start = index<0 && direction<0 ? 0 : index;
        return entries[(start+direction+entries.size())%entries.size()];
    }
    String copyName(const File& source) const
    {
        const auto base = source.getFileNameWithoutExtension();
        for (int number=2;; ++number)
        {
            const auto suffix = " ("+String(number)+")";
            const auto title = base.substring(0,64-suffix.length())+suffix;
            if (!named(title).exists()) return title;
        }
    }
    File indexFile() const { return directory.getChildFile("Favorites.txt"); }
    bool favourite(const File& file) const { return favourites.contains(file.getFileNameWithoutExtension(),true); }
    void refresh()
    {
        favourites = juce::StringArray::fromLines(indexFile().loadFileAsString());
        favourites.removeEmptyStrings();
        entries = directory.findChildFiles(File::findFiles,false,String("*")+extension);
        entries.removeIf([](const File& file){ return file.getFileNameWithoutExtension().isEmpty(); });
        std::sort(entries.begin(),entries.end(),[](const File& a,const File& b)
        {
            return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension())<0;
        });
        std::stable_partition(entries.begin(),entries.end(),[this](const File& f){ return favourite(f); });
    }

    // Re-read the index under the writer lock, even if the panel was already
    // open when another instance pinned a preset. Never rewrite the sound.
    template<class Operation>
    String edit(Operation operation)
    {
        juce::InterProcessLock lock("ViPER4Host-PresetLibrary");
        if (!lock.enter(250)) return "preset.busy";
        refresh();
        const auto before = favourites;
        if (auto error = operation(); error.isNotEmpty()) return error;
        if (before!=favourites && !writeFavourites()) return "preset.favouritesFailed";
        return {};
    }
    bool writeFavourites() const
    {
        juce::TemporaryFile temp(indexFile());
        {
            juce::FileOutputStream out(temp.getFile());
            if (!out.openedOk() || !out.writeText(favourites.joinIntoString("\n"),false,false,"\n")) return false;
            out.flush();
            if (out.getStatus().failed()) return false;
        }
        return temp.overwriteTargetFileWithTemporary();
    }
    String toggle(const File& file)
    {
        return edit([&]() -> String
        {
            if (!entries.contains(file)) return "preset.notFound";
            const auto title = file.getFileNameWithoutExtension();
            if (favourite(file)) favourites.removeString(title,true);
            else favourites.add(title);
            return {};
        });
    }
    enum class Operation { rename, copy, erase };
    String manage(Processor& processor,Operation op,const File& source,PresetVersion version,const String& title)
    {
        return edit([&]() -> String
        {
            if (!entries.contains(source)) return "preset.notFound";
            if (PresetVersion::read(source)!=version) return "preset.changed";
            const auto old = source.getFileNameWithoutExtension();
            if (op==Operation::erase)
            {
                if (!source.deleteFile()) return "preset.deleteFailed";
                favourites.removeString(old,true);
                processor.renameCurrentPreset(old,{});
                return {};
            }
            if (!validName(title)) return "preset.invalidName";
            const auto target = named(title);
            if (target.exists() && (op==Operation::copy || target!=source)) return "preset.nameTaken";
            if (op==Operation::copy)
                return source.copyFileTo(target) ? String() : String("preset.copyFailed");
            if (!source.moveFileTo(target)) return "preset.renameFailed";
            if (favourite(source))
            {
                favourites.removeString(old,true);
                favourites.add(title);
            }
            processor.renameCurrentPreset(old,title);
            return {};
        });
    }
};
}
