#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"package editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *data;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);data=malloc(n);CHECK(data && fread(data,1,n,f)==(size_t)n);fclose(f);*size=n;return data;}
int main(int argc,char **argv){
    SsaRuntimeMod *old=calloc(1,sizeof(*old)),*edited=calloc(1,sizeof(*edited)),*restored=calloc(1,sizeof(*restored));
    SsaNativeGame *game=calloc(1,sizeof(*game));size_t rn,n;uint8_t *rom,*bytes,checkpoint[128];
    CHECK(argc==4 && old && edited && restored && game);rom=readfile(argv[1],&rn);
    bytes=readfile(argv[2],&n);CHECK(ssa_runtime_mod_load(old,bytes,n,rom,rn)==1);free(bytes);
    bytes=readfile(argv[3],&n);CHECK(ssa_runtime_mod_load(edited,bytes,n,rom,rn)==1);free(bytes);
    CHECK(!strcmp(old->id,"campaign") && !strcmp(edited->id,old->id));
    CHECK(!strcmp(edited->title,"Edited package") && !strcmp(edited->release,"2.3.4"));
    CHECK(memcmp(old->identity,edited->identity,32));
    CHECK(ssa_campaign_preview_begin(&old->campaign,game,rom,rn)==1 && ssa_native_game_draw(game)==1);
    CHECK(ssa_campaign_preview_checkpoint(&old->campaign,game)==1 && ssa_campaign_checkpoint_encode(&old->campaign,checkpoint,sizeof(checkpoint))==1);
    CHECK(ssa_campaign_checkpoint_decode(&edited->campaign,checkpoint,sizeof(checkpoint))==-1);
    ssa_native_game_free(game);
    CHECK(ssa_campaign_preview_begin(&edited->campaign,game,rom,rn)==1 && ssa_native_game_draw(game)==1);
    CHECK(ssa_campaign_preview_checkpoint(&edited->campaign,game)==1 && ssa_campaign_checkpoint_encode(&edited->campaign,checkpoint,sizeof(checkpoint))==1);
    CHECK(ssa_campaign_checkpoint_decode(&edited->campaign,checkpoint,sizeof(checkpoint))==-1); /* Active sessions cannot be overwritten. */
    bytes=readfile(argv[3],&n);CHECK(ssa_runtime_mod_load(restored,bytes,n,rom,rn)==1);free(bytes);
    CHECK(ssa_campaign_checkpoint_decode(&restored->campaign,checkpoint,sizeof(checkpoint))==1);
    ssa_native_game_free(game);CHECK(ssa_campaign_preview_begin(&restored->campaign,game,rom,rn)==1);
    ssa_pc_input_runtime_focus(&game->input_runtime,1);ssa_pc_input_runtime_enable(&game->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&game->input_runtime,'W',1,0)==1);
    unsigned frames=0;while(frames<600 && !ssa_campaign_preview_at_exit(&restored->campaign,game)){CHECK(ssa_native_game_tick(game)==1);++frames;}
    CHECK(frames>0 && frames<600);
    ssa_native_game_free(game);ssa_runtime_mod_free(old);ssa_runtime_mod_free(edited);ssa_runtime_mod_free(restored);free(old);free(edited);free(restored);free(game);free(rom);
    puts("PASS: exact edited title/release, unchanged package ID, new exported identity, old-checkpoint rejection, new checkpoint, native entry/draw and exit movement");return 0;
}
