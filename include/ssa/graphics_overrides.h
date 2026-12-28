#ifndef SSA_GRAPHICS_OVERRIDES_H
#define SSA_GRAPHICS_OVERRIDES_H
#include <stddef.h>
#include <stdint.h>
struct SsaNativeGame;struct SsaMenu;struct SsaMapView;struct SsaNetricsa;struct SsaCampaignScreen;
typedef struct SsaGraphicsRecord {unsigned kind,a,b,width,height;size_t size;const uint8_t *pixels;} SsaGraphicsRecord;
typedef struct SsaGraphicsOverrides {uint8_t *storage;SsaGraphicsRecord *records;unsigned count,decals;size_t size;} SsaGraphicsOverrides;
/* Owned, immutable after bounded native validation. No arbitrary ROM offsets.
 * Fixed dimensions, origins, animation layout and palettes remain original. */
int ssa_graphics_overrides_load(SsaGraphicsOverrides *,const void *,size_t,const uint8_t *,size_t);
void ssa_graphics_overrides_free(SsaGraphicsOverrides *);
/* Combine already validated layers, later targets win. Deep owned copy,
 * bounded to4096 targets/64MiB; failure leaves destination untouched. */
int ssa_graphics_overrides_merge(SsaGraphicsOverrides *,const SsaGraphicsOverrides *);
/* Egypt/Rome coverage bits. Shared actors/sprites/UI cover both families. */
unsigned ssa_graphics_overrides_family_mask(const SsaGraphicsOverrides *);
int ssa_graphics_overrides_apply(const SsaGraphicsOverrides *,struct SsaNativeGame *);
/* Explicit matched-pack path, before arena tick0. Ordinary apply still rejects
 * arenas. Caller must require full multiplayer content agreement before play. */
int ssa_graphics_overrides_apply_arena(const SsaGraphicsOverrides *,struct SsaNativeGame *);
void ssa_graphics_overrides_menu(const SsaGraphicsOverrides *,struct SsaMenu *);
void ssa_graphics_overrides_map(const SsaGraphicsOverrides *,struct SsaMapView *);
void ssa_graphics_overrides_netricsa(const SsaGraphicsOverrides *,struct SsaNetricsa *);
void ssa_graphics_overrides_story(const SsaGraphicsOverrides *,struct SsaCampaignScreen *);
#endif
