#ifndef SSA_PC_HUD_CACHE_H
#define SSA_PC_HUD_CACHE_H
#include "ssa/display.h"
#include <stdlib.h>
#include <string.h>

/* Owned native-resolution opaque runs. Output placement, blending and device
 * submission are deliberately not cached. Compare all input bytes, including
 * hidden OAM entries/affine words and physical tile storage: a tick, pointer or
 * object count cannot identify an immutable display input. */
typedef struct SsaPcHudRun {uint16_t color;uint8_t x,end,y;} SsaPcHudRun;
typedef struct SsaPcHudLayer {
    SsaSpriteOam oam;
    SsaPcHudRun *runs;
    unsigned count,capacity,valid;
} SsaPcHudLayer;
typedef struct SsaPcHudCache {
    SsaDisplayRegisters registers;
    uint16_t palette[256];uint8_t tiles[32768];
    int16_t health,armor;unsigned valid;
    SsaPcHudLayer layers[7];
} SsaPcHudCache;

static inline void pc_hud_cache_free(SsaPcHudCache *cache)
{
    if(!cache)return;
    for(unsigned i=0;i<7;++i)free(cache->layers[i].runs);
    free(cache);
}
static inline SsaPcHudCache *pc_hud_cache_prepare(SsaPcHudCache **owner,
    const SsaDisplayRegisters *registers,const uint16_t palette[256],
    const uint8_t *tiles,size_t tile_size,int16_t health,int16_t armor)
{
    SsaPcHudCache *cache=*owner;
    if(tile_size!=32768)return NULL;
    if(!cache){cache=calloc(1,sizeof(*cache));if(!cache)return NULL;*owner=cache;}
    if(cache->valid && cache->health==health && cache->armor==armor &&
       !memcmp(&cache->registers,registers,sizeof(*registers)) &&
       !memcmp(cache->palette,palette,sizeof(cache->palette)) &&
       !memcmp(cache->tiles,tiles,sizeof(cache->tiles)))return cache;
    for(unsigned i=0;i<7;++i)cache->layers[i].valid=0;
    memcpy(&cache->registers,registers,sizeof(*registers));
    memcpy(cache->palette,palette,sizeof(cache->palette));
    memcpy(cache->tiles,tiles,sizeof(cache->tiles));
    cache->health=health;cache->armor=armor;cache->valid=1;
    return cache;
}
static inline const SsaPcHudLayer *pc_hud_cache_find(SsaPcHudCache *cache,unsigned slot,const SsaSpriteOam *oam)
{
    if(!cache || slot>=7 || !cache->valid)return NULL;
    SsaPcHudLayer *layer=&cache->layers[slot];
    return layer->valid && !memcmp(&layer->oam,oam,sizeof(*oam))?layer:NULL;
}
/* Shared by uncached device submission, cache misses and allocation fallback. */
static inline unsigned pc_hud_next_run(const uint16_t *row,unsigned x,unsigned y,SsaPcHudRun *run)
{
    while(x<240 && row[x]==SSA_DISPLAY_TRANSPARENT)++x;
    if(x==240)return 0;
    unsigned end=x+1;
    while(end<240 && row[end]==row[x])++end;
    *run=(SsaPcHudRun){row[x],(uint8_t)x,(uint8_t)end,(uint8_t)y};
    return end;
}
static inline unsigned pc_hud_runs(const uint16_t pixels[38400],SsaPcHudRun *runs,unsigned capacity)
{
    unsigned count=0;
    for(unsigned y=0;y<160;++y){
        unsigned x=0;SsaPcHudRun run;
        while((x=pc_hud_next_run(pixels+y*240,x,y,&run))!=0){
            if(count<capacity)runs[count]=run;
            ++count;
        }
    }
    return count;
}
/* Scan twice only when storage has to grow. On allocation failure the
 * caller still owns the original pixels and can draw them directly. */
static inline const SsaPcHudLayer *pc_hud_cache_store(SsaPcHudCache *cache,unsigned slot,
    const SsaSpriteOam *oam,const uint16_t pixels[38400])
{
    if(!cache || slot>=7 || !cache->valid)return NULL;
    SsaPcHudLayer *layer=&cache->layers[slot];
    layer->valid=0;
    unsigned count=pc_hud_runs(pixels,layer->runs,layer->capacity);
    if(count>layer->capacity){
        SsaPcHudRun *runs=malloc((size_t)count*sizeof(*runs));
        if(!runs)return NULL;
        free(layer->runs);layer->runs=runs;layer->capacity=count;
        pc_hud_runs(pixels,runs,count);
    }
    layer->count=count;
    memcpy(&layer->oam,oam,sizeof(*oam));layer->valid=1;return layer;
}
#endif
