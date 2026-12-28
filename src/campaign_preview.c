#include "ssa/campaign_preview.h"
#include "ssa/room_preview.h"
#include "ssa/xm.h"
#include "preview_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned rd16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t rd32(const uint8_t *p){return rd16(p)|(uint32_t)rd16(p+2)<<16;}
static void wr16(uint8_t *p,unsigned v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void wr32(uint8_t *p,uint32_t v){wr16(p,v);wr16(p+2,v>>16);}
static int span(size_t n,size_t at,size_t count){return at<=n && count<=n-at;}
typedef struct Entry {const uint8_t *data;size_t size,offset;uint32_t crc;} Entry;
#include "campaign_music.inc"
#include "campaign_sounds.inc"
static void entry_name(unsigned i,unsigned count,unsigned linked,unsigned music,unsigned presentation,unsigned sounds,char name[32]){
    if(i<2)snprintf(name,32,"campaign.%s",i?"json":"bin");
    else if(linked && i==2)snprintf(name,32,"content.lock.json");
    else if(linked && i+1+sounds==count)snprintf(name,32,"resolution.bin");
    else if(sounds && i+1==count)snprintf(name,32,"sounds.bin");
    else if(presentation && i+1+linked+sounds==count)snprintf(name,32,"presentation.bin");
    else if(music && i+1+linked+presentation+sounds==count)snprintf(name,32,"music.bin");
    else snprintf(name,32,"maps/%03u.zip",i-2-linked);
}
/* Exact ordered stored entries, no extraction, links, extras, encryption,
 * descriptors, comments, ZIP64 or hidden trailing content. */
static unsigned archive(const uint8_t *p,size_t n,Entry e[23],unsigned *linked,unsigned *music,unsigned *presentation,unsigned *sounds){
    size_t at=0,central;unsigned i,count;const uint8_t *end;
    *linked=*music=*presentation=*sounds=0;
    if(n<22 || n>64u*1024u*1024u)return 0;
    end=p+n-22;count=rd16(end+10);
    if(rd32(end)!=0x06054b50 || count<3 || count>23 || rd16(end+8)!=count || rd16(end+4) || rd16(end+6) || rd16(end+20))return 0;
    for(i=0;i<count;++i){char name[32];size_t len,bytes;entry_name(i,count,*linked,*music,*presentation,*sounds,name);len=strlen(name);
        if(!span(n,at,30+len) || rd32(p+at)!=0x04034b50 || rd16(p+at+6) || rd16(p+at+8) || rd16(p+at+26)!=len || rd16(p+at+28) || memcmp(p+at+30,name,len))return 0;
        bytes=rd32(p+at+18);
        if(bytes!=rd32(p+at+22) || !span(n,at+30+len,bytes))return 0;
        e[i]=(Entry){p+at+30+len,bytes,at,rd32(p+at+14)};
        if(ssa_preview_crc32(e[i].data,bytes)!=e[i].crc)return 0;
        if(i==1){
            unsigned v;char profile[64];
            for(v=0;v<16;++v){snprintf(profile,sizeof(profile),"{\"format\":\"ssa.campaign-preview\",\"version\":%u}\n",v+1);
                if(bytes==strlen(profile) && !memcmp(e[i].data,profile,bytes))break;}
            if(v==16)return 0;*linked=v&1;*music=(v>>1)&1;*presentation=(v>>2)&1;*sounds=(v>>3)&1;
        }
        at+=30+len+bytes;
    }
    central=at;
    for(i=0;i<count;++i){char name[32];size_t len;entry_name(i,count,*linked,*music,*presentation,*sounds,name);len=strlen(name);
        if(!span(n,at,46+len) || rd32(p+at)!=0x02014b50 || rd16(p+at+8) || rd16(p+at+10) || rd32(p+at+16)!=e[i].crc ||
           rd32(p+at+20)!=e[i].size || rd32(p+at+24)!=e[i].size || rd16(p+at+28)!=len || rd16(p+at+30) || rd16(p+at+32) || rd16(p+at+34) ||
           ((rd32(p+at+38)>>16)&0170000)!=0100000 || rd32(p+at+42)!=e[i].offset || memcmp(p+at+46,name,len))return 0;
        at+=46+len;
    }
    return at==n-22 && rd32(end+12)==at-central && rd32(end+16)==central?count:0;
}
static int fixed_string(char out[128],const uint8_t *p,int id){unsigned i,j,colon=0,colon_at=0;
    for(i=0;i<128 && p[i];++i){unsigned c=p[i];
        if(c<32 || c>126)return 0;
        if(id){if(c==':'){++colon;colon_at=i;}else if(!((c>='a' && c<='z') || (c>='0' && c<='9') || c=='_' || c=='-' || c=='/'))return 0;
            if(c=='/' && (!colon || p[i-1]==':' || p[i-1]=='/'))return 0;}}
    if(!i || i==128 || (id && (colon!=1 || !colon_at || colon_at>48 || colon_at+1==i || p[i-1]=='/' || p[0]<'a' || p[0]>'z')))return 0;
    for(j=i;j<128;++j)if(p[j])return 0;
    memcpy(out,p,128);return 1;
}
static int panel_text(const uint8_t *p,unsigned n,unsigned multiline){unsigned i=0,lines=0;
    while(i<n && p[i]){if(p[i]=='*' || (p[i]<32 || p[i]>126) && !(multiline && p[i]==10))return 0;
        if(p[i]==10 && ++lines>48)return 0;++i;}
    if(!i || i==n)return 0;while(i<n)if(p[i++])return 0;return 1;
}
static int load_panels(SsaCampaignPreview *c,const Entry *e){unsigned i,j,run=0;
    if(e->size<16 || memcmp(e->data,"SSAPRES2",8) || rd32(e->data+12))return 0;
    c->panel_count=rd32(e->data+8);
    if(!c->panel_count || c->panel_count>SSA_MOD_PANELS || e->size!=16+c->panel_count*SSA_MOD_PANEL_BYTES)return 0;
    for(i=0;i<c->panel_count;++i){const uint8_t *p=e->data+16+i*SSA_MOD_PANEL_BYTES;SsaModPanel *q=&c->panels[i];
        *q=(SsaModPanel){rd32(p),rd32(p+4),rd32(p+8),rd32(p+12),rd32(p+16),(const char *)p+20,(const char *)p+84,p+2132};
        if(q->event>2 || q->map>=c->count || q->image!=1 || (q->song && q->song!=0x72 && q->song!=0x79 && q->song!=0x80) ||
           (q->ticks<60 || q->ticks>36000) ||
           (q->event==1 && q->map+1>=c->count) || (q->event==0 && q->map) || (q->event==2 && q->map+1!=c->count) ||
           !panel_text(p+20,64,0) || !panel_text(p+84,2048,1))return 0;
        run=i && q->event==q[-1].event && q->map==q[-1].map?run+1:1;
        if(run>4)return 0;
        if(i){const SsaModPanel *prev=q-1;
            if((q->event==prev->event && q->map==prev->map && q->song!=prev->song) || q->event<prev->event || (q->event==1 && prev->event==1 && q->map<prev->map))return 0;}
        for(j=0;j<128*128;++j){unsigned color=rd16(q->pixels+2*j);if(color>32767 || (!q->image && color))return 0;}
    }return 1;
}
void ssa_campaign_preview_free(SsaCampaignPreview *c){if(c){unsigned i;for(i=0;i<SSA_CAMPAIGN_PREVIEW_MAPS;++i)free(c->reload_maps[i]);free(c->storage);ssa_sound_bank_free(&c->sounds);memset(c,0,sizeof(*c));}}
int ssa_campaign_preview_load(SsaCampaignPreview *out,const void *data,size_t size){return ssa_campaign_preview_load_controlled(out,data,size,NULL);}
int ssa_campaign_preview_load_controlled(SsaCampaignPreview *out,const void *data,size_t size,const SsaLoadControl *control){
    SsaCampaignPreview c={0};Entry e[23];unsigned entries,i,j,linked,music,presentation,sounds;const uint8_t *meta;uint16_t palette[256];
    if(!out || out->storage || !data || size<22 || size>64u*1024u*1024u || !ssa_load_continue(control))return -1;
    c.storage=malloc(size);if(!c.storage)return -1;memcpy(c.storage,data,size);c.size=size;
    entries=archive(c.storage,size,e,&linked,&music,&presentation,&sounds);if(!entries || e[0].size<272)goto fail;
    meta=e[0].data;c.count=rd16(meta+8);c.inventory_carry=rd16(meta+10);
    if(memcmp(meta,"SSACAMP1",8) || !c.count || c.count>16 || entries!=c.count+2+2*linked+music+presentation+sounds || c.inventory_carry>1 || rd32(meta+12) ||
       e[0].size!=272+136*c.count || !fixed_string(c.id,meta+16,1) || !fixed_string(c.title,meta+144,0))goto fail;
    for(i=0;i<c.count;++i){SsaRoomPreview room={0};const uint8_t *record=meta+272+136*i;int sector;
        if(!ssa_load_continue(control))goto fail;
        if(!fixed_string(c.map_ids[i],record,1) || rd16(record+130)!=(i+1<c.count?i+1:65535) || rd32(record+132))goto fail;
        for(j=0;j<i;++j)if(!strcmp(c.map_ids[i],c.map_ids[j]))goto fail;
        c.exits[i]=(uint16_t)rd16(record+128);c.maps[i]=e[i+2+linked].data;c.map_sizes[i]=e[i+2+linked].size;
        if(ssa_room_preview_load(&room,c.maps[i],c.map_sizes[i])!=1)goto fail;
        sector=ssa_map_sector(&room.map,(int32_t)room.start.x*65536,(int32_t)room.start.y*65536);
        j=c.exits[i]<room.map.sector_count && sector>=0 && c.exits[i]!=(unsigned)sector;
        if(i && memcmp(palette,room.palette,sizeof(palette)) && !room.gameplay.enabled)j=0;
        if(room.gameplay.enabled)c.gameplay=1;
        if(room.gameplay.mover_count)c.movers=1;
        if(!i)memcpy(palette,room.palette,sizeof(palette));
        if(room.object_count)c.static_sprites=1;
        if(room.decoration_count)c.decorations=1;
        if(room.map.masked_portals)c.masked_portals=1;
        if(room.gameplay.switch_count)c.switches=1;
        if(room.gameplay.architecture)c.architecture=1;
        if(room.map.wide_coordinates)c.wide_coordinates=1;
        if(room.map.sector_tree)c.sector_tree=1;
        if(room.gameplay.event_count)c.events=1;
        c.map_event_counts[i]=room.gameplay.event_count;
        if(room.gameplay.teleport_count)c.teleports=1;
        ssa_room_preview_free(&room);if(!j)goto fail;
    }
    if(music && e[entries-1-linked-presentation-sounds].size>=8 && !memcmp(e[entries-1-linked-presentation-sounds].data,"SSAXM002",8)){
        if(!load_event_music(&c,&e[entries-1-linked-presentation-sounds],control))goto fail;
    }else if(music){const Entry *track=&e[entries-1-linked-presentation-sounds];size_t at;unsigned any=0;
        if(track->size<16+16*c.count || memcmp(track->data,"SSAXM001",8) || rd32(track->data+8)!=c.count || rd32(track->data+12))goto fail;
        at=16+16*c.count;
        for(i=0;i<c.count;++i){const uint8_t *r=track->data+16+16*i;
            if(!ssa_load_continue(control))goto fail;
            unsigned offset=rd32(r),length=rd32(r+4),gain=rd32(r+8),repeat=rd32(r+12);
            if(!length){if(offset || gain || repeat)goto fail;continue;}
            if(offset!=at || gain>4u*65536 || repeat>1 || !span(track->size,at,length) || !ssa_xm_validate(track->data+at,length))goto fail;
            c.music[i]=track->data+at;c.music_sizes[i]=length;c.music_gain[i]=gain;c.music_repeat[i]=repeat;at+=length;any=1;
        }
        if(!any || at!=track->size)goto fail;c.xm_music=1;
    }
    if(!ssa_load_continue(control) || (presentation && !load_panels(&c,&e[entries-1-linked-sounds])))goto fail;
    if(sounds && !load_sounds(&c,&e[entries-1],control))goto fail;
    if(linked){uint8_t hash[32],identity[23*(32+32+4)];size_t length=0;
        /* The JSON lock is bounded, opaque build provenance, never executable
         * input or a substitute for native validation of every compiled map.
         * Bind its actual bytes and all payloads; ZIP metadata has no identity. */
        if(!e[2].size || e[2].size>1024u*1024u || e[entries-1-sounds].size!=40 || memcmp(e[entries-1-sounds].data,"SSALINK1",8))goto fail;
        ssa_preview_sha256(e[2].data,e[2].size,hash);
        if(memcmp(hash,e[entries-1-sounds].data+8,32))goto fail;
        for(i=0;i<entries;++i){char name[32]={0};entry_name(i,entries,1,music,presentation,sounds,name);
            memcpy(identity+length,name,32);wr32(identity+length+32,(uint32_t)e[i].size);
            ssa_preview_sha256(e[i].data,e[i].size,identity+length+36);length+=68;}
        ssa_preview_sha256(identity,length,c.identity);
    }else ssa_preview_sha256(c.storage,size,c.identity);
    if(!ssa_load_continue(control))goto fail;
    *out=c;return 1;
fail:ssa_campaign_preview_free(&c);return -1;
}
static void normalize(SsaNativeCarry *carry,unsigned journal){
    carry->inventory.pending_count=0;memset(carry->inventory.pending_weapons,0,sizeof(carry->inventory.pending_weapons));
    if(!journal)memset(&carry->journal,0,sizeof(carry->journal));
}
static int settle_pending(SsaNativeCarry *carry,const SsaNativeGame *g){
    SsaWeaponControl control={0};unsigned count=carry->inventory.pending_count,i;
    if(count>SSA_PENDING_WEAPON_CAPACITY)return 0;
    control.current=control.requested=(uint16_t)carry->weapon;
    for(i=0;i<count;++i){unsigned id=carry->inventory.pending_weapons[carry->inventory.pending_count-1];
        control.flags=0;
        if(ssa_weapon_update_pc(&carry->inventory,&control,&g->inventory_rules,1)<0)return 0;
        if(!(carry->journal.weapons&(1u<<(id-1)))){
            if(carry->journal.order_count>=22)return 0;
            carry->journal.weapons|=(uint16_t)(1u<<(id-1));carry->journal.order[carry->journal.order_count++]=(uint8_t)id;
        }
    }
    if(count){carry->weapon=control.requested;carry->weapon_variant=0;}
    return 1;
}
static int entry_valid(const SsaNativeCarry *s){unsigned i;
    if(s->inventory.health<=0 || s->inventory.stat_c4<0 || s->inventory.stat_c6<0 || !(s->inventory.weapons&1) || (s->inventory.weapons&~1023u) ||
       s->weapon<1 || s->weapon>10 || !(s->inventory.weapons&(1u<<(s->weapon-1))) || s->inventory.ammo[s->weapon-1]<=0 || s->third_person>1 ||
       s->previous_weapon>10 || s->alternate_weapons>1 || s->dual_colts>1 || s->weapon_variant>1 || s->previous_variant>1 ||
       s->colt_rounds[0]>6 || s->colt_rounds[1]>6 || (s->weapon_variant && (s->weapon!=2 || !s->dual_colts || !s->alternate_weapons)) ||
       (s->previous_variant && (s->previous_weapon!=2 || !s->dual_colts)))return 0;
    if(s->journal.order_count>22 || (s->journal.weapons&~1023u) || (s->journal.enemies&~4095u) ||
       (s->journal.read_weapons&~s->journal.weapons) || (s->journal.read_enemies&~s->journal.enemies))return 0;
    {unsigned seen=0;for(i=0;i<s->journal.order_count;++i){unsigned id=s->journal.order[i];
        if(id<1 || id>22 || (seen&(1u<<(id-1))) || (id<=10?!(s->journal.weapons&(1u<<(id-1))):!(s->journal.enemies&(1u<<(id-11)))))return 0;
        seen|=1u<<(id-1);}}
    for(i=0;i<10;++i)if(s->inventory.ammo[i]<0)return 0;
    return 1;
}
int ssa_campaign_preview_begin(SsaCampaignPreview *c,SsaNativeGame *g,const uint8_t *rom,size_t size){
    if(!c || !c->storage || c->complete || c->index>=c->count || !g || g->rom)return -1;
    if(ssa_native_game_init_room(g,rom,size,c->maps[c->index],c->map_sizes[c->index])!=1)return -1;
    if(c->has_entry && ssa_native_game_carry_apply(g,&c->entry)!=1)return -1;
    c->active=g;return 1;
}
int ssa_campaign_preview_checkpoint(SsaCampaignPreview *c,const SsaNativeGame *g){SsaNativeCarry next;
    if(!c || c->active!=g || !g || g->frame_game.counter || ssa_native_game_carry_capture(&next,g)!=1)return -1;
    normalize(&next,c->gameplay);if(!entry_valid(&next))return -1;c->entry=next;c->has_entry=1;return 1;
}
int ssa_campaign_preview_at_exit(const SsaCampaignPreview *c,const SsaNativeGame *g){
    return c && c->storage && !c->complete && c->index<c->count && c->active==g && g && g->loaded && !g->coop_entry && g->room_preview &&
        g->players[0].inventory.health>0 && g->frame_game.counter && (g->custom.exit_ankh?g->custom.ankh_collected:g->players[0].entity.sector==c->exits[c->index]);
}
int ssa_campaign_preview_advance(SsaCampaignPreview *c,const SsaNativeGame *g,SsaNativeGame *next){SsaNativeCarry carry,entry;
    if(!ssa_campaign_preview_at_exit(c,g))return 0;
    if(c->index+1==c->count){c->complete=1;return 2;}
    if(!next || next->rom || ssa_native_game_carry_capture(&carry,g)!=1)return -1;
    if(c->gameplay && !settle_pending(&carry,g))return -1;
    normalize(&carry,c->gameplay);if(!ssa_balance_classic(g->damage.alternate_balance)){carry.inventory.health=100;carry.inventory.stat_c4=carry.inventory.stat_c6=0;}
    if(ssa_native_game_init_room(next,g->rom,g->rom_size,c->maps[c->index+1],c->map_sizes[c->index+1])!=1)return -1;
    if(ssa_native_game_balance(next,g->damage.alternate_balance,ssa_combat_difficulty(&g->damage),1)!=1)return -1;
    if(!c->inventory_carry){
        if(ssa_native_game_alternate_weapons(next,g->alternates.enabled,SSA_ALTERNATE_NEW_GAME)!=1 || ssa_native_game_carry_capture(&entry,next)!=1)return -1;
        entry.score=carry.score;entry.third_person=carry.third_person;carry=entry;normalize(&carry,c->gameplay);
    }
    if(ssa_native_game_carry_apply(next,&carry)!=1 || ssa_native_game_carry_capture(&entry,next)!=1)return -1;
    normalize(&entry,c->gameplay);if(!entry_valid(&entry))return -1;
    c->entry=entry;c->has_entry=1;++c->index;c->active=next;return 1;
}
int ssa_campaign_checkpoint_encode(const SsaCampaignPreview *c,uint8_t *p,size_t size){const SsaNativeCarry *s;unsigned i;
    if(!c || !c->storage || !c->has_entry || c->index>=c->count || c->complete>1 || (c->complete && c->index+1!=c->count) ||
       !p || size!=128 || !entry_valid(&c->entry))return -1;
    s=&c->entry;memset(p,0,128);memcpy(p,c->gameplay?"SSACPS02":"SSACPS01",8);memcpy(p+8,c->identity,32);wr16(p+40,c->index);p[42]=(uint8_t)c->complete;
    wr16(p+44,s->inventory.weapons);wr16(p+46,(uint16_t)s->inventory.health);wr16(p+48,(uint16_t)s->inventory.stat_c4);wr16(p+50,(uint16_t)s->inventory.stat_c6);
    for(i=0;i<10;++i)wr16(p+52+2*i,(uint16_t)s->inventory.ammo[i]);
    wr32(p+72,s->score);p[76]=(uint8_t)s->weapon;p[77]=(uint8_t)s->previous_weapon;p[78]=(uint8_t)s->third_person;p[79]=(uint8_t)s->alternate_weapons;
    p[80]=(uint8_t)s->dual_colts;p[81]=(uint8_t)s->weapon_variant;p[82]=(uint8_t)s->previous_variant;p[83]=(uint8_t)s->colt_rounds[0];p[84]=(uint8_t)s->colt_rounds[1];
    if(c->gameplay){wr16(p+85,s->journal.weapons);wr16(p+87,s->journal.enemies);wr16(p+89,s->journal.read_weapons);wr16(p+91,s->journal.read_enemies);
        p[93]=s->journal.order_count;memcpy(p+94,s->journal.order,s->journal.order_count);}
    wr32(p+124,ssa_preview_crc32(p,124));return 1;
}
int ssa_campaign_checkpoint_decode(SsaCampaignPreview *c,const void *data,size_t size){const uint8_t *p=data;SsaNativeCarry s={0};unsigned i,index,complete;
    if(!c || !c->storage || c->active || !p || size!=128 || memcmp(p,c->gameplay?"SSACPS02":"SSACPS01",8) || memcmp(p+8,c->identity,32) || rd32(p+124)!=ssa_preview_crc32(p,124))return -1;
    index=rd16(p+40);complete=p[42];if(index>=c->count || complete>1 || (complete && index+1!=c->count) || p[43])return -1;
    if(c->gameplay){s.journal.weapons=(uint16_t)rd16(p+85);s.journal.enemies=(uint16_t)rd16(p+87);
        s.journal.read_weapons=(uint16_t)rd16(p+89);s.journal.read_enemies=(uint16_t)rd16(p+91);s.journal.order_count=p[93];
        if(s.journal.order_count>22)return -1;memcpy(s.journal.order,p+94,s.journal.order_count);
        for(i=94+s.journal.order_count;i<124;++i)if(p[i])return -1;
    }else for(i=85;i<124;++i)if(p[i])return -1;
    s.inventory.weapons=(uint16_t)rd16(p+44);s.inventory.health=(int16_t)rd16(p+46);s.inventory.stat_c4=(int16_t)rd16(p+48);s.inventory.stat_c6=(int16_t)rd16(p+50);
    for(i=0;i<10;++i)s.inventory.ammo[i]=(int16_t)rd16(p+52+2*i);
    s.score=rd32(p+72);s.weapon=p[76];s.previous_weapon=p[77];s.third_person=p[78];s.alternate_weapons=p[79];s.dual_colts=p[80];
    s.weapon_variant=p[81];s.previous_variant=p[82];s.colt_rounds[0]=p[83];s.colt_rounds[1]=p[84];
    if(!entry_valid(&s))return -1;
    c->entry=s;c->has_entry=1;c->index=index;c->complete=complete;return 1;
}
