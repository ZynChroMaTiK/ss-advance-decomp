#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"static objects line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv){SsaRoomPreview room={0};SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    size_t size,rom_size,i;uint8_t *zip,*rom;SsaEntity *prop,*player;unsigned visible,hidden,count;int solid;
    CHECK(argc>=4 && g);solid=!strcmp(argv[3],"solid");count=!strcmp(argv[3],"many")?16:1;rom=read_file(argv[1],&rom_size);zip=read_file(argv[2],&size);
    for(i=4;i<(size_t)argc;++i){size_t n;uint8_t *bad=read_file(argv[i],&n);CHECK(ssa_room_preview_load(&room,bad,n)==-1);
        CHECK(!room.loaded && !room.map.data && !room.images[0].pixels);free(bad);}
    CHECK(ssa_room_preview_load(&room,zip,size)==1 && room.object_count==count);
    ssa_room_preview_free(&room);
    CHECK(ssa_native_game_init_room(g,rom,rom_size,zip,size)==1);
    CHECK(g->plan.object_count==count && g->spawn.pool.active_count==count+1 && g->world.entity_count==count+1);
    prop=&g->spawn.actors[0].entity;player=&g->players[0].entity;
    CHECK(prop->type==SSA_ENTITY_STATIC_SPRITE && prop->radius==(solid?24:0)*65536);
    CHECK(ssa_world_query(&g->world,player,320*65536,128*65536)==(solid?0:1));
    if(solid){SsaEntity probe=*player;probe.owner=NULL;probe.radius=8*65536;probe.body.x=320*65536;probe.body.y=128*65536;
        CHECK(ssa_world_query(&g->world,&probe,344*65536,152*65536)==1); /* outside circle, inside square */
        CHECK(ssa_world_query(&g->world,&probe,340*65536,148*65536)==0);
        probe.body.z=64*65536;CHECK(ssa_world_query(&g->world,&probe,320*65536,128*65536)==1);
    }
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1);
    CHECK(ssa_native_game_draw(g)==1);CHECK(ssa_pc_renderer_draw(&renderer,g)==1);visible=renderer.actor_pixels;
    prop->body.flags|=128;CHECK(ssa_native_game_draw(g)==1);CHECK(ssa_pc_renderer_draw(&renderer,g)==1);hidden=renderer.actor_pixels;
    CHECK(visible>hidden+100);prop->body.flags&=(uint16_t)~128u;
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
    for(i=0;i<180;++i){CHECK(ssa_native_game_tick(g)==1);CHECK(g->players[0].inventory.health>0);
        CHECK(prop->body.x==320*65536 && prop->body.y==128*65536 && prop->body.z==0);
        CHECK(g->spawn.actors[0].animation==SSA_ACTOR_STATIC_FIRST && g->spawn.actors[0].animation_display_frame==0);
        CHECK(g->spawn.pool.active_count==g->world.entity_count);
        if(i%30==0){CHECK(ssa_native_game_draw(g)==1);CHECK(ssa_pc_renderer_draw(&renderer,g)==1);}}
    CHECK(solid?player->body.x<280*65536:player->body.x>400*65536);
    printf("PASS: %s static sprite, visible pixel delta %u, 180 native frames, cylinder/height/pass-through, stable pool and malformed admission\n",argv[3],visible-hidden);
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);free(g);free(rom);free(zip);return 0;
}
