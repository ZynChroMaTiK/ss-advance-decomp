#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"actor editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom,*zip;SsaRoomPreview *room=calloc(1,sizeof(*room));SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    CHECK(argc==4 && room && g);rom=readfile(argv[1],&rn);CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1);
    for(unsigned edited=0;edited<2;++edited){zip=readfile(argv[2+edited],&n);CHECK(ssa_room_preview_load(room,zip,n)==1);
        CHECK(room->object_count==1 && !room->decoration_count && room->gameplay.count==2);
        CHECK(room->objects[0].entity.radius==(edited?24*65536:0));CHECK(room->objects[0].entity.body.height==(edited?96*65536:0));
        CHECK(room->gameplay.actors[0].type==(edited?6:5) && !room->gameplay.actors[0].reserved);
        CHECK(room->gameplay.actors[1].type==(edited?27:26));
        CHECK(room->images[0].width==32 && room->images[0].height==32);
        for(unsigned x=0;x<32;++x)for(unsigned y=0;y<32;++y)CHECK(room->images[0].pixels[x*32+y]==((x>=4 && x<28 && y>=2)?24:0));
        ssa_room_preview_free(room);CHECK(ssa_native_game_init_room(g,rom,rn,zip,n)==1);free(zip);
        CHECK(g->custom.enabled && g->custom.count==2 && g->custom.first_slot==1);
        SsaEntity *prop=&g->spawn.actors[0].entity,probe={0};probe.body=prop->body;probe.body.height=64*65536;probe.radius=8*65536;probe.type=0xc9;
        CHECK(ssa_world_query(&g->world,&probe,prop->body.x,prop->body.y)==(edited?0:1));if(edited)CHECK(g->world.blocking_entity==prop);
        /* Passive solid scenery remains transparent to recovered projectile
         * collision; editing its cylinder does not introduce shot-cover rules. */
        probe.type=0x65;CHECK(ssa_world_query(&g->world,&probe,prop->body.x,prop->body.y)==1);
        CHECK(ssa_native_game_tick(g)==1);SsaScriptActor *enemy=&g->spawn.actors[g->custom.first_slot];
        CHECK(g->custom.activated[0] && enemy->activation.health==ssa_enemy_initial_health(enemy->entity.type));
        CHECK(enemy->entity.body.height==(edited?66:140)*65536);
        CHECK(ssa_native_game_draw(g)==1 && ssa_pc_renderer_draw(&renderer,g)==1);
        CHECK(g->world.entity_count==g->spawn.pool.active_count+g->spawn.scenery_count);ssa_native_game_free(g);
    }
    ssa_pc_renderer_free(&renderer);free(g);free(room);free(rom);
    puts("PASS: original/edited scenery cylinder movement and projectile policy, exact sprite pixels, original enemy body/health and pickup binding, Original/Software draw and world ownership");return 0;
}
