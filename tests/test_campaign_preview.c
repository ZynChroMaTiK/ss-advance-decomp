#include "ssa/campaign_preview.h"
#include "../src/preview_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"campaign preview line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static void checksum(uint8_t *bytes){uint32_t c=ssa_preview_crc32(bytes,124);unsigned i;for(i=0;i<4;++i)bytes[124+i]=(uint8_t)(c>>(i*8));}
static unsigned walk(SsaCampaignPreview *c,SsaNativeGame *g){unsigned i;
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
    for(i=0;i<600 && !ssa_campaign_preview_at_exit(c,g);++i)CHECK(ssa_native_game_tick(g)==1);
    CHECK(i>0 && i<600);CHECK(g->players[0].entity.body.x>480*65536);return i;
}
int main(int argc,char **argv){SsaCampaignPreview c={0},restored={0};size_t size,rom_size,i;uint8_t *zip,*rom,save[128],bad[128];
    SsaNativeGame *g=calloc(1,sizeof(*g)),*next=calloc(1,sizeof(*next)),*resumed=calloc(1,sizeof(*resumed));unsigned frames=0;
    CHECK(argc>=3 && g && next && resumed);zip=read_file(argv[2],&size);rom=read_file(argv[1],&rom_size);
    for(i=3;i<(size_t)argc;++i){size_t n;uint8_t *p=read_file(argv[i],&n);CHECK(ssa_campaign_preview_load(&c,p,n)==-1 && !c.storage);free(p);}
    for(i=0;i<size;i+=397)CHECK(ssa_campaign_preview_load(&c,zip,i)==-1 && !c.storage);
    CHECK(ssa_campaign_preview_load(&c,zip,size)==1);CHECK(c.count==2 && !c.index);
    CHECK(ssa_campaign_preview_begin(&c,g,rom,rom_size)==1);CHECK(ssa_campaign_preview_checkpoint(&c,g)==1);
    CHECK(ssa_campaign_checkpoint_encode(&c,save,sizeof(save))==1);
    CHECK(ssa_campaign_preview_advance(&c,g,next)==0);
    g->players[0].inventory.weapons|=4;g->players[0].inventory.ammo[2]=37;g->score=12345;
    frames+=walk(&c,g);g->players[0].inventory.health=47;g->players[0].inventory.stat_c4=20;
    CHECK(ssa_campaign_preview_checkpoint(&c,g)==-1);
    /* A failed construction cannot commit the campaign index or retire old game. */
    CHECK(ssa_campaign_preview_advance(&c,g,g)==-1 && !c.index && c.active==g && g->loaded);
    CHECK(ssa_campaign_preview_advance(&c,g,next)==1 && c.index==1 && c.active==next);
    CHECK(next->score==12345 && next->players[0].inventory.health==100 && next->players[0].inventory.stat_c4==0);
    CHECK((next->players[0].inventory.ammo[2]==37)==(c.inventory_carry!=0));
    CHECK((!!(next->players[0].inventory.weapons&4))==(c.inventory_carry!=0));
    CHECK(!c.entry.journal.weapons && !c.entry.journal.enemies && !c.entry.inventory.pending_count);
    CHECK(ssa_campaign_checkpoint_encode(&c,save,sizeof(save))==1);
    CHECK(ssa_campaign_preview_load(&restored,zip,size)==1);
    for(i=0;i<7;++i){memcpy(bad,save,128);
        if(i==0)bad[8]^=1;else if(i==1)bad[40]=16;else if(i==2)bad[42]=2;else if(i==3)bad[43]=1;
        else if(i==4)bad[90]=1;else if(i==5)bad[76]=11;else bad[46]=bad[47]=0;
        checksum(bad);CHECK(ssa_campaign_checkpoint_decode(&restored,bad,128)==-1 && !restored.has_entry && !restored.index);}
    memcpy(bad,save,128);bad[72]^=1;CHECK(ssa_campaign_checkpoint_decode(&restored,bad,128)==-1);
    CHECK(ssa_campaign_checkpoint_decode(&restored,save,127)==-1);
    CHECK(ssa_campaign_checkpoint_decode(&restored,save,128)==1 && restored.index==1);
    CHECK(ssa_campaign_preview_begin(&restored,resumed,rom,rom_size)==1);
    CHECK(!resumed->frame_game.counter && resumed->players[0].entity.body.x==128*65536 && resumed->score==12345);
    CHECK(ssa_campaign_checkpoint_decode(&restored,save,128)==-1);
    frames+=walk(&restored,resumed);CHECK(ssa_campaign_preview_advance(&restored,resumed,NULL)==2);
    CHECK(ssa_campaign_preview_advance(&restored,resumed,NULL)==0);
    CHECK(ssa_campaign_checkpoint_encode(&restored,save,128)==1);
    ssa_campaign_preview_free(&c);CHECK(ssa_campaign_preview_load(&c,zip,size)==1);
    CHECK(ssa_campaign_checkpoint_decode(&c,save,128)==1 && c.complete && c.index==1);
    CHECK(ssa_campaign_preview_begin(&c,next,rom,rom_size)==-1);
    printf("PASS: campaign carry=%u, %u native walk frames, next-map handoff, entry resume, completion, checkpoint and package rejection\n",c.inventory_carry,frames);
    ssa_campaign_preview_free(&c);ssa_campaign_preview_free(&restored);
    ssa_native_game_free(g);ssa_native_game_free(next);ssa_native_game_free(resumed);free(g);free(next);free(resumed);free(zip);free(rom);return 0;
}
