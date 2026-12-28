// SSA product surface: shared policy for menus, toolbars and action dispatch.
#pragma once
#include <string_view>

namespace slade::ssa
{
inline bool usefulAction(std::string_view id)
{
    for (auto prefix : {"arch_clean_", "arch_check_iwad", "arch_check_zdoom", "arch_zdtextures_",
                        "arch_audio_convert", "arch_scripts_", "mapw_script", "scrm_", "txed_", "anim_", "swch_"})
        if (id.substr(0, std::string_view(prefix).size()) == prefix) return false;
    for (auto excluded : {
        "aman_newarchive", "aman_newmap", "arch_buildarchive", "arch_texeditor", "arch_run", "arch_quick_run",
        "arch_script", "arch_entry_script", "arch_replace_maps", "arch_map_opendb2", "main_runscript", "main_setbra",
        "main_updatecheck", "main_onlinedocs", "mapw_setbra", "mapw_run_map", "mapw_quick_run_map", "mapw_run_map_here",
        "mapw_runscript", "mapw_convert", "mapw_rename", "mapw_showscripteditor", "mapw_line_changespecial",
        "mapw_line_tagedit", "mapw_sector_changespecial", "mapw_thing_light_previews",
        "arch_gfx_addptable", "arch_gfx_addtexturex", "arch_gfx_offsets", "arch_gfx_offsetpaste",
        "arch_gfx_convert", "arch_gfx_colourise", "arch_gfx_tint", "arch_gfx_pngopt",
        "pgfx_convert", "pgfx_alph", "pgfx_trns", "pgfx_pngopt", "pgfx_offsetcopy", "pgfx_offsetpaste",
        "pgfx_colourise", "pgfx_tint"})
        if (id == excluded) return false;
    return true;
}
}
