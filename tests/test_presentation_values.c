#include "ssa/native_game.h"
#include "ssa/pc_renderer.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <math.h>
/* Isolate the actual interpolation owner/arithmetic for ASan/UBSan. Sector
 * lookup is a two-sector fixture; native pixel/digest integration is separate. */
int ssa_map_sector(const SsaMapAssets *map,int32_t x,int32_t y)
{(void)map;(void)y;return x<0?0:1;}
#include "../src/pc_presentation.inc"
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"presentation values %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(void)
{
    SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer r={0};CHECK(g);
    g->loaded=1;g->players[0].inventory.health=100;g->spawn.pool.active_count=100;
    for(unsigned i=0;i<100;++i){g->spawn.pool.active_slots[i]=(uint8_t)i;
        g->sources[i].entity=&g->spawn.actors[i].entity;g->spawn.actors[i].entity.type=0x65;}
    for(unsigned frame=0;frame<1000;++frame){
        g->frame_game.counter=frame;g->pc_camera.x=(int32_t)frame*65536;
        for(unsigned i=0;i<100;++i){unsigned slot=frame&1?99-i:i;g->spawn.pool.active_slots[i]=(uint8_t)slot;
            g->sources[i].entity=&g->spawn.actors[slot].entity;g->spawn.actors[slot].entity.body.x=((int32_t)frame+(int32_t)slot)*65536;}
        for(unsigned sub=0;sub<=4;++sub){double alpha=sub/4.0;
            CHECK(ssa_pc_renderer_interpolate(&r,g,alpha,1)==1);
            CHECK(r.presentation->camera.x==(frame?((int32_t)frame-1)*65536+(int32_t)(alpha*65536):0));
            for(unsigned i=0;i<100;++i){unsigned slot=g->spawn.pool.active_slots[i];
                CHECK(r.presentation->sources[i].entity!=g->sources[i].entity);
                CHECK(r.presentation->sources[i].entity->body.x==(frame?((int32_t)frame-1+(int32_t)slot)*65536+(int32_t)(alpha*65536):(int32_t)slot*65536));}
        }
    }
    CHECK(ssa_pc_renderer_interpolate(&r,g,NAN,1)==-1);
    g->spawn.pool.active_slots[0]=100;CHECK(ssa_pc_renderer_interpolate(&r,g,0,1)==-1);g->spawn.pool.active_slots[0]=0;
    ++g->frame_game.counter;g->pc_camera.x=INT32_MIN;CHECK(ssa_pc_renderer_interpolate(&r,g,0,1)==1 && !r.presentation->history);
    ++g->frame_game.counter;g->pc_camera.x=INT32_MAX;CHECK(ssa_pc_renderer_interpolate(&r,g,0,1)==1 && !r.presentation->history);
    CHECK(ssa_pc_renderer_interpolate(&r,NULL,1,0)==1 && !r.presentation->active);
    g->spawn.pool.active_count=1;g->spawn.pool.active_slots[0]=0;
    g->sources[0].entity=&g->spawn.actors[0].entity;g->pc_camera.x=0;
    g->projectiles.active[0]=1;g->projectiles.projectiles[0].timer=20;
    g->spawn.actors[0].entity.body.x=0;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0,2)==1);
    ++g->frame_game.counter;g->projectiles.projectiles[0].timer=21;g->spawn.actors[0].entity.body.x=65536;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0.5,2)==1 && r.presentation->sources[0].entity->body.x==32768);
    ++g->frame_game.counter;g->projectiles.projectiles[0].timer=1;g->spawn.actors[0].entity.body.x=2*65536;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0.5,2)==1 && r.presentation->sources[0].entity->body.x==2*65536);
    ++g->frame_game.counter;g->projectiles.projectiles[0].timer=2;g->spawn.actors[0].entity.body.x=3*65536;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0.5,2)==1 && r.presentation->sources[0].entity->body.x==5*32768);
    ++g->frame_game.counter;g->projectiles.active[0]=0;g->audio_entity_sources[0]=1;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0.5,2)==1);
    ++g->frame_game.counter;g->audio_entity_sources[0]=2;g->spawn.actors[0].entity.body.x=4*65536;
    CHECK(ssa_pc_renderer_interpolate(&r,g,0.5,2)==1 && r.presentation->sources[0].entity->body.x==4*65536);
    free(r.presentation);free(g);printf("PASS presentation values: %u checks, 1000 ticks, 100 reordered slots, five fractions, limits and guards\n",checks);return 0;
}
