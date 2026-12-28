#ifndef SSA_LAVA_DECALS_H
#define SSA_LAVA_DECALS_H
#include "ssa/surface_decals.h"
enum {SSA_LAVA_FRAME_TICKS=12,SSA_LAVA_FRAMES=16};
/* Built-in stored2bpp sheets: bubbles128x512, edges512x256. Inks:
 *0 clear,1 white,2 lighter surface,3 base surface. No new palette colors. */
int ssa_lava_decal_export(unsigned sheet,uint8_t *,size_t);
unsigned ssa_lava_decal_texel(unsigned sheet,unsigned variant,unsigned phase,unsigned x,unsigned y);
int ssa_lava_surface(const SsaSurfaceDecals *,uint8_t color,double x,double y);
unsigned ssa_lava_ink(const SsaSurfaceDecals *,double x,double y,double height,double distance,uint8_t color,uint32_t frame);
uint8_t ssa_lava_sample(const SsaSurfaceDecals *,uint8_t color,double x,double y,double height,double distance);
#endif
