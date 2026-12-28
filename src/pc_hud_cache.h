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
static inline unsigned pc_hud_runs(const uint16_t a[38400],const uint16_t b[38400],SsaPcHudRun *runs)
{
    unsigned count=0;
    for(unsigned y=0;y<160;++y)for(unsigned x=0;x<240;){
        unsigned at=y*240+x,end=x+1;
        if(a[at]!=b[at]){++x;continue;}
        while(end<240 && a[y*240+end]==a[at] && a[y*240+end]==b[y*240+end])++end;
        if(runs)runs[count]=(SsaPcHudRun){a[at],(uint8_t)x,(uint8_t)end,(uint8_t)y};
        ++count;x=end;
    }
    return count;
}
/* Called only after both original compositions have succeeded. Allocation
 * failure leaves this layer invalid; the caller still has its exact a/b output
 * and renders it normally. There is no partially admitted cache entry. */
static inline const SsaPcHudLayer *pc_hud_cache_store(SsaPcHudCache *cache,unsigned slot,
    const SsaSpriteOam *oam,const uint16_t a[38400],const uint16_t b[38400])
{
    if(!cache || slot>=7 || !cache->valid)return NULL;
    SsaPcHudLayer *layer=&cache->layers[slot];unsigned count=pc_hud_runs(a,b,NULL);
    layer->valid=0;
    if(count>layer->capacity){
        SsaPcHudRun *runs=malloc((size_t)count*sizeof(*runs));
        if(!runs)return NULL;
        free(layer->runs);layer->runs=runs;layer->capacity=count;
    }
    layer->count=pc_hud_runs(a,b,layer->runs);
    memcpy(&layer->oam,oam,sizeof(*oam));layer->valid=1;return layer;
}
#endif
