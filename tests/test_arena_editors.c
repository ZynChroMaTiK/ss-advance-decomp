#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena editor native line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=16*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom;SsaNativeGame *g[2];SsaRoomPreview *p=calloc(1,sizeof(*p));SsaPcRenderer renderer={0};
    CHECK(argc>=3 && p);rom=readfile(argv[1],&rn);CHECK(rn==0x800000);g[0]=calloc(1,sizeof(*g[0]));g[1]=calloc(1,sizeof(*g[1]));CHECK(g[0] && g[1]);CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *bytes=readfile(argv[file],&n);CHECK(ssa_arena_preview_load(p,bytes,n)==1 && p->arena_player_limit>=2);
        for(unsigned v=0;v<2;++v){int r=ssa_native_game_init_arena_preview(g[v],rom,rn,bytes,n,2,v,20);
            if(r!=1)fprintf(stderr,"initializer line %u\n",g[v]->error_line);CHECK(r==1);
            CHECK(g[v]->room_preview && g[v]->arena_mode && !g[v]->custom.loadout && !g[v]->custom.mover_count && !g[v]->custom.event_count);
            for(unsigned i=0;i<2;++i){CHECK(g[v]->players[i].entity.body.x==p->arena_starts[i].x*65536 && g[v]->players[i].entity.body.y==p->arena_starts[i].y*65536);g[v]->arena_input[i].enabled=1;}
        }
        for(unsigned tick=0;tick<360;++tick){for(unsigned v=0;v<2;++v)CHECK(ssa_native_game_tick(g[v])==1);
            CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
        for(unsigned v=0;v<2;++v){CHECK(ssa_native_game_draw(g[v])==1 && ssa_pc_scene_draw(&renderer,g[v])==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g[v])==1);renderer.hardware=NULL;
#endif
            ssa_native_game_free(g[v]);}
        ssa_room_preview_free(p);free(bytes);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(p);free(g[0]);free(g[1]);free(rom);
    printf("PASS %d edited arena exports: native admission, exact starts, 360-tick viewpoint agreement, Original/Software/Vulkan, no campaign controls\n",argc-2);return 0;
}
