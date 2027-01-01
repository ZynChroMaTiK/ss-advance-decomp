#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,fail_allocation;
static void *checked_malloc(size_t n){return fail_allocation?NULL:malloc(n);}
static void *checked_calloc(size_t n,size_t size){return fail_allocation?NULL:calloc(n,size);}
#define malloc checked_malloc
#define calloc checked_calloc
#include "../src/pc_hud_cache.h"
#undef malloc
#undef calloc
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"HUD cache line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint16_t a[38400],b[38400],pixels[38400],expanded[38400],palette[256],black[256],white[256];
static uint8_t tiles[32768],world[14400],covered[38400];
static SsaSpriteOam oam;
static SsaDisplayRegisters registers;
static SsaPcHudCache *cache;
static void prepare(int health,int armor)
{SsaPcHudCache *prepared=pc_hud_cache_prepare(&cache,&registers,palette,tiles,sizeof tiles,(int16_t)health,(int16_t)armor);CHECK(prepared && prepared==cache);}
static void verify(const SsaPcHudLayer *layer)
{
    CHECK(layer && layer->valid && layer->count<=38400 && layer->capacity<=38400);
    memset(covered,0,sizeof covered);memset(expanded,0,sizeof expanded);
    unsigned previous=0;
    for(unsigned i=0;i<layer->count;++i){const SsaPcHudRun *run=&layer->runs[i];
        CHECK(run->y<160 && run->x<run->end && run->end<=240);
        CHECK(!i || run->y*240u+run->x>=previous);previous=run->y*240u+run->end;
        for(unsigned x=run->x;x<run->end;++x){unsigned at=run->y*240u+x;
            CHECK(!covered[at]);covered[at]=1;expanded[at]=run->color;}
    }
    for(unsigned i=0;i<38400;++i){CHECK(covered[i]==(a[i]==b[i]));if(covered[i])CHECK(expanded[i]==a[i]);}
}
static void compose(int health,int armor)
{
    prepare(health,armor);
    CHECK(ssa_display_compose_gameplay(&registers,world,sizeof world,black,palette,&oam,tiles,sizeof tiles,a,38400,(int16_t)health,(int16_t)armor)==1);
    CHECK(ssa_display_compose_gameplay(&registers,world,sizeof world,white,palette,&oam,tiles,sizeof tiles,b,38400,(int16_t)health,(int16_t)armor)==1);
    CHECK(ssa_display_compose_objects(&registers,palette,&oam,tiles,sizeof tiles,pixels,38400,1,(int16_t)health,(int16_t)armor)==1);
    for(unsigned i=0;i<38400;++i)CHECK(pixels[i]==(a[i]==b[i]?a[i]:SSA_DISPLAY_TRANSPARENT));
    verify(pc_hud_cache_store(cache,0,&oam,pixels));
    const SsaPcHudLayer *hit=pc_hud_cache_find(cache,0,&oam);CHECK(hit);verify(hit);
}
int main(void)
{
    CHECK(ssa_display_registers_default(&registers)==1);
    fail_allocation=1;CHECK(!pc_hud_cache_prepare(&cache,&registers,palette,tiles,sizeof tiles,100,0));CHECK(!cache);
    fail_allocation=0;prepare(100,0);CHECK(cache && !pc_hud_cache_find(cache,0,&oam));
    CHECK(!pc_hud_cache_prepare(&cache,&registers,palette,tiles,sizeof tiles-1,100,0));
    for(unsigned i=0;i<256;++i){palette[i]=(uint16_t)(i*127u&32767);white[i]=32767;}
    for(unsigned i=0;i<128;++i)oam.entries[i].attribute0=0x200;
    oam.loaded=1;oam.count=1;oam.entries[0].attribute0=0x2000;oam.entries[0].attribute1=0xc000;
    for(unsigned i=0;i<sizeof tiles;++i)tiles[i]=(uint8_t)(i%9?139+i%5:0);
    tiles[1]=1;tiles[2]=2;palette[1]=0x8000;palette[2]=0xffff;
    compose(100,0);CHECK(pixels[0]==SSA_DISPLAY_TRANSPARENT && pixels[1]==0 && pixels[2]==32767);
    compose(100,0);compose(40,50);compose(150,100);
    oam.entries[0].attribute0|=128;compose(40,50); /* Gameplay health/armor ramps. */
    oam.entries[0].attribute0=0x2300|250;oam.entries[0].attribute1=0x8000|500;
    oam.entries[0].affine=256;oam.entries[3].affine=256;oam.affine_count=1;
    compose(75,25); /* Affine, doubled box, wrapped X/Y and clipping. */
    oam.entries[1].affine=64;oam.entries[2].affine=(uint16_t)-64;compose(75,25);
    oam.entries[0].attribute0=0x200;compose(75,25);CHECK(pc_hud_cache_find(cache,0,&oam)->count==0);

    /* Metadata and hidden entries are part of validation even outside count. */
    oam.entries[0].attribute0=0x2000;oam.entries[0].attribute1=0;compose(100,0);
    CHECK(pc_hud_cache_store(cache,6,&oam,pixels));
    for(size_t i=0;i<sizeof oam;++i){unsigned char *bytes=(unsigned char *)&oam;bytes[i]^=1;
        CHECK(!pc_hud_cache_find(cache,0,&oam));CHECK(!pc_hud_cache_find(cache,6,&oam));bytes[i]^=1;
        CHECK(pc_hud_cache_find(cache,0,&oam));}
    CHECK(!pc_hud_cache_find(cache,7,&oam));
    oam.entries[127].attribute0=0xe000;
    CHECK(!pc_hud_cache_find(cache,0,&oam));
    CHECK(ssa_display_compose_gameplay(&registers,world,sizeof world,black,palette,&oam,tiles,sizeof tiles,a,38400,100,0)==-1);
    oam.entries[127].attribute0=0x200;CHECK(pc_hud_cache_find(cache,0,&oam));
    /* All shared dependency bytes invalidate every layer, including changes at
     * stable addresses and at either end of tile/palette storage. */
    unsigned char *inputs[]={(unsigned char *)&registers,(unsigned char *)palette,tiles};
    size_t sizes[]={sizeof registers,sizeof palette,sizeof tiles};
    for(unsigned input=0;input<3;++input)for(size_t at=0;at<sizes[input];++at){
        inputs[input][at]^=1;prepare(100,0);CHECK(!pc_hud_cache_find(cache,0,&oam));CHECK(!pc_hud_cache_find(cache,6,&oam));
        inputs[input][at]^=1;prepare(100,0);
        /* Restore this fixture's already verified original entries, so this
         * exhaustive key test need not re-rasterize identical art per byte. */
        cache->layers[0].valid=cache->layers[6].valid=1;
    }
    prepare(99,0);CHECK(!pc_hud_cache_find(cache,0,&oam));CHECK(pc_hud_cache_store(cache,0,&oam,pixels));
    prepare(99,1);CHECK(!pc_hud_cache_find(cache,0,&oam));
    /* Maximum fragmentation, allocation failure and a subsequent retry. */
    for(unsigned i=0;i<38400;++i)pixels[i]=a[i]=b[i]=(uint16_t)(i&1);
    fail_allocation=1;CHECK(!pc_hud_cache_store(cache,0,&oam,pixels));CHECK(!pc_hud_cache_find(cache,0,&oam));
    fail_allocation=0;verify(pc_hud_cache_store(cache,0,&oam,pixels));CHECK(cache->layers[0].count==38400);
    for(unsigned i=0;i<38400;++i){a[i]=0;b[i]=32767;pixels[i]=SSA_DISPLAY_TRANSPARENT;}
    verify(pc_hud_cache_store(cache,0,&oam,pixels));CHECK(cache->layers[0].count==0);
    pc_hud_cache_free(cache);pc_hud_cache_free(NULL);
    printf("PC HUD cache: %u checks passed (exact masks/runs, input changes, allocation failures).\n",checks);return 0;
}
