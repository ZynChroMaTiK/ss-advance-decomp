#ifndef SSA_RUNTIME_MOD_H
#define SSA_RUNTIME_MOD_H
#include "ssa/campaign_preview.h"
#include "ssa/texture_overrides.h"
#include "ssa/graphics_overrides.h"
#include "ssa/music_replacements.h"
#include "ssa/multiplayer_content.h"
enum {SSA_MOD_CAMPAIGN=1,SSA_MOD_TEXTURES=2,SSA_MOD_GRAPHICS=3,SSA_MOD_ARENA=4,SSA_MOD_MAX_BYTES=65*1024*1024};
/* Zero-init; owns validated consumer storage. Stable after beginning gameplay.
 * No extraction, runtime source graph, executable code, or network access.
 * To transfer a consumer, move its struct then zero the source before free. */
typedef struct SsaRuntimeMod {
    SsaGraphicsOverrides graphics;
    unsigned kind;char id[49],release[21],title[128];uint8_t identity[32];
    unsigned static_sprites,masked_portals,xm_music,presentation,gameplay,movers,switches,architecture,decal_art,sector_tree,teleports,wide_coordinates,events,decorations;
    unsigned combined_graphics;
    SsaCampaignPreview campaign;SsaTextureOverrides textures;
    unsigned original_xm,has_graphics,event_music;
    SsaMusicReplacements music_replacements;
    unsigned original_sounds,campaign_sounds,ambient_emitters;
    SsaSoundBank sound_replacements;
    uint8_t *arena_storage;size_t arena_size;unsigned arena_items;
    SsaMultiplayerContent arena_content;
} SsaRuntimeMod;
/* Atomic failure, including hash/ROM/capability/consumer admission.
 * v1 retains raw content.zip identity; flat v2 binds sorted logical files.
 * Existing consumer checks remain mandatory for both versions. */
int ssa_runtime_mod_load(SsaRuntimeMod *,const void *,size_t,const uint8_t *rom,size_t);
int ssa_runtime_mod_load_controlled(SsaRuntimeMod *,const void *,size_t,const uint8_t *rom,size_t,const SsaLoadControl *);
void ssa_runtime_mod_free(SsaRuntimeMod *);
/* Fully admitted original replacement packs or single-arena packages. No campaigns/legacy wall
 * packages or implicit enabled-mod stack. No effect on single-player identity. */
int ssa_runtime_mod_multiplayer_content(const SsaRuntimeMod *,SsaMultiplayerContent *);
#endif
