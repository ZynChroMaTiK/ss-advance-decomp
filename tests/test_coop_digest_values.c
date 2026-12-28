#include "../src/coop_digest_internal.h"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"digest values line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned comparisons,mutations,guards;
static SsaNativeGame *fixture(unsigned observer){
    SsaNativeGame *g=calloc(1,sizeof *g);CHECK(g);
    g->loaded=g->coop_entry=g->room_preview=g->custom.enabled=1;g->player_count=16;g->local_player=observer;
    g->map.data=calloc(16,1);CHECK(g->map.data);g->map.size=16;g->map.data[4]=g->map.data[6]=1;g->map.sector_count=1;
    g->world.width=g->world.height=1;g->world.cells=calloc(1,sizeof *g->world.cells);g->world.sectors=calloc(1,sizeof *g->world.sectors);CHECK(g->world.cells && g->world.sectors);
    g->plan.player_count=16;g->plan.player_starts=calloc(16,sizeof *g->plan.player_starts);CHECK(g->plan.player_starts);
    for(unsigned i=0;i<100;++i)g->spawn.pool.free_slots[i]=(uint16_t)(99-i);
    for(unsigned i=0;i<16;++i){SsaPlayerRuntime *r=i==observer?&g->player:&g->remote_players[i];
        SsaPlayerGameplay *p=i==observer?&g->gameplay:&g->remote_gameplay[i];SsaWeaponRuntime *v=i==observer?&g->weapon:&g->remote_weapons[i];
        r->player=&g->players[i];r->world=&g->world;p->runtime=r;v->player=p;g->combat.players[i]=r;
        g->players[i].active=1;g->players[i].entity.cell=SIZE_MAX;g->players[i].entity.body.x=(int32_t)(i*65536);g->players[i].inventory.health=100;
        g->players[i].entity.block_next=i==15?NULL:&g->players[i+1].entity;
        g->players[i].entity.owner=&g->world;r->pitch=-123;v->automatic_phase=UINT64_C(0x123456789abcdef0);
    }
    g->world.cells[0]=&g->players[0].entity;g->world.sectors[0]=&g->players[15].entity;
    return g;
}
static void release(SsaNativeGame *g){free(g->map.data);free(g->world.cells);free(g->world.sectors);free(g->plan.player_starts);free(g);}
static SsaCoopDigest read_digest(const SsaNativeGame *g){SsaCoopDigest out;CHECK(ssa_coop_native_digest(g,&out)==1);return out;}
static void differs(SsaNativeGame *g,const SsaCoopDigest *base,unsigned section){SsaCoopDigest out=read_digest(g);
    CHECK(memcmp(out.sections[section],base->sections[section],32));++mutations;}
static void invalid(SsaNativeGame *g){SsaCoopDigest out,copy;memset(&out,0x5a,sizeof out);copy=out;
    CHECK(ssa_coop_native_digest(g,&out)==-1 && !memcmp(&out,&copy,sizeof out));++guards;}
int main(void){
    CoopDigestWriter w={0};cd_word(&w,UINT32_C(0x12345678));cd_u64(&w,UINT64_C(0x90abcdef12345678));
    const uint8_t encoded[]={0x78,0x56,0x34,0x12,0x78,0x56,0x34,0x12,0xef,0xcd,0xab,0x90};CHECK(w.size==sizeof encoded && !memcmp(w.data,encoded,sizeof encoded));
    w.size=0;cd_bytes(&w,"abc",3);uint8_t hash[32];cd_end(&w,hash);
    const uint8_t expected[]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    CHECK(!memcmp(hash,expected,32));size_t saved=w.size;cd_bytes(&w,"",8u*1024u*1024u+1);CHECK(w.failed && w.size==saved);free(w.data);
    SsaNativeGame *a=fixture(0);SsaCoopDigest base=read_digest(a);
    for(unsigned observer=0;observer<16;++observer){SsaNativeGame *b=fixture(observer);SsaCoopDigest out=read_digest(b);CHECK(!memcmp(&base,&out,sizeof base));++comparisons;
        /* Stale unused pool bookkeeping and pending-array tails are not semantic. */
        memset(b->spawn.pool.active_slots,0xa7,sizeof b->spawn.pool.active_slots);memset(b->spawn.pool.positions,0xe9,sizeof b->spawn.pool.positions);
        memset(b->players[0].inventory.pending_weapons,0xff,sizeof b->players[0].inventory.pending_weapons);
        out=read_digest(b);CHECK(!memcmp(&base,&out,sizeof base));++comparisons;
        for(unsigned i=0;i<16;++i){++b->players[i].inventory.ammo[9];differs(b,&base,SSA_COOP_DIGEST_PLAYERS);--b->players[i].inventory.ammo[9];}
        for(unsigned i=0;i<100;++i){++b->spawn.actors[i].activation.timer;differs(b,&base,SSA_COOP_DIGEST_ACTORS);--b->spawn.actors[i].activation.timer;}
        ++b->score;differs(b,&base,SSA_COOP_DIGEST_RULES);--b->score;
        ++b->map.data[15];differs(b,&base,SSA_COOP_DIGEST_WORLD);--b->map.data[15];
        ++b->custom.ticks;differs(b,&base,SSA_COOP_DIGEST_CONTROLS);--b->custom.ticks;
        b->spawn.pool.free_slots[0]=100;invalid(b);b->spawn.pool.free_slots[0]=99;
        b->spawn.pool.free_slots[0]=98;invalid(b);b->spawn.pool.free_slots[0]=99;
        b->spawn.pool.active_count=101;invalid(b);b->spawn.pool.active_count=0;
        b->world.width=2;invalid(b);b->world.width=1;b->map.blockmap=UINT32_MAX;invalid(b);b->map.blockmap=0;
        b->custom.count=65;invalid(b);b->custom.count=0;b->custom.event_count=65;invalid(b);b->custom.event_count=0;
        b->players[0].inventory.pending_count=11;invalid(b);b->players[0].inventory.pending_count=0;
        b->world.cells[0]=&a->players[0].entity;invalid(b);b->world.cells[0]=&b->players[0].entity;
        b->players[0].entity.owner=&a->world;invalid(b);b->players[0].entity.owner=&b->world;
        b->frame_game.flags=1;invalid(b);b->frame_game.flags=0;b->error_line=42;invalid(b);b->error_line=0;
        b->projectiles.active[99]=1;invalid(b);b->projectiles.active[99]=0;
        out=read_digest(b);CHECK(!memcmp(&base,&out,sizeof base));++comparisons;release(b);
    }
    printf("GOLDEN ");for(unsigned s=0;s<5;++s)for(unsigned i=0;i<32;++i)printf("%02x",base.sections[s][i]);printf("\n");
    release(a);printf("PASS digest values: %u relocated observer comparisons, %u mutations, %u atomic guards\n",comparisons,mutations,guards);return 0;
}
