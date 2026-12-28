#ifndef SSA_SURFACE_DECALS_H
#define SSA_SURFACE_DECALS_H
#include <stddef.h>
#include <stdint.h>
#include "ssa/surface_sample_cache.h"
/* Optional native art, not recovered ROM content. Seamless128x128 stain masks
 * sample at2 world units/texel, matching wall density. No gameplay state. */
enum { SSA_SURFACE_STAIN_TILES=14, SSA_SURFACE_DECAL_TILES=15,
    SSA_SURFACE_DECAL_VARIATIONS=1, SSA_SURFACE_EDGE_WORLD=64,
    SSA_SURFACE_STAIN_SIZE=128, SSA_SURFACE_STAIN_WORLD=256,
    SSA_SURFACE_STAIN_FULL=13, SSA_SURFACE_NOISE_TILE=14,
    SSA_SURFACE_STAIN_GRID=64, SSA_SURFACE_STAIN_NORTH=1,
    SSA_SURFACE_STAIN_EAST=2, SSA_SURFACE_STAIN_SOUTH=4, SSA_SURFACE_STAIN_WEST=8,
    SSA_SURFACE_STAIN_NW=1, SSA_SURFACE_STAIN_NE=2,
    SSA_SURFACE_STAIN_SE=4, SSA_SURFACE_STAIN_SW=8 };
typedef struct SsaSurfaceDecalAtlas {
    /*0 empty;1..4 convex NW/NE/SE/SW;5..8 concave NW/NE/SE/SW;
     *9..12 N/E/S/W edges;13 full;14 noise. */
    uint8_t masks[SSA_SURFACE_DECAL_VARIATIONS][SSA_SURFACE_DECAL_TILES][SSA_SURFACE_STAIN_SIZE*SSA_SURFACE_STAIN_SIZE];
    uint16_t thresholds[SSA_SURFACE_DECAL_VARIATIONS][SSA_SURFACE_STAIN_SIZE*SSA_SURFACE_STAIN_SIZE];
} SsaSurfaceDecalAtlas;
struct SsaWaterScene;
struct SsaMapAssets;
typedef struct SsaSurfaceDecals {
    /* Optional immutable per-game sheets. Never mutate the shared default atlas. */
    const uint8_t *images[13];
    const struct SsaWaterScene *edge_scene; /* Borrowed shared boundary index; stable per level. */
    const SsaSurfaceDecalAtlas *atlas; /* Immutable process-owned storage; never free. */
    uint8_t shades[256],connections[SSA_SURFACE_DECAL_TILES],corners[SSA_SURFACE_DECAL_TILES];
    uint8_t water_floor[256]; /* Classified from the original, unfaded palette. */
    uint8_t lava_floor[256],lava_inks[3][256]; /*1 lava;2 mixed authored material/color. */
    const struct SsaMapAssets *material_map;
    const uint8_t *materials; /* Borrowed authored sector tags, when present. */
    uint32_t frame; /* Read-only during a render; shared5FPS lava clock. */
    uint8_t tiles[2][SSA_SURFACE_STAIN_GRID*SSA_SURFACE_STAIN_GRID];
    /* Reserved zero bank indices for the existing renderer metadata layout. */
    uint8_t variations[2][SSA_SURFACE_STAIN_GRID*SSA_SURFACE_STAIN_GRID];
    unsigned loaded,seed,level;
} SsaSurfaceDecals;
/* Slave Compound's pale pool shares its color with two dry stair treads.
 * Height distinguishes the large pool without broadening the blue heuristic. */
static inline int ssa_surface_decals_water(const SsaSurfaceDecals *d,unsigned color,double height)
{return d && color<256 && (d->water_floor[color] || (d->level==3 && color==120 && height==96));}
/* Candidate routing; mixed authored colors are resolved spatially by the
 * liquid sampler before applying decals or reflection. */
static inline int ssa_surface_decals_liquid(const SsaSurfaceDecals *d,unsigned color,double height)
{return d && color<256 && (d->lava_floor[color] || ssa_surface_decals_water(d,color,height));}
struct SsaPlanePool;
struct SsaRenderCamera;
int ssa_surface_decals_init(SsaSurfaceDecals *,const uint16_t palette[256],unsigned level);
/* IDs0..7: aliases of the sole shared stain sheet (4x4 cells);
 *8/9: dry edge sheets;
 *10: glints;11: ripples;12: shore waves. Indices are semantic inks. */
int ssa_decal_image_size(unsigned id,unsigned *width,unsigned *height,unsigned *max_ink);
int ssa_decal_image_export(const SsaSurfaceDecals *,unsigned id,uint8_t *,size_t);
/* Map compact stain cells to their matching broad legacy7x7 cells. */
unsigned ssa_surface_stain_legacy_tile(unsigned tile);
int ssa_water_decal_export(unsigned id,uint8_t *,size_t);
/* Direct stored tile texel (0 or255), before distance fading. Texels are two
 * world units; no coordinate warping or generated coverage. Invalid returns0. */
uint8_t ssa_surface_decals_texel(const SsaSurfaceDecals *,unsigned ceiling,int32_t texel_x,int32_t texel_y);
uint8_t ssa_surface_decals_sample(const SsaSurfaceDecals *,unsigned ceiling,uint8_t color,
    double world_x,double world_y,double distance);
/* Height-aware surface composition adds wall-edge tiles using the shared
 * read-only boundary index. Water/sky remain excluded. */
uint8_t ssa_surface_decals_sample_plane(const SsaSurfaceDecals *,unsigned ceiling,uint8_t color,
    double world_x,double world_y,double height,double distance);
uint8_t ssa_surface_decals_sample_cached(const SsaSurfaceDecals *,SsaSurfaceSampleCache *,
    unsigned ceiling,uint8_t color,double x,double y,double height,double distance);
/* Reference renderer overlay: use original plane visibility intervals before
 * drawing actors; sky is excluded and wall/plane geometry remains unchanged. */
int ssa_surface_decals_reference(const SsaSurfaceDecals *,const struct SsaPlanePool *,
    const struct SsaRenderCamera *,uint8_t *framebuffer,size_t capacity);
#endif
