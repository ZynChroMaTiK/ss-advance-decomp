#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"decorations line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p);CHECK(fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
int main(int argc,char **argv){SsaRoomPreview *room=calloc(1,sizeof(*room));SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    size_t size,rom_size;uint8_t *zip,*rom;unsigned i,j;SsaActorResource *r;uint32_t clock;
    CHECK(argc>=3 && room && g);rom=readfile(argv[1],&rom_size);zip=readfile(argv[2],&size);
    for(i=3;i<(unsigned)argc;++i){size_t n;uint8_t *bad=readfile(argv[i],&n);CHECK(ssa_room_preview_load(room,bad,n)==-1);CHECK(!room->loaded && !room->map.data && !room->decoration_count);free(bad);}
    CHECK(ssa_room_preview_load(room,zip,size)==1);CHECK(room->object_count==2 && room->decoration_count==1);
    r=&room->decorations[0];CHECK(r->decorative && r->directions==8 && r->frames==2 && r->count==16);
    for(i=0;i<8;++i)for(j=0;j<2;++j){SsaActorImage *image=&r->images[i*2+j];
        CHECK(image->pixels[(image->width/2)*image->height+image->height/2]==20+i*2+j);
        if(image->height==34){CHECK(image->width==36 && image->pixels[20*34+16]==20+i*2+j);
            CHECK(!image->pixels[20*34+32] && !image->pixels[20*34+33]);}}
    CHECK(ssa_actor_decoration_frame(r,0)==0 && ssa_actor_decoration_frame(r,2)==0 && ssa_actor_decoration_frame(r,3)==1 && ssa_actor_decoration_frame(r,7)==1 && ssa_actor_decoration_frame(r,8)==0);
    r->sequence_loop=0;CHECK(ssa_actor_decoration_frame(r,800)==1);ssa_room_preview_free(room);
    CHECK(ssa_native_game_init_room(g,rom,rom_size,zip,size)==1);
    CHECK(g->static_prop_count==2 && g->spawn.scenery_count==2 && g->world.entity_count==g->spawn.pool.active_count+2);
    CHECK(g->static_props[0].animation==g->static_props[1].animation && g->static_props[0].facing!=g->static_props[1].facing);
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1);
    for(i=0;i<24;++i){CHECK(ssa_native_game_tick(g)==1);CHECK(ssa_native_game_draw(g)==1);CHECK(ssa_pc_renderer_draw(&renderer,g)==1);
        CHECK(g->sources[g->spawn.pool.active_count].entity==&g->static_props[0].entity);
        CHECK(g->sources[g->spawn.pool.active_count].frame==ssa_actor_decoration_frame(&g->actor_assets.resources[g->static_props[0].animation],g->decoration_ticks));}
    clock=g->decoration_ticks;CHECK(clock==24);g->frame_game.flags|=1;
    for(i=0;i<10;++i)CHECK(ssa_native_game_tick(g)==1);
    CHECK(g->decoration_ticks==clock);g->frame_game.flags&=~1u;
    CHECK(ssa_native_game_tick(g)==1 && g->decoration_ticks==clock+1);
    CHECK(g->world.entity_count==g->spawn.pool.active_count+2);
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);free(g);free(room);free(rom);free(zip);
    puts("PASS shared decoration bank, eight full views, exact timed looping/finish, active clock/pause, stable scenery ownership and malformed admission");return 0;
}
