#ifndef SSA_ROOM_PREVIEW_H
#define SSA_ROOM_PREVIEW_H
#include "ssa/map_assets.h"
#include "ssa/texture_assets.h"
#include "ssa/spawn.h"
#include "ssa/actor_assets.h"
#include "ssa/custom_level.h"
#include "ssa/multiplayer_content.h"
#include "ssa/player_limits.h"
/* Loads room-preview/1, map-preview/1..4 and private arena-preview ZIPs, not the final
 * mod package contract. The historical type/API name is retained. Owns decoded
 * copies; no archive pointers or source-file paths survive loading. Zero-init. */
typedef struct SsaRoomPreview {
    SsaMapAssets map;
    SsaTextureAssets textures;
    SsaSpawnMarker start;
    uint16_t heading, palette[256];
    unsigned object_count;
    SsaSpawnObject objects[SSA_ACTOR_STATIC_LIMIT];
    SsaActorImage images[SSA_ACTOR_STATIC_LIMIT];
    unsigned decoration_count;
    SsaActorResource decorations[SSA_ACTOR_STATIC_LIMIT];
    SsaCustomLevel gameplay;
    unsigned loaded;
    /* Private arena-preview ZIP admission, separate from single-player maps.
     * All authored starts are retained for deterministic respawn selection. */
    unsigned arena_player_limit,arena_start_count;
    SsaSpawnMarker arena_starts[16];
    unsigned arena_pickups,arena_pad_count,arena_pickup_schedule;
    SsaSpawnMarker arena_pads[64];
    uint8_t arena_identity[32];
} SsaRoomPreview;
int ssa_room_preview_load(SsaRoomPreview *,const void *,size_t);
int ssa_arena_preview_load(SsaRoomPreview *,const void *,size_t);
/* Full native admission before exposing a sealed, logical ZIP content identity. */
int ssa_arena_preview_content(SsaMultiplayerContent *,const void *,size_t);
/* Private co-op entry admission. Slot0 must retain the original start. All
 * starts need dry/static/non-exit sectors and explicit clearance. Atomic output. */
int ssa_room_preview_coop_starts(const SsaRoomPreview *,SsaSpawnMarker *,unsigned,unsigned exit_sector);
void ssa_room_preview_free(SsaRoomPreview *);
#endif
