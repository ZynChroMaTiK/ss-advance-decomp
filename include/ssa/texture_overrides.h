#ifndef SSA_TEXTURE_OVERRIDES_H
#define SSA_TEXTURE_OVERRIDES_H
#include "ssa/native_game.h"
typedef struct SsaTextureOverrideRecord {
    uint16_t index,width,height;char name[8];const uint8_t *pixels;
} SsaTextureOverrideRecord;
typedef struct SsaTextureOverrides {
    uint8_t *storage;size_t size;unsigned family,count,loaded;
    SsaTextureOverrideRecord records[121];
} SsaTextureOverrides;
/* Zero-init, owned immutable package. Validates pinned ROM, original dimensions,
 * palette, names and mip layout before publishing. No ROM writes. */
int ssa_texture_overrides_load(SsaTextureOverrides *,const void *,size_t,const uint8_t *rom,size_t);
void ssa_texture_overrides_free(SsaTextureOverrides *);
/* Before FIRST simulation/draw only. All records validate before pixel copies;
 * image metadata/pointers and original indices remain stable. 1 applied,
 * 0 other level family, -1 invalid/busy. Campaign gameplay is unchanged. */
int ssa_texture_overrides_apply(const SsaTextureOverrides *,SsaNativeGame *);
#endif
