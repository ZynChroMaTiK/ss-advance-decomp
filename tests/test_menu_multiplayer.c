#include "ssa/menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"multiplayer menu line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint16_t pixels[38402];
static void step(SsaMenu *m,unsigned in){CHECK(ssa_menu_step(m,in)==1);pixels[0]=123;pixels[38401]=456;
    CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && pixels[0]==123 && pixels[38401]==456);}
static void type(SsaMenu *m,const char *s){for(;*s;++s)CHECK(ssa_menu_text(m,(unsigned char)*s)==1);}
static void editor_owner_checks(SsaMenu *m,const uint8_t *rom){
    memset(m,0,sizeof *m);CHECK(ssa_menu_init(m,rom,0x800000,0)==1);
    m->page=m->draw_page=SSA_MENU_HOST;m->selection=2;m->multiplayer.players=16;
    step(m,0);type(m,"1");CHECK(m->multiplayer.players==16);
    /* Frontend page changes must commit the previous field to its original
     * owner, even when the new page selects a field in the same row. */
    m->page=m->draw_page=SSA_MENU_COOP;m->selection=2;m->coop.players=8;m->coop.min_players=4;
    type(m,"6");CHECK(m->multiplayer.players==1 && m->multiplayer.min_players==1 && m->coop.players==8);
    step(m,SSA_MENU_CONFIRM);CHECK(m->coop.players==6 && m->coop.min_players==4 && m->selection==3);
    m->page=m->draw_page=SSA_MENU_HOST;m->selection=4;step(m,0);type(m,"123");
    m->page=m->draw_page=SSA_MENU_JOIN;m->selection=1;step(m,0);type(m,"9");
    CHECK(!strcmp(m->multiplayer.port,"9")); /* New page starts a fresh edit. */
    CHECK(!ssa_menu_text(m,'.') && !ssa_menu_text(m,'x'));
    m->selection=0;step(m,0);type(m,"127.0.0.1");CHECK(!strcmp(m->multiplayer.address,"127.0.0.1"));
    m->page=m->draw_page=SSA_MENU_PLAYER;m->selection=0;step(m,0);type(m,"Sam #1!");
    CHECK(!strcmp(m->multiplayer.name,"Sam #1!"));
}
static void host_address_and_footer(SsaMenu *m,const uint8_t *rom){
    memset(m,0,sizeof *m);
    CHECK(ssa_menu_init(m,rom,0x800000,0)==1);
    m->page=m->draw_page=SSA_MENU_MULTIPLAYER;m->selection=0;
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_JOIN);type(m,"999.");
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);
    CHECK(!m->net_action && m->net_status[0]);
    step(m,SSA_MENU_BACK);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_CONFIRM);
    CHECK(m->page==SSA_MENU_HOST);
    for(unsigned row=0;row<6;++row)step(m,SSA_MENU_DOWN);
    step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_NET_HOST && !strcmp(m->multiplayer.address,"999."));
    strcpy(m->multiplayer.port,"0");step(m,SSA_MENU_CONFIRM);CHECK(!m->net_action && m->net_status[0]);
    strcpy(m->multiplayer.port,"65536");step(m,SSA_MENU_CONFIRM);CHECK(!m->net_action);
    strcpy(m->multiplayer.port,"24791");m->multiplayer.min_players=m->multiplayer.players+1;
    step(m,SSA_MENU_CONFIRM);CHECK(!m->net_action);
    m->multiplayer.min_players=1;step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_NET_HOST);
    step(m,SSA_MENU_BACK);step(m,SSA_MENU_BACK);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_JOIN);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(!m->net_action);
    strcpy(m->multiplayer.address,"127.0.0.1");step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_NET_JOIN);
    /* Only the selected row above the footer should change. The removed
     * renderer hint must not replace a title or status on the last row. */
    SsaModBrowser *mods=calloc(1,sizeof *mods);uint16_t footer[240*20];CHECK(mods);
    m->page=m->draw_page=SSA_MENU_MULTIPLAYER;m->fade_volume=m->fading=0;m->net_status[0]=0;m->mods=NULL;
    for(unsigned arena=0;arena<2;++arena)for(unsigned status=0;status<2;++status){
        m->mods=arena?mods:NULL;mods->arena_count=1;
        strcpy(m->net_arena_title,arena?"Audit arena title":"");strcpy(m->net_status,status?"Audit status":"");
        m->selection=0;CHECK(ssa_menu_draw(m,pixels+1,38400)==1);
        memcpy(footer,pixels+1+240*140,sizeof footer);
        m->selection=arena?3:2;CHECK(ssa_menu_draw(m,pixels+1,38400)==1);
        CHECK(!memcmp(footer,pixels+1+240*140,sizeof footer));
    }
    m->mods=NULL;free(mods);
}
static void config_hash(uint8_t bytes[64]){uint32_t h=2166136261u;unsigned i;
    for(i=0;i<60;++i)h=(h^bytes[i])*16777619u;for(i=0;i<4;++i)bytes[60+i]=(uint8_t)(h>>(8*i));}
