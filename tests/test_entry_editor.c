#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"entry editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *data;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);data=malloc(n);CHECK(data && fread(data,1,n,f)==(size_t)n);fclose(f);*size=n;return data;}
static void entry(const SsaNativeGame *g){
    CHECK(g->custom.enabled && g->custom.loadout && g->custom.sky);
    CHECK(g->map.sector_tree && g->map.node_count==2 && g->map.leaf_count==3);
    const SsaTextureImage *wall=ssa_texture_assets_image(&g->textures,0,0,0);
    CHECK(wall && wall->width==64 && wall->height==64);
    for(unsigned i=0;i<4096;++i)CHECK(wall->pixels[i]==17);
    CHECK(!strcmp(g->custom.title,"Edited arrival") && !g->custom.tactical[0] && !g->custom.strategic[0]);
    CHECK(g->players[0].inventory.weapons==5 && g->gameplay.weapon.current==3);
    CHECK(g->players[0].inventory.health==150 && g->players[0].inventory.stat_c4==50 && g->players[0].inventory.ammo[2]==40);
    for(unsigned y=0;y<120;++y)for(unsigned x=0;x<640;++x)CHECK(g->custom.sky_pixels[y*640+x]==(uint8_t)((x/16+y/8+7)%256));
    CHECK(!memcmp(g->sky.pixels[0],g->custom.sky_pixels,640));
}
int main(int argc,char **argv){SsaRuntimeMod *mod=calloc(1,sizeof(*mod)),*restored=calloc(1,sizeof(*restored));
    SsaNativeGame *game=calloc(1,sizeof(*game)),*retry=calloc(1,sizeof(*retry));size_t rn,n;uint8_t *rom,*package,save[128];
    CHECK(argc==3 && mod && restored && game && retry);rom=readfile(argv[1],&rn);package=readfile(argv[2],&n);
    CHECK(ssa_runtime_mod_load(mod,package,n,rom,rn)==1 && mod->gameplay && !mod->campaign.inventory_carry);
    CHECK(ssa_campaign_preview_begin(&mod->campaign,game,rom,rn)==1);entry(game);CHECK(ssa_native_game_draw(game)==1);
    CHECK(ssa_campaign_preview_checkpoint(&mod->campaign,game)==1 && ssa_campaign_checkpoint_encode(&mod->campaign,save,sizeof(save))==1);
    game->players[0].inventory.health=1;game->players[0].inventory.ammo[2]=0;
    CHECK(ssa_runtime_mod_load(restored,package,n,rom,rn)==1);free(package);
    CHECK(ssa_campaign_checkpoint_decode(&restored->campaign,save,sizeof(save))==1);
    CHECK(ssa_campaign_preview_begin(&restored->campaign,retry,rom,rn)==1);entry(retry);CHECK(ssa_native_game_draw(retry)==1);
    ssa_pc_input_runtime_focus(&retry->input_runtime,1);ssa_pc_input_runtime_enable(&retry->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&retry->input_runtime,'W',1,0)==1);
    unsigned frames=0;while(frames<600 && !ssa_campaign_preview_at_exit(&restored->campaign,retry)){CHECK(ssa_native_game_tick(retry)==1);++frames;}
    CHECK(frames>0 && frames<600);ssa_native_game_free(game);
    CHECK(ssa_campaign_preview_advance(&restored->campaign,retry,game)==1 && restored->campaign.index==1);
    CHECK(!game->custom.loadout && !game->custom.sky && game->players[0].inventory.health==100 && game->players[0].inventory.stat_c4==0);
    CHECK(!(game->players[0].inventory.weapons&4) && game->players[0].inventory.ammo[2]!=40);
    ssa_native_game_free(game);ssa_native_game_free(retry);ssa_runtime_mod_free(mod);ssa_runtime_mod_free(restored);free(game);free(retry);free(mod);free(restored);free(rom);
    puts("PASS: selected-family exact 4096 wall indices and explicit convex profile, edited title/health/armor/weapon/ammo, exact 76800 sky indices, native sky adoption/draw, owned package, entry checkpoint restoration and next-map inventory reset/original sky fallback");return 0;
}
