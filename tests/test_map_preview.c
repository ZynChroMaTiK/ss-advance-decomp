#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"map preview line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned draw(SsaNativeGame *g,SsaPcRenderer *renderer){unsigned seen=0,i;
    CHECK(ssa_native_game_draw(g)==1);CHECK(g->world_scene.visibility.wall_count>0);
    for(i=0;i<g->world_scene.visibility.wall_count;++i)seen|=1u<<g->world_scene.visibility.walls[i].front_sector;
    CHECK(ssa_pc_renderer_draw(renderer,g)==1);CHECK(renderer->wall_pixels>0);return seen;
}
int main(int argc,char **argv){SsaRoomPreview room={0};size_t size,rom_size,i;uint8_t *zip,*rom;
    SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};unsigned seen=0,rendered=0,air=0;int corridor,raised;
    CHECK(argc>=4 && g);corridor=!strcmp(argv[3],"corridor");raised=!strcmp(argv[3],"raised");
    zip=read_file(argv[2],&size);rom=read_file(argv[1],&rom_size);
    for(i=4;i<(size_t)argc;++i){size_t n;uint8_t *bad=read_file(argv[i],&n);CHECK(ssa_room_preview_load(&room,bad,n)==-1);
        CHECK(!room.loaded && !room.map.data);free(bad);}
    CHECK(ssa_room_preview_load(&room,zip,size)==1);CHECK(room.map.sector_count>=1);
    if(raised)CHECK(room.start.z==16);
    ssa_room_preview_free(&room);
    for(i=0;i<size;i+=53)CHECK(ssa_room_preview_load(&room,zip,i)==-1 && !room.map.data);
    CHECK(ssa_native_game_init_room(g,rom,rom_size,zip,size)==1);
    CHECK(!g->map.thing_count && !g->plan.object_count && !g->level_runtime.movers.count && !g->level_runtime.switches.count);
    for(i=0;i<16;++i)CHECK(!g->level_runtime.data.count[i]);
    if(raised)CHECK(g->players[0].entity.sector==1 && g->players[0].entity.body.z==16*65536);
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1);rendered|=draw(g,&renderer);
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
    for(i=0;i<360;++i){
        if(i==280)CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',1,0)==1);
        if(i==281)CHECK(ssa_pc_input_runtime_key(&g->input_runtime,' ',0,0)==1);
        if(ssa_native_game_tick(g)!=1){fprintf(stderr,"tick%zu failed line%u\n",i,g->error_line);return 1;}
        CHECK(g->players[0].inventory.health>0);CHECK(g->players[0].entity.sector>=0);
        seen|=1u<<g->players[0].entity.sector;
        air|=g->players[0].entity.body.z>(int32_t)g->players[0].entity.body.floor*65536;
        CHECK(!memcmp(g->palette_effect.colors,g->preview_palette,sizeof(g->preview_palette)));
        if(corridor){CHECK(g->players[0].entity.body.x>=32*65536 && g->players[0].entity.body.x<=736*65536);
            CHECK(g->players[0].entity.body.y>=32*65536 && g->players[0].entity.body.y<=224*65536);
            if(g->players[0].entity.body.x>300*65536 && g->players[0].entity.body.x<450*65536){
                CHECK(g->players[0].entity.body.floor==16);CHECK(g->players[0].entity.body.z>=16*65536);}}
        if(i%30==0)rendered|=draw(g,&renderer);
    }
    if(corridor){CHECK(seen==7 && rendered==7);CHECK(g->players[0].entity.body.x>700*65536);CHECK(g->players[0].entity.body.floor==0);}
    CHECK(air);draw(g,&renderer);
    printf("PASS: static map %s, %u sectors, %u leaves, 360 native frames, visited mask%u, rendered mask%u, jump, palette and package rejection\n",
           argv[3],g->map.sector_count,g->map.leaf_count,seen,rendered);
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);free(g);free(zip);free(rom);return 0;
}
