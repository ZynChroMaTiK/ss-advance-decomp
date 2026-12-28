#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"room line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv){size_t size,rom_size,i;uint8_t *zip,*rom;SsaRoomPreview room={0};
    SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};int32_t start_x,start_y;unsigned moved=0,air=0;
    CHECK(argc>=3);CHECK(g);zip=read_file(argv[2],&size);rom=read_file(argv[1],&rom_size);
    for(i=3;i<(size_t)argc;++i){size_t bad_size;uint8_t *bad=read_file(argv[i],&bad_size);
        CHECK(ssa_room_preview_load(&room,bad,bad_size)==-1);CHECK(!room.loaded && !room.map.data);free(bad);}
    CHECK(ssa_room_preview_load(&room,zip,size)==1);CHECK(room.map.thing_count==0 && room.map.node_count==1);
    CHECK(room.map.leaf_count==2 && room.map.texture_count==1);ssa_room_preview_free(&room);
    for(i=0;i<size;i+=17)CHECK(ssa_room_preview_load(&room,zip,i)==-1 && !room.loaded && !room.map.data);
    for(i=0;i<size;i+=101){uint8_t saved=zip[i];zip[i]^=128;
        /* All content/header mutations must fail unless in non-semantic ZIP timestamps/version fields. */
        if(ssa_room_preview_load(&room,zip,size)==1)ssa_room_preview_free(&room);
        CHECK(!room.map.data);zip[i]=saved;}
    CHECK(ssa_native_game_init_room(g,rom,rom_size,zip,size)==1);
    CHECK(g->room_preview && !g->arena_mode && !g->plan.object_count && !g->map.thing_count);
    CHECK(!g->level_runtime.movers.count && !g->level_runtime.switches.count && !g->level_runtime.script.count);
    for(i=0;i<16;++i)CHECK(!g->level_runtime.data.count[i]);
    start_x=g->players[0].entity.body.x;start_y=g->players[0].entity.body.y;
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
    for(i=0;i<180;++i){
        if(i==10)CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',1,0)==1);
        if(i==11)CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',0,0)==1);
        if(ssa_native_game_tick(g)!=1){fprintf(stderr,"tick failed line%u\n",g->error_line);return 1;}
        CHECK(g->players[0].inventory.health>0);
        moved|=g->players[0].entity.body.x!=start_x || g->players[0].entity.body.y!=start_y;
        air|=g->players[0].entity.body.z>(int32_t)g->players[0].entity.body.floor*65536;
        CHECK(g->players[0].entity.body.x>=32*65536 && g->players[0].entity.body.x<=224*65536);
        CHECK(g->players[0].entity.body.y>=32*65536 && g->players[0].entity.body.y<=224*65536);
        CHECK(!memcmp(g->palette_effect.colors,g->preview_palette,sizeof(g->preview_palette)));
    }
    CHECK(moved && air);CHECK(ssa_native_game_draw(g)==1);
    CHECK(g->world_scene.visibility.wall_count>0);
    for(i=0;i<g->world_scene.visibility.wall_count;++i)CHECK(g->world_scene.visibility.walls[i].distance>0);
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1);
    CHECK(ssa_pc_renderer_draw(&renderer,g)==1);CHECK(renderer.wall_pixels>0);
    printf("PASS: native custom room, 180 movement/collision frames, jump, palette, software and original world draw, bounded ZIP rejection\n");
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);free(g);free(zip);free(rom);return 0;
}
