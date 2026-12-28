#include "ssa/runtime_mod.h"
#include "ssa/pc_scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena package line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<SSA_MOD_MAX_BYTES);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
typedef struct Budget {unsigned calls,stop;} Budget;
static int budget(void *p){Budget *b=p;return ++b->calls<b->stop;}
int main(int argc,char **argv){size_t rn,n,size;uint8_t *rom,*data,*other;SsaRuntimeMod a={0},b={0};SsaMultiplayerContent c={0},d={0};
    CHECK(argc>=6);rom=readfile(argv[1],&rn);data=readfile(argv[2],&size);
    for(unsigned stop=1;stop<=3;++stop){Budget bgt={0,stop};SsaLoadControl ctl={budget,&bgt};
        CHECK(ssa_runtime_mod_load_controlled(&a,data,size,rom,rn,&ctl)==-1 && !a.kind && !a.arena_storage);}
    for(size_t i=0;i<size;i+=1+size/19)CHECK(ssa_runtime_mod_load(&a,data,i,rom,rn)==-1 && !a.kind && !a.arena_storage);
    rom[0]^=1;CHECK(ssa_runtime_mod_load(&a,data,size,rom,rn)==-1);rom[0]^=1;
    CHECK(ssa_runtime_mod_load(&a,data,size,rom,rn)==1 && a.kind==SSA_MOD_ARENA && a.arena_storage && a.arena_items);
    CHECK(ssa_runtime_mod_load(&a,data,size,rom,rn)==-1);
    memset(data,0,size);free(data);CHECK(ssa_runtime_mod_multiplayer_content(&a,&c)==1 && c.mode==SSA_MP_CUSTOM_ARENA && c.player_limit==16);
    CHECK(!memcmp(c.identity,a.identity,32) && c.capabilities==(SSA_MP_MAP|SSA_MP_ARENA_ITEMS));
    CHECK(ssa_arena_preview_content(&d,a.arena_storage,a.arena_size)==1 && memcmp(c.identity,d.identity,32));
    other=readfile(argv[3],&n);CHECK(ssa_runtime_mod_load(&b,other,n,rom,rn)==1 && !memcmp(a.identity,b.identity,32));free(other);ssa_runtime_mod_free(&b);
    other=readfile(argv[4],&n);CHECK(ssa_runtime_mod_load(&b,other,n,rom,rn)==1 && memcmp(a.identity,b.identity,32));free(other);ssa_runtime_mod_free(&b);
    other=readfile(argv[5],&n);CHECK(ssa_runtime_mod_load(&b,other,n,rom,rn)==1 && b.kind==SSA_MOD_ARENA && !b.arena_items);free(other);ssa_runtime_mod_free(&b);
    for(int i=6;i<argc;++i){other=readfile(argv[i],&n);CHECK(ssa_runtime_mod_load(&b,other,n,rom,rn)==-1 && !b.kind && !b.arena_storage);free(other);}
    SsaNativeGame *g[2]={calloc(1,sizeof(*g[0])),calloc(1,sizeof(*g[1]))};SsaPcRenderer renderer={0};CHECK(g[0] && g[1] && ssa_pc_renderer_resize(&renderer,320,240)==1);
    for(unsigned i=0;i<2;++i)CHECK(ssa_native_game_init_arena_preview(g[i],rom,rn,a.arena_storage,a.arena_size,2,i,10)==1);
    for(unsigned t=0;t<360;++t){for(unsigned i=0;i<2;++i)CHECK(ssa_native_game_tick(g[i])==1);CHECK(ssa_native_game_arena_checksum(g[0])==ssa_native_game_arena_checksum(g[1]));}
    for(unsigned i=0;i<2;++i){CHECK(ssa_native_game_draw(g[i])==1 && ssa_pc_scene_draw(&renderer,g[i])==1);ssa_native_game_free(g[i]);free(g[i]);}
    ssa_pc_renderer_free(&renderer);ssa_runtime_mod_free(&a);CHECK(!a.kind && !a.arena_storage);ssa_runtime_mod_free(&a);free(rom);
    printf("PASS arena runtime: owned bytes, cancellation, ROM/capability/payload validation, repack identity, release separation, 360-tick agreement, Original/Software; %d malformed packages\n",argc-6);return 0;
}
