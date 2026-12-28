#pragma once
#include "SLADEMap/SLADEMap.h"
#include "SLADEMap/MapObject/MapObject.h"
#include "Utility/StringUtils.h"
#include <wx/utils.h>

namespace slade::ssa
{
inline bool identityMap(const MapObject* object)
{
    return object && ((object->parentMap() && strutil::equalCI(object->parentMap()->udmfNamespace(),"SSA")) || object->hasProp("user_ssa_id"));
}
inline string freshIdentity()
{
    static unsigned serial=0;
    return fmt::format("ssa-{}-{}",wxGetUTCTimeUSec().GetValue(),++serial);
}
inline void ensureIdentity(MapObject* object)
{
    if(!object->hasProp("user_ssa_id") || object->stringProperty("user_ssa_id").empty())
        object->setStringProperty("user_ssa_id",freshIdentity());
}
// Only merges inherit aliases. Copies retain their own target identity (or get
// a fresh one); undo restores ordinary property backups, including merge aliases.
inline void mergeIdentity(MapObject* keep,MapObject* removed)
{
    if(!identityMap(keep) || keep==removed)return;
    ensureIdentity(keep);ensureIdentity(removed);
    auto id=removed->stringProperty("user_ssa_id");
    auto aliases=keep->stringProperty("user_ssa_aliases")+fmt::format("{}:{}",id.size(),id)+removed->stringProperty("user_ssa_aliases");
    keep->setStringProperty("user_ssa_aliases",aliases);
}
}
