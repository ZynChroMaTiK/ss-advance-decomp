#pragma once
#include "Archive/Archive.h"
#include "Archive/EntryType/EntryType.h"
#include "Utility/StringUtils.h"

namespace slade::ssa
{
inline bool flatMap(const ArchiveEntry* entry)
{
    return entry && entry->parent() && entry->parent()->entryAtPath("mod.json") &&
           strutil::endsWithCI(entry->name(), ".udmf");
}
inline vector<Archive::MapDesc> flatMaps(Archive* archive)
{
    vector<Archive::MapDesc> maps;
    if (!archive->entryAtPath("mod.json")) return maps;
    for (const auto& entry : archive->rootDir()->allEntries())
        if (flatMap(entry.get()))
        {
            Archive::MapDesc map;
            map.head=entry;map.end=entry;map.archive=false;map.name=entry->nameNoExt();map.format=MapFormat::UDMF;
            entry->setType(EntryType::mapMarkerType());maps.push_back(map);
        }
    return maps;
}
}
