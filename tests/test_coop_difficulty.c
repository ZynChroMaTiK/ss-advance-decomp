#include "ssa/coop_session.h"
#include "ssa/coop_digest.h"
#include "../src/native_player_access.h"
#include "../src/combat_runtime_internal.h"
#include "../src/preview_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"difficulty line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");CHECK(f && !fseek(f,0,SEEK_END));long n=ftell(f);CHECK(n>0 && !fseek(f,0,SEEK_SET));
    uint8_t *p=malloc((size_t)n);CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n && !fclose(f));*size=(size_t)n;return p;
}
static unsigned r16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t r32(const uint8_t *p){return r16(p)|(uint32_t)r16(p+2)<<16;}
static void w32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(n>>(8*i));}
/* Repair ZIP checksums so rejection reaches descriptor validation. */
static void corrupt(uint8_t *p,size_t size,unsigned original,unsigned byte,uint8_t value){
    if(original){p[byte]=value;return;}
    size_t at=0,offset=0;uint32_t crc=0;
    while(at+30<size && r32(p+at)==0x04034b50){size_t n=r32(p+at+18),names=r16(p+at+26),data=at+30+names;
        CHECK(data+n<=size);
        if(names==10 && !memcmp(p+at+30,"spawns.bin",10)){p[data+byte]=value;offset=at;crc=ssa_preview_crc32(p+data,n);w32(p+at+14,crc);}
        at=data+n;
    }
    CHECK(offset);
    while(at+46<size && r32(p+at)==0x02014b50){if(r32(p+at+42)==offset)w32(p+at+16,crc);at+=46+r16(p+at+28);}
}
static void packages(const SsaCoopPreview *base){
    SsaCoopPreview *p=calloc(1,sizeof *p),*next=calloc(1,sizeof *next);CHECK(p && next);
    uint8_t ids[3][32];
    CHECK(base->difficulty==1 && !base->difficulty_set);
    for(unsigned d=0;d<3;++d){uint8_t *bytes=NULL,id[32];size_t n=0;
        CHECK(ssa_coop_preview_launch_settings(base,1,15,d,ids[d],&bytes,&n)==1);
        CHECK(ssa_coop_preview_load(p,bytes,n)==1 && p->difficulty==d && p->difficulty_set && p->rules==15 && p->start_map==1);
        CHECK(!memcmp(ids[d],p->identity,32));
        CHECK(ssa_coop_preview_launch_settings(base,1,15,d,id,NULL,NULL)==1 && !memcmp(id,ids[d],32));
        for(unsigned operation=0;operation<3;++operation){uint8_t *copy=NULL;size_t length=0;
            CHECK((operation==0?ssa_coop_preview_launch(p,0,id,&copy,&length):
                   operation==1?ssa_coop_preview_launch_rules(p,1,0,id,&copy,&length):
                   ssa_coop_preview_roster(p,1,id,&copy,&length))==1);
            CHECK(ssa_coop_preview_load(next,copy,length)==1 && next->difficulty==d && next->difficulty_set);
            CHECK(next->player_count==(operation==2?1:base->player_count) && next->rules==(operation==1?0:15));
            ssa_coop_preview_free(next);free(copy);
        }
        for(unsigned bad=0;bad<3;++bad){uint8_t *copy=malloc(n);CHECK(copy);memcpy(copy,bytes,n);
            /* Version09 is now admitted; use a non-version byte to exercise
             * unknown-format rejection without reclassifying a valid format. */
            corrupt(copy,n,base->original,bad==0?(base->original?14:15):bad==1?(base->original?13:14):7,bad==0?3:bad==1?128:'X');
            CHECK(ssa_coop_preview_load(next,copy,n)==-1 && !next->loaded && !next->campaign.storage);free(copy);
        }
        for(unsigned bad=3;bad<=4;++bad){uint8_t sentinel[32];memset(sentinel,0x5a,32);memcpy(id,sentinel,32);uint8_t *copy=NULL;size_t length=777;
            CHECK(ssa_coop_preview_launch_settings(base,0,6,bad,id,&copy,&length)==-1 && !copy && length==777 && !memcmp(id,sentinel,32));}
        ssa_coop_preview_free(p);free(bytes);
    }
    CHECK(memcmp(ids[0],ids[1],32) && memcmp(ids[0],ids[2],32) && memcmp(ids[1],ids[2],32));
    /* Legacy launch APIs retain implicit Normal and repeatable bytes. */
    for(unsigned rules=0;rules<2;++rules){uint8_t id[32],*bytes=NULL,*copy=NULL;size_t n=0,length=0;
        CHECK((rules?ssa_coop_preview_launch_rules(base,1,15,id,&bytes,&n):ssa_coop_preview_launch(base,1,id,&bytes,&n))==1);
        CHECK(ssa_coop_preview_load(p,bytes,n)==1 && p->difficulty==1 && !p->difficulty_set);
        CHECK(ssa_coop_preview_launch(p,1,id,&copy,&length)==1 && length==n && !memcmp(copy,bytes,n));
        ssa_coop_preview_free(p);free(bytes);free(copy);
    }
    free(p);free(next);
}
static void place(SsaNativeGame *g,unsigned slot,int x,int y){SsaPlayerSpawn *p=&g->players[slot];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;p->motion.velocity_z=0;
}
static void lifecycle(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    unsigned revision=(base->rules&SSA_COOP_ALTERNATE_BALANCE)?(base->balance_revision?base->balance_revision:SSA_ENEMY_BALANCE_SE1):0;
    for(unsigned d=0;d<ssa_balance_count(revision);++d){uint8_t id[32],*bytes=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_settings(base,0,15|(base->rules&SSA_COOP_ALTERNATE_BALANCE),d,id,&bytes,&n)==1);SsaCoopDigest final[2];
        for(unsigned observer=0;observer<2;++observer){SsaCoopSession *s=NULL;
            CHECK(ssa_coop_session_open(&s,bytes,n,0,observer,rom,rn,NULL)==1);
            CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(g->damage.difficulty==ssa_balance_base(revision,d) && g->damage.alternate_balance==((base->rules&SSA_COOP_ALTERNATE_BALANCE)?(base->balance_revision?base->balance_revision:SSA_ENEMY_BALANCE_SE1):0));SsaCoopMoveCommand cmd[2]={{0}};cmd[0].controls_enabled=cmd[1].controls_enabled=1;
            /* A mismatched live difficulty cannot advance agreed gameplay. */
            g->damage.difficulty=(uint8_t)((ssa_balance_base(revision,d)+1)%3);CHECK(ssa_coop_session_step(s,2,0,cmd,2)==-1 && !g->frame_game.counter);
            g->damage.difficulty=(uint8_t)ssa_balance_base(revision,d);
            place(g,0,3500,512);CHECK(ssa_coop_session_step(s,2,0,cmd,2)==1 && ssa_coop_session_at_exit(s));
            CHECK(ssa_coop_session_advance(s,2,1,NULL)==1);g=ssa_coop_session_game(s);CHECK(g->damage.difficulty==ssa_balance_base(revision,d));
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,3,0,cmd,2)==SSA_COOP_TRAVERSE_FATAL);
            CHECK(ssa_coop_session_retry(s,3,1,NULL)==1);g=ssa_coop_session_game(s);CHECK(g->damage.difficulty==ssa_balance_base(revision,d));
            place(g,1,2500,900);g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;
            CHECK(ssa_coop_session_step(s,4,0,cmd,2)==1 && !g->players[0].inventory.health && g->players[1].inventory.health>0);
            g->map.data[g->map.sectors+10]=8;
            for(unsigned tick=1;tick<303;++tick)CHECK(ssa_coop_session_step(s,4,tick,cmd,2)==1);
            CHECK(ssa_coop_session_respawn(s,4,303,0)==1 && g->damage.difficulty==ssa_balance_base(revision,d) && g->players[0].inventory.health==(int)ssa_balance_health(revision,d));
            CHECK(ssa_coop_session_digest(s,5,303,&final[observer])==1 && ssa_coop_session_close(&s)==1);
        }
        CHECK(!memcmp(final[0].value,final[1].value,32));free(bytes);
    }
}
static int quiet(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){
    (void)v;(void)r;(void)t;(void)e;(void)a;(void)b;CHECK(0);return -1;
}
static void damage(const SsaCoopPreview *base,const uint8_t *rom,size_t rn){
    const SsaCombatRuntimeOps ops={quiet,NULL};static const int incoming[]={15,20,45},outgoing[]={45,30,20};
    SsaCoopPreview *p=calloc(1,sizeof *p);SsaNativeGame *g=calloc(1,sizeof *g);CHECK(p && g);
    for(unsigned d=0;d<3;++d){uint8_t id[32],*bytes=NULL;size_t n=0;
        CHECK(ssa_coop_preview_launch_settings(base,0,6,d,id,&bytes,&n)==1 && ssa_coop_preview_load(p,bytes,n)==1);
        for(unsigned observer=0;observer<2;++observer){CHECK(ssa_coop_preview_build_entry(p,0,observer,g,rom,rn)==1);
            SsaScriptActor *enemy=&g->spawn.actors[g->custom.first_slot];enemy->entity.type=enemy->script.type=0xcd;
            enemy->entity.body.flags=0;enemy->activation.health=100;
            for(unsigned slot=0;slot<2;++slot){SsaPlayerSpawn *player=&g->players[slot];
                player->inventory.health=player->entity_health=100;player->inventory.stat_c4=player->inventory.stat_c6=0;
                player->entity.body.flags=0x10;ssa_native_player_runtime(g,slot)->frame.timer=0;
                CHECK(ssa_combat_runtime_damage(&g->combat,&player->entity,&enemy->entity,NULL,30,&ops)==0);
                CHECK(player->inventory.health==100-incoming[d]);
            }
            CHECK(ssa_combat_runtime_damage(&g->combat,&enemy->entity,&g->players[0].entity,NULL,30,&ops)==0);
            CHECK(enemy->activation.health==100-outgoing[d]);ssa_native_game_free(g);
        }
        free(bytes);ssa_coop_preview_free(p);
    }
    free(p);free(g);
}
static void original(const uint8_t *rom,size_t rn){
    uint8_t *bytes=NULL;size_t n=0;CHECK(ssa_coop_preview_original(rom,rn,2,&bytes,&n,NULL)==1);
    SsaCoopPreview *base=calloc(1,sizeof *base),*p=calloc(1,sizeof *p);CHECK(base && p && ssa_coop_preview_load(base,bytes,n)==1);
    packages(base);free(bytes);
    SsaNativeGame *g=calloc(1,sizeof *g),*solo=calloc(1,sizeof *solo);CHECK(g && solo);
    for(unsigned d=0;d<3;++d){uint8_t id[32];bytes=NULL;
        CHECK(ssa_coop_preview_launch_settings(base,0,6,d,id,&bytes,&n)==1 && ssa_coop_preview_load(p,bytes,n)==1);
        for(unsigned map=0;map<12;++map){CHECK(ssa_native_game_init_campaign(solo,rom,rn,map,d,NULL)==1);
            for(unsigned observer=0;observer<2;++observer){CHECK(ssa_coop_preview_build_entry(p,map,observer,g,rom,rn)==1 && g->damage.difficulty==d);
                for(unsigned slot=0;slot<2;++slot)CHECK(!memcmp(&g->players[slot].inventory,&solo->players[0].inventory,sizeof(SsaInventory)));
                ssa_native_game_free(g);
            }
            ssa_native_game_free(solo);
        }
        free(bytes);ssa_coop_preview_free(p);
    }
    ssa_coop_preview_free(base);free(base);free(p);free(g);free(solo);
}
int main(int argc,char **argv){CHECK(argc==4);size_t rn,n;uint8_t *rom=read_file(argv[1],&rn),*bytes=read_file(argv[2],&n);
    SsaCoopPreview *p=calloc(1,sizeof *p);CHECK(p && ssa_coop_preview_load(p,bytes,n)==1 && p->player_count==2 && p->campaign.count==2);
    packages(p);lifecycle(p,rom,rn);ssa_coop_preview_free(p);free(bytes);
    bytes=read_file(argv[3],&n);CHECK(ssa_coop_preview_load(p,bytes,n)==1 && p->player_count==2);damage(p,rom,rn);
    ssa_coop_preview_free(p);free(bytes);free(p);original(rom,rn);free(rom);
    printf("PASS co-op difficulty: %u checks; all3 choices, identity/legacy/malformed packages, subset/map/rules retention, damage, retry/advance/respawn agreement, all12 ROM loadouts and both observers\n",checks);return 0;
}
