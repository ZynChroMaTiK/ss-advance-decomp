#ifndef SSA_MULTIPLAYER_CONTENT_H
#define SSA_MULTIPLAYER_CONTENT_H
#include <stddef.h>
#include <stdint.h>
/* Opt-in content agreement. Original arena transport stays unchanged.
 * Custom arena previews use mode2; co-op remains unsupported. */
enum {SSA_MP_CONTENT_VERSION=1,SSA_MP_ORIGINAL_ARENA=1,SSA_MP_CUSTOM_ARENA=2,SSA_MP_CUSTOM_MAP_SLOT=16,SSA_MP_CONTENT_BYTES=48,
      SSA_MP_GRAPHICS=1,SSA_MP_XM=2,SSA_MP_SOUNDS=4,SSA_MP_DECALS=8,SSA_MP_MAP=16,SSA_MP_ARENA_ITEMS=32};
#define SSA_ARENA_CONTENT_DOMAIN UINT32_C(0x4d4f4401)
typedef struct SsaMultiplayerContent {
    uint32_t version,mode,capabilities;
    uint8_t identity[32]; /* Native-validated package or arena-preview content identity. */
    uint32_t player_limit; /* Wire offset12: zero for mode1; 1..16 for mode2. */
} SsaMultiplayerContent;
/* Fixed little-endian values and exact length; offset12 depends on mode. Atomic failure. */
int ssa_multiplayer_content_encode(const SsaMultiplayerContent *,void *,size_t);
int ssa_multiplayer_content_decode(SsaMultiplayerContent *,const void *,size_t);
#endif
