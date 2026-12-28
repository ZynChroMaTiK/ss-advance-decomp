#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"runtime mod line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
typedef struct Budget {unsigned calls,stop;} Budget;
static int proceed(void *context){Budget *b=context;return ++b->calls!=b->stop;}
int main(int argc,char **argv){SsaRuntimeMod a={0},b={0};size_t n,rom_size,size,i;uint8_t *rom,*bytes,*other,checkpoint[128];
    SsaNativeGame *g=calloc(1,sizeof(*g));CHECK(argc>=5 && g);rom=read_file(argv[1],&rom_size);bytes=read_file(argv[2],&size);
    {Budget budget={0,0};SsaLoadControl control={proceed,&budget};SsaRuntimeMod checked={0};unsigned checkpoints;
        CHECK(ssa_runtime_mod_load_controlled(&checked,bytes,size,rom,rom_size,&control)==1);
        checkpoints=budget.calls;CHECK(checkpoints>=3);ssa_runtime_mod_free(&checked);
        for(unsigned stop=1;stop<=checkpoints;++stop){budget=(Budget){0,stop};
            CHECK(ssa_runtime_mod_load_controlled(&checked,bytes,size,rom,rom_size,&control)==-1);
            CHECK(budget.calls==stop && !checked.kind && !checked.campaign.storage && !checked.graphics.storage && !checked.textures.storage);}
    }
    for(i=5;i<(size_t)argc;++i){other=read_file(argv[i],&n);CHECK(ssa_runtime_mod_load(&a,other,n,rom,rom_size)==-1 && !a.kind && !a.campaign.storage && !a.textures.storage);free(other);}
    for(i=0;i<size;i+=997)CHECK(ssa_runtime_mod_load(&a,bytes,i,rom,rom_size)==-1 && !a.kind);
    rom[0]^=1;CHECK(ssa_runtime_mod_load(&a,bytes,size,rom,rom_size)==-1);rom[0]^=1;
    CHECK(ssa_runtime_mod_load(&a,bytes,size,rom,rom_size)==1);
    CHECK(ssa_runtime_mod_load(&a,bytes,size,rom,rom_size)==-1); /* No replacement of live ownership. */
    memset(bytes,0,size);free(bytes);other=read_file(argv[3],&n);
    CHECK(ssa_runtime_mod_load(&b,other,n,rom,rom_size)==1 && !memcmp(a.identity,b.identity,32));free(other);ssa_runtime_mod_free(&b);
    other=read_file(argv[4],&n);CHECK(ssa_runtime_mod_load(&b,other,n,rom,rom_size)==1 && memcmp(a.identity,b.identity,32));free(other);
    if(a.kind==SSA_MOD_CAMPAIGN){
        CHECK(ssa_campaign_preview_begin(&a.campaign,g,rom,rom_size)==1);
        if(a.combined_graphics)CHECK(a.graphics.count && ssa_graphics_overrides_apply(&a.graphics,g)==1);
        CHECK(ssa_campaign_preview_checkpoint(&a.campaign,g)==1 && ssa_campaign_checkpoint_encode(&a.campaign,checkpoint,128)==1);
        CHECK(ssa_campaign_checkpoint_decode(&b.campaign,checkpoint,128)==-1);
        ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
        CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
        for(i=0;i<600 && !ssa_campaign_preview_at_exit(&a.campaign,g);++i)CHECK(ssa_native_game_tick(g)==1);
        CHECK(i && i<600);
    }else if(a.kind==SSA_MOD_GRAPHICS){
        CHECK(ssa_native_game_init_campaign(g,rom,rom_size,ssa_graphics_overrides_family_mask(&a.graphics)==2?6:0,1,NULL)==1);
        CHECK(ssa_graphics_overrides_apply(&a.graphics,g)==1 && ssa_native_game_tick(g)==1);
    }else{
        CHECK(a.kind==SSA_MOD_TEXTURES);
        CHECK(ssa_native_game_init_campaign(g,rom,rom_size,a.textures.family?6:0,1,NULL)==1);
        CHECK(ssa_texture_overrides_apply(&a.textures,g)==1);
        CHECK(ssa_native_game_tick(g)==1);
    }
    printf("PASS: runtime mod kind%u, owned consumer playback, metadata-independent identity, release-bound checkpoints and %d malformed packages\n",a.kind,argc-5);
    ssa_native_game_free(g);free(g);ssa_runtime_mod_free(&a);ssa_runtime_mod_free(&b);free(rom);return 0;
}
