#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"event XM line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;void *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);
    CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv){SsaRuntimeMod m={0};SsaNativeGame *g=calloc(1,sizeof *g);size_t rn,n;uint8_t *rom,*data;
    uint64_t seen=0;unsigned slot=0,changes=0,i;const unsigned expected[]={1,65535,0};
    CHECK(argc>=4 && g);rom=read_file(argv[1],&rn);data=read_file(argv[2],&n);
    CHECK(ssa_runtime_mod_load(&m,data,n,rom,rn)==1 && m.event_music && m.campaign.event_music_count==2);free(data);
    CHECK(m.campaign.music[0]==m.campaign.event_tracks[0] && !m.campaign.music[1]);
    CHECK(ssa_campaign_preview_begin(&m.campaign,g,rom,rn)==1);
    for(i=0;i<30 && changes<3;++i){CHECK(ssa_native_game_tick(g)==1);int event=ssa_campaign_music_event(&m.campaign,g,&seen,&slot);
        CHECK(event>=0);if(event){CHECK(slot==expected[changes++]);CHECK(ssa_campaign_music_event(&m.campaign,g,&seen,&slot)==0);}}
    CHECK(changes==3 && seen==7);
    seen=0;CHECK(ssa_campaign_music_event(&m.campaign,g,&seen,&slot)==1 && slot==0); /* Highest simultaneous event wins. */
    seen=0;g->frame_game.flags|=1;CHECK(ssa_campaign_music_event(&m.campaign,g,&seen,&slot)==0 && !seen);g->frame_game.flags&=~1u;
    g->finished=1;CHECK(ssa_campaign_music_event(&m.campaign,g,&seen,&slot)==0 && !seen);
    ssa_native_game_free(g);memset(g,0,sizeof *g);CHECK(ssa_campaign_preview_begin(&m.campaign,g,rom,rn)==1 && !g->custom.events_fired);
    ssa_native_game_free(g);ssa_runtime_mod_free(&m);
    data=read_file(argv[3],&n);CHECK(ssa_runtime_mod_load(&m,data,n,rom,rn)==1 && m.campaign.event_music_count==64);free(data);
    for(i=0;i<64;++i)CHECK(m.campaign.music_events[0][i]==i+1);ssa_runtime_mod_free(&m);
    for(i=4;i<(unsigned)argc;++i){data=read_file(argv[i],&n);CHECK(ssa_runtime_mod_load(&m,data,n,rom,rn)==-1 && !m.kind);free(data);}
    free(g);free(rom);puts("PASS: event XM admission, real event ticks, stop/resume, single firing, simultaneous priority, pause/completion and retry reset");return 0;
}
