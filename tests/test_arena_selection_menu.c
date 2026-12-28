#include "ssa/menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena menu line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void step(SsaMenu *m,unsigned input){m->fading=m->fade_volume=0;CHECK(ssa_menu_step(m,input)==1);m->draw_page=m->page;}
int main(int argc,char **argv){SsaMenu *m=calloc(1,sizeof(*m));SsaModBrowser *b=calloc(1,sizeof(*b));uint8_t *rom=malloc(0x800000);FILE *f;uint16_t *pixels=calloc(38402,2);
    CHECK(argc==2 && m && b && rom && pixels);f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);CHECK(ssa_menu_init(m,rom,0x800000,0)==1);
    b->mod_count=2;b->mods[0].enabled=1;b->arena_count=8;
    for(unsigned i=0;i<8;++i){b->arenas[i].mod=i==1?1:0;b->arenas[i].player_limit=i+1;memset(b->arenas[i].title,'A'+i,63);}
    m->mods=b;m->page=SSA_MENU_MULTIPLAYER;m->selection=3;step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_ARENAS);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->net_arena_choice==1 && m->net_arena_changed && m->page==SSA_MENU_MULTIPLAYER);
    m->net_arena_changed=0;m->selection=3;step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_RIGHT);CHECK(m->selection==7);
    pixels[0]=pixels[38401]=0x1234;CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && pixels[0]==0x1234 && pixels[38401]==0x1234);
    step(m,SSA_MENU_CONFIRM);CHECK(m->net_arena_choice==8); /* Seven-row paging; disabled owner skipped. */
    m->selection=3;step(m,SSA_MENU_CONFIRM);step(m,ssa_menu_pointer(m,32,48,1));CHECK(m->net_arena_choice==1);
    m->selection=3;step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_MULTIPLAYER && m->net_arena_choice==1);
    m->selection=3;step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_CONFIRM);CHECK(!m->net_arena_choice && m->net_arena_changed);
    b->mods[0].enabled=0;m->selection=3;step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_DOWN);CHECK(!m->selection);step(m,SSA_MENU_CONFIRM);CHECK(!m->net_arena_choice);
    m->net_custom_arena=1;m->page=SSA_MENU_HOST;m->selection=0;unsigned map=m->multiplayer.map;step(m,SSA_MENU_RIGHT);CHECK(map==m->multiplayer.map);
    m->net_custom_arena=0;step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_HOST_MAPS);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(map!=m->multiplayer.map && m->page==SSA_MENU_HOST);
    b->mods[0].enabled=1;step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_RIGHT);CHECK(m->selection==8);
    step(m,SSA_MENU_CONFIRM);CHECK(m->net_arena_choice==6 && m->page==SSA_MENU_HOST);
    free(pixels);free(rom);free(b);free(m);puts("PASS arena selector keyboard/pointer, paging, disabled-owner filtering, original selection, bounded drawing and fixed custom-map control");return 0;
}
