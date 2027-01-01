#include "native_player_access.h"
#include "ssa/coop_preview.h"
#include "ssa/room_preview.h"
#include "ssa/enemy_balance.h"
#include "preview_digest.h"
#include <stdlib.h>
#include <string.h>
static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static int s16(const uint8_t *p){unsigned n=u16(p);return n<32768?(int)n:(int)n-65536;}
static uint32_t u32(const uint8_t *p){return u16(p)|(uint32_t)u16(p+2)<<16;}
static int span(size_t size,size_t at,size_t n){return at<=size && n<=size-at;}
typedef struct Entry {const uint8_t *p;size_t size,offset;uint32_t crc;} Entry;
/* Two legacy entries, optionally including original audio banks. No extraction,
 * links, extras or ZIP64. The final directory declares the exact canonical count. */
static int archive(const uint8_t *p,size_t n,Entry *e,unsigned count){
    static const char *names[]={"campaign.zip","spawns.bin","original-sounds.bin","original-music.bin"};
    static const unsigned limits[]={64u*1024u*1024u,4144,SSA_SOUND_BANK_MAX,SSA_MUSIC_BANK_LIMIT};
    unsigned order[4]={0,3,2,1};
    size_t at=0,central;unsigned i;
    if(!p || n<22 || count<2 || count>4)return 0;
    order[count-1]=1;
    for(i=0;i<count;++i){
        /* With one bank the name length distinguishes music from sounds.
         * Check the entire local name and central copy against the same order. */
        if(count==3 && i==1 && span(n,at,30) && u16(p+at+26)==strlen(names[2]))order[i]=2;
        unsigned slot=order[i];size_t len=strlen(names[slot]),bytes;
        if(!span(n,at,30+len) || u32(p+at)!=0x04034b50 || u16(p+at+6) || u16(p+at+8) ||
           u16(p+at+26)!=len || u16(p+at+28) || memcmp(p+at+30,names[slot],len))return 0;
        bytes=u32(p+at+18);if(bytes!=u32(p+at+22) || !span(n,at+30+len,bytes))return 0;
        if(bytes>limits[slot])return 0;
        e[slot]=(Entry){p+at+30+len,bytes,at,u32(p+at+14)};
        if(ssa_preview_crc32(e[slot].p,bytes)!=e[slot].crc)return 0;
        at+=30+len+bytes;
    }
    central=at;
    for(i=0;i<count;++i){unsigned slot=order[i];size_t len=strlen(names[slot]);
        if(!span(n,at,46+len) || u32(p+at)!=0x02014b50 || u16(p+at+8) || u16(p+at+10) ||
           u32(p+at+16)!=e[slot].crc || u32(p+at+20)!=e[slot].size || u32(p+at+24)!=e[slot].size ||
           u16(p+at+28)!=len || u16(p+at+30) || u16(p+at+32) || u16(p+at+34) ||
           ((u32(p+at+38)>>16)&0170000)!=0100000 || u32(p+at+42)!=e[slot].offset ||
           memcmp(p+at+46,names[slot],len))return 0;
        at+=46+len;
    }
    return span(n,at,22) && n==at+22 && u32(p+at)==0x06054b50 && !u16(p+at+4) && !u16(p+at+6) &&
        u16(p+at+8)==count && u16(p+at+10)==count && u32(p+at+12)==at-central && u32(p+at+16)==central && !u16(p+at+20);
}
void ssa_coop_preview_free(SsaCoopPreview *c){if(c){
    ssa_music_replacements_free(&c->music_replacements);
    ssa_sound_bank_free(&c->sound_replacements);ssa_campaign_preview_free(&c->campaign);memset(c,0,sizeof(*c));
}}
static int original_load(SsaCoopPreview *,const uint8_t *,size_t,const SsaLoadControl *);
static int original_launch(const SsaCoopPreview *,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,uint8_t *,uint8_t **,size_t *);
int ssa_coop_preview_build_entry(const SsaCoopPreview *c,unsigned map,unsigned observer,SsaNativeGame *g,const uint8_t *rom,size_t size){
    if(!c || !c->loaded || !c->campaign.storage || c->campaign.active || c->campaign.has_entry || c->campaign.index || c->campaign.complete ||
       map>=c->campaign.count || c->campaign.count>SSA_CAMPAIGN_PREVIEW_MAPS || c->player_count<1 || c->player_count>SSA_MAX_PLAYERS || observer>=c->player_count || c->difficulty>=ssa_balance_count(c->balance_revision) || c->balance_revision>SSA_ENEMY_BALANCE_SE1 ||
       (!!c->balance_revision!=!!(c->rules&SSA_COOP_ALTERNATE_BALANCE)) ||
       c->original_rescue>3 || (c->original_rescue && !c->original))return -1;
    if(c->original){uint8_t hash[32];if(!rom || size!=0x800000)return -1;
        ssa_preview_sha256(rom,size,hash);if(memcmp(hash,c->launch_hashes[0],32))return -1;}
    int result=c->original?ssa_native_game_init_coop_original_difficulty(g,rom,size,map,ssa_balance_base(c->balance_revision,c->difficulty),c->starts[map],c->player_count,observer):
        ssa_native_game_init_coop_entry(g,rom,size,c->campaign.maps[map],c->campaign.map_sizes[map],c->starts[map],c->player_count,observer,c->campaign.exits[map]);
    if(result==1){g->damage.difficulty=(uint8_t)c->difficulty;g->coop_rules=c->rules;g->coop_rules_set=c->rules_set;g->vertical_aim=(c->rules&SSA_ARENA_VERTICAL_AIM)!=0;
        g->coop_balance_revision=c->balance_revision;g->coop_original_rescue=c->original_rescue;
        if(ssa_native_game_balance(g,c->balance_revision,c->difficulty,1)!=1)return -1;
        unsigned enhanced=(c->rules&SSA_ARENA_ENHANCED_WEAPONS)!=0;
        for(unsigned i=0;i<g->player_count;++i){SsaAlternateWeapons *alt=ssa_native_player_alternates(g,i);
            alt->enabled=enhanced;alt->left_y=0xdc00;
            (ssa_native_player_weapon(g,i))->alternate_shotgun=enhanced;}
        g->pickup.repeat_weapon=enhanced?2:0;g->actor_scene.screen_mirrors=enhanced;
    }
    return result;
}
int ssa_coop_preview_load(SsaCoopPreview *out,const void *data,size_t size){return ssa_coop_preview_load_controlled(out,data,size,NULL);}
int ssa_coop_preview_load_controlled(SsaCoopPreview *out,const void *data,size_t size,const SsaLoadControl *control){
    Entry e[4]={0};SsaCoopPreview *c;SsaRoomPreview *room;const uint8_t *p=data;unsigned maps,players,i,j,count;uint8_t identity[136];
    if(!out || out->loaded || out->campaign.storage || out->sound_replacements.storage || out->music_replacements.storage ||
       !p || size<22 || size>65u*1024u*1024u+SSA_SOUND_BANK_MAX+SSA_MUSIC_BANK_LIMIT ||
       !ssa_load_continue(control))return -1;
    if(!memcmp(p,"SSACOR01",8) || !memcmp(p,"SSACOR02",8) || !memcmp(p,"SSACOR03",8) || !memcmp(p,"SSACOR04",8) || !memcmp(p,"SSACOR05",8) || !memcmp(p,"SSACOR06",8) || !memcmp(p,"SSACOR07",8) || !memcmp(p,"SSACOR08",8) || !memcmp(p,"SSACOR09",8) || !memcmp(p,"SSACOR10",8) || !memcmp(p,"SSACOR11",8) || !memcmp(p,"SSACOR12",8) || !memcmp(p,"SSACOR13",8) || !memcmp(p,"SSACOR14",8) || !memcmp(p,"SSACOR15",8) || !memcmp(p,"SSACOR16",8) || !memcmp(p,"SSACOR17",8) || !memcmp(p,"SSACOR18",8) || !memcmp(p,"SSACOR19",8) || !memcmp(p,"SSACOR20",8))return original_load(out,p,size,control);
    count=u16(p+size-12);
    if(!archive(p,size,e,count))return -1;
    if(e[1].size<48 || e[1].size>4144 ||
       (memcmp(e[1].p,"SSACSP01",8) && memcmp(e[1].p,"SSACSP02",8) && memcmp(e[1].p,"SSACSP03",8) && memcmp(e[1].p,"SSACSP04",8) && memcmp(e[1].p,"SSACSP05",8) && memcmp(e[1].p,"SSACSP06",8) && memcmp(e[1].p,"SSACSP07",8) && memcmp(e[1].p,"SSACSP08",8) && memcmp(e[1].p,"SSACSP09",8) && memcmp(e[1].p,"SSACSP10",8) && memcmp(e[1].p,"SSACSP11",8) && memcmp(e[1].p,"SSACSP12",8) && memcmp(e[1].p,"SSACSP13",8) && memcmp(e[1].p,"SSACSP14",8) && memcmp(e[1].p,"SSACSP15",8) && memcmp(e[1].p,"SSACSP16",8) && memcmp(e[1].p,"SSACSP17",8) && memcmp(e[1].p,"SSACSP18",8) && memcmp(e[1].p,"SSACSP19",8)))return -1;
    p=e[1].p;maps=u16(p+8);players=u16(p+10);
    if(!maps || maps>16 || players<1 || players>16 || e[1].size!=48+maps*(128+8*players))return -1;
    unsigned balance_version=!memcmp(p,"SSACSP19",8)?SSA_ENEMY_BALANCE_SE1:!memcmp(p,"SSACSP18",8)?SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD:!memcmp(p,"SSACSP17",8)?SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD:!memcmp(p,"SSACSP16",8)?SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD:!memcmp(p,"SSACSP15",8)?SSA_ENEMY_BALANCE_SE1_PRION_OLD:!memcmp(p,"SSACSP14",8)?SSA_ENEMY_BALANCE_SE1_TUNED_OLD:!memcmp(p,"SSACSP13",8)?SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD:!memcmp(p,"SSACSP12",8)?SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD:!memcmp(p,"SSACSP11",8)?SSA_ENEMY_BALANCE_SE1_IMPACT_OLD:!memcmp(p,"SSACSP10",8)?SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD:!memcmp(p,"SSACSP09",8)?SSA_ENEMY_BALANCE_SE1_CHAIN_OLD:!memcmp(p,"SSACSP08",8)?SSA_ENEMY_BALANCE_SE1_SIZE_OLD:!memcmp(p,"SSACSP07",8)?SSA_ENEMY_BALANCE_SE1_BLAST_OLD:!memcmp(p,"SSACSP06",8)?SSA_ENEMY_BALANCE_SE1_OLD:!memcmp(p,"SSACSP05",8)?SSA_ENEMY_BALANCE_LEGACY:0;
    unsigned difficulty_version=balance_version || !memcmp(p,"SSACSP04",8),rule_version=difficulty_version || !memcmp(p,"SSACSP03",8),packed=u32(p+12);
    unsigned start_map=rule_version?packed&65535:packed,rules=rule_version?packed>>16:SSA_ARENA_THIRDPERSON|SSA_ARENA_JUMP;
    unsigned difficulty=difficulty_version?packed>>24:1;
    if(difficulty_version)rules&=255;
    if((rules&~(balance_version?SSA_COOP_RULES_ALL:SSA_ARENA_RULES_ALL)) || difficulty>=ssa_balance_count((rules&SSA_COOP_ALTERNATE_BALANCE)?balance_version:0))return -1;
    if((!memcmp(p,"SSACSP01",8) && start_map) || start_map>=maps)return -1;
    memcpy(identity,e[3].p?(e[2].p?"SSACOOP4":"SSACOOP3"):(e[2].p?"SSACOOP2":"SSACOOP1"),8);
    ssa_preview_sha256(e[0].p,e[0].size,identity+8);
    if(memcmp(identity+8,p+16,32))return -1;
    c=calloc(1,sizeof(*c));room=calloc(1,sizeof(*room));if(!c || !room){free(c);free(room);return -1;}
    if(ssa_campaign_preview_load_controlled(&c->campaign,e[0].p,e[0].size,control)!=1 || c->campaign.count!=maps)goto fail;
    memcpy(c->launch_hashes[0],identity+8,32);
    if(e[2].p){
        if(!ssa_load_continue(control) || ssa_sound_bank_load(&c->sound_replacements,e[2].p,e[2].size,SSA_SOUND_TARGETS)!=1)goto fail;
        for(i=0;i<SSA_SOUND_TARGETS;++i)if(c->sound_replacements.sounds[i].flags)goto fail;
        if(!ssa_load_continue(control))goto fail;
        ssa_preview_sha256(e[2].p,e[2].size,identity+72);
        memcpy(c->launch_hashes[1],identity+72,32);
    }
    if(e[3].p){
        if(ssa_music_replacements_load_controlled(&c->music_replacements,e[3].p,e[3].size,control)!=1)goto fail;
        ssa_preview_sha256(e[3].p,e[3].size,identity+(e[2].p?104:72));
        memcpy(c->launch_hashes[2],identity+(e[2].p?104:72),32);
    }
    for(i=0;i<maps;++i){const uint8_t *row=p+48+i*(128+8*players);char name[128]={0};
        if(!ssa_load_continue(control))goto fail;
        memcpy(name,c->campaign.map_ids[i],strlen(c->campaign.map_ids[i]));if(memcmp(row,name,128))goto fail;
        for(j=0;j<players;++j){const uint8_t *v=row+128+8*j;SsaSpawnMarker *s=&c->starts[i][j];
            if(u16(v+4)>255 || u16(v+6))goto fail;
            s->x=(int16_t)s16(v);s->y=(int16_t)s16(v+2);s->heading=(uint16_t)u16(v+4);}
        if(ssa_room_preview_load(room,c->campaign.maps[i],c->campaign.map_sizes[i])!=1 ||
           ssa_room_preview_coop_starts(room,c->starts[i],players,c->campaign.exits[i])!=1)goto fail;
        ssa_room_preview_free(room);
    }
    if(!ssa_load_continue(control))goto fail;
    ssa_preview_sha256(e[1].p,e[1].size,identity+40);ssa_preview_sha256(identity,8+32*count,c->identity);
    c->player_count=players;c->start_map=start_map;c->rules=rules;c->rules_set=rule_version;
    c->balance_revision=(rules&SSA_COOP_ALTERNATE_BALANCE)?balance_version:0;
    c->difficulty=difficulty;c->difficulty_set=difficulty_version;c->loaded=1;*out=*c;free(c);free(room);return 1;
fail:ssa_room_preview_free(room);ssa_coop_preview_free(c);free(room);free(c);return -1;
}
#include "coop_catalog_package.inc"
#include "coop_original_package.inc"
