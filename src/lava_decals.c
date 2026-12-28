#include "ssa/lava_decals.h"
#include "ssa/water.h"
#include "ssa/geometry.h"
#include <math.h>
#include "lava_tiles.inc"
static uint32_t hash(uint32_t n){n^=n>>16;n*=UINT32_C(0x7feb352d);n^=n>>15;n*=UINT32_C(0x846ca68b);return n^(n>>16);}
unsigned ssa_lava_decal_texel(unsigned sheet,unsigned variant,unsigned phase,unsigned x,unsigned y){
    const uint8_t *p;size_t at;
    if(sheet>1 || phase>=16)return 0;
    if(!sheet){if(variant>=4 || x>=32 || y>=32)return 0;p=lava_bubbles;at=(phase*32+y)*128+variant*32+x;}
    else {if(variant>=8 || x>=64 || y>=16)return 0;p=lava_edges;at=(phase*16+y)*512+variant*64+x;}
    return (p[at>>2]>>((at&3)*2))&3;
}
int ssa_lava_decal_export(unsigned sheet,uint8_t *out,size_t n){
    const uint8_t *p;size_t i;if(sheet>1 || !out || n!=(sheet?131072u:65536u))return -1;
    p=sheet?lava_edges:lava_bubbles;for(i=0;i<n;++i)out[i]=(uint8_t)((p[i>>2]>>((i&3)*2))&3);return 1;
}
int ssa_lava_surface(const SsaSurfaceDecals *d,uint8_t color,double x,double y){
    int sector;
    if(!d || !d->loaded || !d->lava_floor[color])return 0;
    if(d->lava_floor[color]==1)return 1;
    /* Authored maps may reuse a lava color on dry sectors. Only that unusual
     * ambiguous color needs a spatial query; the usual path is one lookup. */
    if(!d->material_map || !d->materials || !(x>-32768 && x<32768 && y>-32768 && y<32768))return 0;
    sector=ssa_map_sector(d->material_map,(int32_t)(x*65536),(int32_t)(y*65536));
    return sector>=0 && sector<d->material_map->sector_count && d->materials[sector]==2;
}
unsigned ssa_lava_ink(const SsaSurfaceDecals *d,double x,double y,double height,double distance,uint8_t color,uint32_t frame){
    int32_t tx,ty;unsigned phase,ink;uint32_t cell;
    if(!d || !(distance>=0 && distance<1536 && x>-65536 && x<65536 && y>-65536 && y<65536))return 0;
    tx=(int32_t)floor(x/2);ty=(int32_t)floor(y/2);
    if(distance>768){double fade=(1536-distance)/768;
        if((hash((uint32_t)tx^(uint32_t)ty*197u^d->seed)&65535)>=fade*fade*(3-2*fade)*65536)return 0;}
    ink=(unsigned)ssa_lava_edge_decal(d->edge_scene,d,color,x,y,height,distance,frame);
    if(!ink){int px,py;
        cell=hash(((uint32_t)tx>>5)*UINT32_C(0x517cc1b7)^((uint32_t)ty>>5)*UINT32_C(0x6c8e9cf5)^d->seed);
        phase=(frame/SSA_LAVA_FRAME_TICKS+((cell>>16)&31))&31;
        if(cell%3==0 || phase>=16)return 0;
        px=(tx&31)+(int)((cell>>8)%9)-4;py=(ty&31)+(int)((cell>>24)%9)-4;
        if(px<0 || px>=32 || py<0 || py>=32)return 0;
        ink=ssa_lava_decal_texel(0,(cell>>5)&3,phase,(unsigned)px,(unsigned)py);}
    return ink;
}
uint8_t ssa_lava_sample(const SsaSurfaceDecals *d,uint8_t color,double x,double y,double height,double distance){
    unsigned ink=ssa_lava_ink(d,x,y,height,distance,color,d?d->frame:0);
    return ink?d->lava_inks[ink-1][color]:color;
}
