#include "ssa/menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;static uint16_t pixels[38400],before[38400];
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"level menu line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void draw(SsaMenu *m){unsigned selection=m->selection,scroll=m->level_scroll;CHECK(ssa_menu_draw(m,pixels,38400)==1);CHECK(selection==m->selection && scroll==m->level_scroll);}
static void capture(const char *directory,const char *name){
    if(!directory)return;char path[1024];snprintf(path,sizeof path,"%s/%s.ppm",directory,name);FILE *f=fopen(path,"wb");CHECK(f);
    fprintf(f,"P6\n240 160\n255\n");for(unsigned i=0;i<38400;++i){unsigned p=pixels[i];uint8_t rgb[3]={(p&31)*255/31,((p>>5)&31)*255/31,((p>>10)&31)*255/31};CHECK(fwrite(rgb,1,3,f)==3);}CHECK(!fclose(f));
}
int main(int argc,char **argv){
    CHECK(argc==2 || argc==3);uint8_t *rom=malloc(0x800000);SsaMenu *m=calloc(1,sizeof *m);static SsaLevelProgress progress;static SsaModBrowser mods;
    FILE *f=fopen(argv[1],"rb");CHECK(f && rom && m && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_menu_init(m,rom,0x800000,0)==1);m->page=m->draw_page=SSA_MENU_LEVEL_SELECT;m->completed_levels=0xfff;
    m->fading=m->fade_volume=0;m->logo_y=-64;m->level_progress=&progress;
    draw(m);memcpy(before,pixels,sizeof before);
    CHECK(ssa_level_progress_complete(&progress,ssa_advance_progress_key,12,0,SSA_ENEMY_BALANCE_SE1,5)==1);
    draw(m);CHECK(!memcmp(before,pixels,sizeof before)); /* Classic completion never appears in Original. */
    CHECK(ssa_level_progress_complete(&progress,ssa_advance_progress_key,12,0,0,2)==1);draw(m);
    unsigned changes=0;for(unsigned i=0;i<38400;++i)if(pixels[i]!=before[i]){++changes;CHECK(i%240>=144 && i/240>=32 && i/240<40);}CHECK(changes);
    CHECK(ssa_menu_pointer(m,24,36,1)==SSA_MENU_CONFIRM && !m->selection);
    CHECK(ssa_menu_pointer(m,215,52,1)==SSA_MENU_CONFIRM && m->selection==1);
    CHECK(!ssa_menu_pointer(m,15,52,1));
    SsaAchievements previous={0};previous.mental_levels=1u<<1;m->achievements=&previous;
    draw(m);memcpy(before,pixels,sizeof before);m->achievements=NULL;draw(m);CHECK(!memcmp(before,pixels,sizeof before));
    m->settings.alternate_balance=1;draw(m);memcpy(before,pixels,sizeof before);m->achievements=&previous;draw(m);
    changes=0;for(unsigned i=0;i<38400;++i)if(pixels[i]!=before[i]){++changes;CHECK(i%240>=144 && i/240>=48 && i/240<56);}CHECK(changes);
    m->achievements=NULL;
    for(unsigned level=0;level<12;++level){
        CHECK(ssa_level_progress_complete(&progress,ssa_advance_progress_key,12,level,0,level%3)>=0);
        CHECK(ssa_level_progress_complete(&progress,ssa_advance_progress_key,12,level,SSA_ENEMY_BALANCE_SE1,level%6)>=0);
    }
    const char *dir=argc==3?argv[2]:NULL;char name[64];
    for(unsigned language=0;language<3;++language)for(unsigned mode=0;mode<2;++mode)for(unsigned end=0;end<2;++end){
        m->language=language;m->settings.alternate_balance=mode;m->selection=end?11:0;m->level_scroll=end?5:0;
        draw(m);snprintf(name,sizeof name,"base-language%u-mode%u-%s",language,mode,end?"bottom":"top");capture(dir,name);
        CHECK(ssa_menu_pointer(m,215,36,1)==SSA_MENU_CONFIRM && m->selection==(end?5u:0u));
        unsigned prior=m->selection;CHECK(!ssa_menu_pointer(m,228,36,1) && m->selection==prior);
    }
    m->mods=&mods;m->custom_campaign=0;mods.mod_count=1;mods.mods[0].enabled=1;mods.campaign_count=1;
    SsaBrowserCampaign *c=&mods.campaigns[0];c->identity[0]=77;c->count=12;c->completed=0x3f;strcpy(c->title,"Custom campaign");
    for(unsigned level=0;level<12;++level){snprintf(c->levels[level],64,"Custom level %u with a long name",level+1);
        CHECK(ssa_level_progress_complete(&progress,c->identity,12,level,0,level%3)>=0);
        CHECK(ssa_level_progress_complete(&progress,c->identity,12,level,SSA_ENEMY_BALANCE_SE1,level%6)>=0);}
    m->page=m->draw_page=SSA_MENU_CUSTOM_LEVELS;m->selection=11;m->level_scroll=5;
    for(unsigned mode=0;mode<2;++mode){m->settings.alternate_balance=mode;draw(m);snprintf(name,sizeof name,"custom-mode%u",mode);capture(dir,name);}
    CHECK(ssa_menu_pointer(m,215,132,1)==SSA_MENU_CONFIRM && m->selection==11);
    CHECK(ssa_menu_step(m,SSA_MENU_CONFIRM)==1 && m->page==SSA_MENU_CUSTOM_LEVELS && !m->custom_start); /* Locked rows stay locked. */
    m->mods=NULL;m->page=m->draw_page=SSA_MENU_LEVEL_SELECT;m->completed_levels=1u<<5;m->selection=1;m->level_scroll=0;
    CHECK(ssa_menu_pointer(m,215,52,1)==SSA_MENU_CONFIRM && ssa_menu_step(m,SSA_MENU_CONFIRM)==1 && m->level==6);
    free(m);free(rom);printf("PASS level menu: %u checks; mode isolation, right-column bounds, languages, custom locks, sparse rows and pointer selection\n",checks);return 0;
}
