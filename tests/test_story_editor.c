#include "ssa/runtime_mod.h"
#include "ssa/mod_screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"story editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *file=fopen(path,"rb");long length;uint8_t *data;
    CHECK(file && !fseek(file,0,SEEK_END));length=ftell(file);CHECK(length>0);rewind(file);data=malloc(length);
    CHECK(data && fread(data,1,length,file)==(size_t)length);fclose(file);*size=(size_t)length;return data;}
static uint32_t hash(const uint16_t *pixels){uint32_t value=2166136261u;for(unsigned i=0;i<240*160;++i)value=(value^pixels[i])*16777619u;return value;}
typedef struct Budget {unsigned calls,stop;} Budget;
static int proceed(void *context){Budget *b=context;return ++b->calls!=b->stop;}
int main(int argc,char **argv){SsaRuntimeMod mod={0};SsaModScreen *screen=calloc(1,sizeof(*screen));uint16_t *pixels=calloc(240*160,sizeof(*pixels));
    size_t rn,n;uint8_t *rom,*package;unsigned checkpoints;Budget budget={0,0};SsaLoadControl control={proceed,&budget};
    CHECK(argc==3 && screen && pixels);rom=readfile(argv[1],&rn);package=readfile(argv[2],&n);
    CHECK(ssa_runtime_mod_load_controlled(&mod,package,n,rom,rn,&control)==1 && mod.presentation);checkpoints=budget.calls;ssa_runtime_mod_free(&mod);
    for(unsigned stop=1;stop<=checkpoints;++stop){budget=(Budget){0,stop};CHECK(ssa_runtime_mod_load_controlled(&mod,package,n,rom,rn,&control)==-1);
        CHECK(budget.calls==stop && !mod.kind && !mod.campaign.storage);}
    CHECK(ssa_runtime_mod_load(&mod,package,n,rom,rn)==1);free(package);
    CHECK(mod.campaign.count==2 && mod.campaign.panel_count==4 && !mod.campaign.inventory_carry);
    CHECK(!strcmp(mod.campaign.map_ids[0],"campaign:map/second") && !strcmp(mod.campaign.map_ids[1],"campaign:map/first"));
    for(unsigned group=0;group<2;++group){SsaModPanel *p=mod.campaign.panels+2*group;unsigned seen=0,frames;uint32_t first,last;
        CHECK(p[0].event==group && p[1].event==group && p[0].map==0 && p[1].map==0);
        CHECK(p[0].ticks==150 && p[1].ticks==180 && p[0].song==0x79 && p[1].song==0x79);
        CHECK(!strcmp(p[0].title,"Edited campaign") && !strcmp(p[0].text,"Arrival\n\nFollow the signal."));
        CHECK(!strcmp(p[1].text,"The next panel.") && memcmp(p[0].pixels,p[1].pixels,128*128*2));
        CHECK(ssa_mod_screen_init(screen,rom,rn,0,p,2,1)==1 && ssa_mod_screen_draw(screen,pixels)==1);first=hash(pixels);
        for(frames=0;frames<20000 && !screen->done;++frames){CHECK(ssa_mod_screen_step(screen,0)>=0);if(screen->screen.story.image<2)seen|=1u<<screen->screen.story.image;
            if(frames==300){CHECK(ssa_mod_screen_draw(screen,pixels)==1);last=hash(pixels);CHECK(first!=last);
                uint32_t scroll=screen->screen.story.scroll;for(unsigned pause=0;pause<20;++pause)CHECK(ssa_mod_screen_step(screen,0x40)>=0);
                CHECK(screen->screen.story.scroll==scroll);}}
        CHECK(frames<20000 && screen->done && seen==3 && screen->screen.story.index==2);
        CHECK(ssa_mod_screen_init(screen,rom,rn,0,p,2,1)==1);for(frames=0;frames<150;++frames)CHECK(ssa_mod_screen_step(screen,0)>=0);
        CHECK(ssa_mod_screen_step(screen,0x10000)>=0);for(frames=0;frames<500 && !screen->done;++frames)CHECK(ssa_mod_screen_step(screen,0)>=0);CHECK(screen->done);
    }
    ssa_runtime_mod_free(&mod);free(screen);free(pixels);free(rom);
    puts("PASS: edited map order, inventory policy, intro/chapter bindings, two-panel image/text/timing, native story draw/scroll/pause/skip and cancellation at every admission checkpoint");return 0;
}