#include "test_menu_lists.inc"
#include "test_menu_difficulties.inc"
int main(int argc,char **argv){SsaMenu *m=calloc(1,sizeof(*m));SsaMultiplayerConfig c,copy;uint8_t bytes[64],*rom=malloc(0x800000);FILE *f;unsigned i;
    CHECK(argc==2 && m && rom);f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    ssa_multiplayer_defaults(&c);CHECK(ssa_multiplayer_valid(&c));CHECK(ssa_multiplayer_encode(&c,bytes,64)==1);
    CHECK(c.min_players==2 && bytes[4]==4);c.rules=SSA_ARENA_RULES_ALL;c.min_players=3;
    CHECK(ssa_multiplayer_encode(&c,bytes,64)==1 && ssa_multiplayer_decode(&copy,bytes,64)==1 && copy.min_players==3 && copy.rules==SSA_ARENA_RULES_ALL);
    for(i=1;i<=3;++i){bytes[4]=(uint8_t)i;config_hash(bytes);CHECK(ssa_multiplayer_decode(&copy,bytes,64)==1 && copy.min_players==2);}
    c.min_players=0;CHECK(ssa_multiplayer_encode(&c,bytes,64)==-1);c.min_players=5;CHECK(ssa_multiplayer_encode(&c,bytes,64)==-1);
    c.min_players=2;CHECK(ssa_multiplayer_encode(&c,bytes,64)==1);
    CHECK(ssa_multiplayer_decode(&copy,bytes,64)==1 && !memcmp(&c,&copy,sizeof c));bytes[25]^=1;CHECK(ssa_multiplayer_decode(&copy,bytes,64)==-1);
    CHECK(!ssa_multiplayer_host_valid(NULL));
    strcpy(c.address,"256.0.0.1");CHECK(!ssa_multiplayer_valid(&c) && ssa_multiplayer_host_valid(&c));
    memset(c.address,'9',sizeof c.address);CHECK(!ssa_multiplayer_valid(&c) && ssa_multiplayer_host_valid(&c));
    strcpy(c.address,"127.0.0.1");strcpy(c.port,"65536");CHECK(!ssa_multiplayer_valid(&c) && !ssa_multiplayer_host_valid(&c));
    CHECK(ssa_menu_init(m,rom,0x800000,1)==1);m->page=SSA_MENU_MAIN;m->selection=1;step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_MULTIPLAYER);
    step(m,0);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_HOST_MODE);
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_HOST);
    step(m,SSA_MENU_RIGHT);CHECK(!m->multiplayer.map && m->page==SSA_MENU_HOST);
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_HOST_MAPS);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_BACK);CHECK(!m->multiplayer.map && m->page==SSA_MENU_HOST);
    step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->multiplayer.map==1 && m->page==SSA_MENU_HOST);
    step(m,SSA_MENU_DOWN);type(m,"99");step(m,SSA_MENU_CONFIRM);
    CHECK(m->multiplayer.min_players==4 && m->selection==2);
    type(m,"16");step(m,SSA_MENU_CONFIRM);CHECK(m->multiplayer.players==16 && m->selection==3);
    type(m,"999");CHECK(ssa_menu_text(m,'1')==0 && ssa_menu_text(m,'a')==0);
    step(m,SSA_MENU_CONFIRM);CHECK(m->multiplayer.kills==100 && m->selection==4);
    step(m,SSA_MENU_UP);type(m,"0");step(m,SSA_MENU_UP);CHECK(m->multiplayer.kills==1 && m->selection==2);
    type(m,"1");step(m,SSA_MENU_CONFIRM);CHECK(m->multiplayer.players==1 && m->multiplayer.min_players==1);
    type(m,"35");step(m,SSA_MENU_LEFT);CHECK(ssa_menu_text(m,8)==1 && !strcmp(m->net_number,"5"));
    CHECK(ssa_menu_text(m,'2')==1 && !strcmp(m->net_number,"25"));
    CHECK(ssa_menu_pointer(m,120,108,0)==0 && m->selection==4 && m->multiplayer.kills==25);
    type(m,"23456");CHECK(!strcmp(m->multiplayer.port,"23456"));step(m,SSA_MENU_CONFIRM);CHECK(m->selection==5);
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_HOST_SETTINGS);
    static const unsigned rule_order[]={SSA_ARENA_ENHANCED_WEAPONS,SSA_ARENA_VERTICAL_AIM,SSA_ARENA_JUMP,SSA_ARENA_THIRDPERSON};
    for(i=0;i<4;++i){unsigned old=m->multiplayer.rules;step(m,SSA_MENU_CONFIRM);
        CHECK(m->multiplayer.rules==(old^rule_order[i]));step(m,SSA_MENU_DOWN);}
    step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_HOST && m->selection==5);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_NET_HOST);step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_HOST_MODE);step(m,SSA_MENU_BACK);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_PLAYER);
    type(m,"Black Sam");CHECK(!strcmp(m->multiplayer.name,"Black Sam"));step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_RIGHT);CHECK(m->multiplayer.color==4);
    for(i=0;i<16;++i){step(m,SSA_MENU_RIGHT);CHECK(m->multiplayer.color<16);}
    CHECK(ssa_menu_pointer(m,24+7*24+4,124,1)==0 && m->multiplayer.color==15);
    SsaAchievements achievements={0};m->achievements=&achievements;
    CHECK(!ssa_menu_pointer(m,28,140,1) && m->multiplayer.color==15);
    achievements.mental_levels=0xfff;step(m,SSA_MENU_RIGHT);CHECK(m->multiplayer.color==16);
    step(m,SSA_MENU_RIGHT);CHECK(!m->multiplayer.color);
    CHECK(!ssa_menu_pointer(m,28,140,1) && m->multiplayer.color==16);
    {uint8_t bytes[64];SsaMultiplayerConfig decoded={0};CHECK(ssa_multiplayer_encode(&m->multiplayer,bytes,64)==1 && bytes[4]==5);
     CHECK(ssa_multiplayer_decode(&decoded,bytes,64)==1 && decoded.color==16);}
    m->achievements=NULL;m->multiplayer.color=15;
    step(m,SSA_MENU_BACK);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_JOIN);
    step(m,0);CHECK(ssa_menu_pointer(m,120,50,1)==0 && !m->selection);
    type(m,"192.168.1.42");CHECK(!strcmp(m->multiplayer.address,"192.168.1.42"));
    m->canvas.glyph_count=0;ssa_map_view_text_line(&m->canvas,"127.0.0.1",0,0,1,3);CHECK(m->canvas.glyph_count==9 && m->canvas.glyphs[8].x<50);step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_NET_JOIN);
    m->net_roster_count=16;for(i=0;i<16;++i){memcpy(m->net_names[i],"WWWWWWWWWWWWWWWWWWWWWWWW",25);m->net_colors[i]=(uint8_t)i;}
    m->page=m->draw_page=SSA_MENU_LOBBY;m->selection=0;m->net_host=1;m->net_connected=1;step(m,SSA_MENU_CONFIRM);CHECK(!m->net_action);
    CHECK(!ssa_menu_pointer(m,120,124,1));m->net_can_start=1;step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_NET_START);
    step(m,SSA_MENU_BACK);CHECK(m->net_action==SSA_MENU_NET_CANCEL);
    static SsaCoopCatalog catalogue;catalogue.count=2;
    for(i=0;i<2;++i){SsaBrowserCampaign *entry=&catalogue.campaigns[i];entry->count=i?3:12;
        snprintf(entry->title,64,"%s",i?"Loaded campaign":"Serious Sam Advance");
        for(unsigned level=0;level<entry->count;++level)snprintf(entry->levels[level],64,"Map %u",level+1);}
    m->coop_catalog=&catalogue;m->page=m->draw_page=SSA_MENU_HOST_MODE;m->selection=1;
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_COOP && m->coop.players==2 && m->coop.maps==12);
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_COOP_CAMPAIGNS);
    step(m,SSA_MENU_DOWN);CHECK(m->selection==1 && !m->coop.campaign);
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_COOP_LEVELS);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_COOP_CAMPAIGNS && m->selection==1 && !m->coop.campaign);
    step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);
    CHECK(m->page==SSA_MENU_COOP && m->coop.campaign==1 && m->coop.map==2 && m->coop.maps==3);
    SsaMultiplayerConfig saved_dm=m->multiplayer;
    step(m,SSA_MENU_DOWN);type(m,"99");CHECK(ssa_menu_text(m,'x')==0);step(m,SSA_MENU_CONFIRM);
    CHECK(m->coop.min_players==2 && m->selection==2);
    type(m,"999");step(m,SSA_MENU_CONFIRM);CHECK(m->coop.players==16 && m->selection==3);
    step(m,SSA_MENU_UP);step(m,SSA_MENU_UP);type(m,"8");step(m,SSA_MENU_CONFIRM);CHECK(m->coop.min_players==8);
    type(m,"4");step(m,SSA_MENU_CONFIRM);CHECK(m->coop.players==4 && m->coop.min_players==4);
    step(m,SSA_MENU_UP);type(m,"0");step(m,SSA_MENU_CONFIRM);CHECK(m->coop.players==1 && m->coop.min_players==1);
    step(m,SSA_MENU_UP);step(m,SSA_MENU_LEFT);CHECK(m->coop.players==16);
    step(m,SSA_MENU_RIGHT);CHECK(m->coop.players==1);step(m,SSA_MENU_CONFIRM);
    type(m,"24681");step(m,SSA_MENU_CONFIRM);CHECK(m->selection==4 && !strcmp(m->coop.port,"24681"));
    CHECK(ssa_multiplayer_equal(&saved_dm,&m->multiplayer));
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_COOP_SETTINGS);
    unsigned deathmatch_rules=m->multiplayer.rules;
    CHECK(m->selection==0 && m->coop.difficulty==1);
    step(m,SSA_MENU_RIGHT);CHECK(m->coop.difficulty==2);
    step(m,SSA_MENU_CONFIRM);CHECK(m->coop.difficulty==0);
    step(m,SSA_MENU_LEFT);CHECK(m->coop.difficulty==2);
    CHECK(!ssa_menu_text(m,'0') && m->coop.difficulty==2);
    step(m,ssa_menu_pointer(m,160,48,1));CHECK(m->coop.difficulty==0);
    m->coop.join=1;step(m,SSA_MENU_RIGHT);step(m,SSA_MENU_CONFIRM);CHECK(m->coop.difficulty==0);
    m->coop.join=0;step(m,SSA_MENU_RIGHT);CHECK(m->coop.difficulty==1 && m->multiplayer.rules==deathmatch_rules);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->coop.friendly_fire==1 && m->multiplayer.rules==deathmatch_rules);
    step(m,SSA_MENU_DOWN);
    for(i=0;i<4;++i){unsigned old=m->coop.rules;step(m,SSA_MENU_CONFIRM);CHECK(m->coop.rules==(old^rule_order[i]));step(m,SSA_MENU_DOWN);}
    CHECK(m->selection==6 && !(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE));
    step(m,SSA_MENU_CONFIRM);CHECK(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE);
    m->coop.join=1;step(m,SSA_MENU_LEFT);CHECK(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE);
    m->coop.join=0;step(m,ssa_menu_pointer(m,160,142,1));CHECK(!(m->coop.rules&SSA_COOP_ALTERNATE_BALANCE));
    CHECK(m->multiplayer.rules==deathmatch_rules);
    step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_COOP && m->selection==4);
    step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->net_action==SSA_MENU_COOP_READY);
    SsaCoopSetup chosen=m->coop;step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_HOST_MODE && !memcmp(&chosen,&m->coop,sizeof chosen));
    m->page=m->draw_page=SSA_MENU_COOP_LOBBY;m->net_host=0;m->net_can_start=1;
    for(i=0;i<2;++i){m->selection=i;step(m,SSA_MENU_CONFIRM);step(m,SSA_MENU_LEFT);step(m,SSA_MENU_RIGHT);
        CHECK(!m->net_action && !memcmp(&chosen,&m->coop,sizeof chosen));}
    list_checks(m);
    host_address_and_footer(m,rom);
    editor_owner_checks(m,rom);
    difficulty_menus(m,rom);
    /* Reverse pointer cycling follows keyboard value semantics without
     * activating host/join buttons or opening the map selector. */
    m->page=m->draw_page=SSA_MENU_HOST;m->selection=0;
    CHECK(!ssa_menu_pointer(m,160,34,2) && m->page==SSA_MENU_HOST);
    m->multiplayer.kills=20;step(m,ssa_menu_pointer(m,160,90,2));CHECK(m->multiplayer.kills==19);
    m->page=m->draw_page=SSA_MENU_HOST_SETTINGS;m->multiplayer.rules=0;
    step(m,ssa_menu_pointer(m,160,42,2));CHECK(m->multiplayer.rules&SSA_ARENA_ENHANCED_WEAPONS);
    m->page=m->draw_page=SSA_MENU_JOIN;m->selection=0;
    CHECK(!ssa_menu_pointer(m,120,121,2) && m->page==SSA_MENU_JOIN);
    CHECK(ssa_menu_pointer(m,120,121,1)==SSA_MENU_CONFIRM && m->selection==2);
    m->page=m->draw_page=SSA_MENU_HOST_MODE;
    CHECK(ssa_menu_pointer(m,120,73,1)==SSA_MENU_CONFIRM && m->selection==0);
    CHECK(!ssa_menu_pointer(m,120,91,1));
    CHECK(ssa_menu_pointer(m,120,97,1)==SSA_MENU_CONFIRM && m->selection==1);
    free(m);free(rom);puts("PASS multiplayer menu: navigation, text entry, mouse colors, bounds, host-only campaign/level selectors, lobby actions and saved profile validation");return 0;
}
