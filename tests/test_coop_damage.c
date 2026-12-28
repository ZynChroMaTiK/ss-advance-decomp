#include "ssa/coop_session.h"
#include "ssa/pc_scene.h"
#include "../src/combat_runtime_internal.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#include <wchar.h>
typedef wchar_t PathChar;
#define main wmain
#define open_input(path) _wfopen(path,L"rb")
#else
typedef char PathChar;
#define open_input(path) fopen(path,"rb")
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop damage line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned cases,guards,views,protected_hits,self_hits,team_hits;
static SsaPlayerRuntime *player(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static uint32_t state(SsaNativeGame *g){uint32_t h=2166136261u;
    bytes(&h,&g->score,sizeof g->score);bytes(&h,g->damage.enemy_hits,sizeof g->damage.enemy_hits);bytes(&h,g->damage.enemy_kills,sizeof g->damage.enemy_kills);
    for(unsigned i=0;i<g->player_count;++i){bytes(&h,&g->players[i].inventory,sizeof g->players[i].inventory);bytes(&h,&g->players[i].entity.body,sizeof g->players[i].entity.body);bytes(&h,&player(g,i)->frame.timer,sizeof player(g,i)->frame.timer);}
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->activation.health,sizeof a->activation.health);bytes(&h,&a->entity.body,sizeof a->entity.body);}
    return h;
}
static int quiet(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){(void)v;(void)r;(void)t;(void)e;(void)a;(void)b;CHECK(0);return -1;}
static const SsaCombatRuntimeOps ops={quiet,NULL};
static int original(void *v,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){(void)a;(void)b;
    if(e==SSA_COMBAT_DAMAGE_REWARD)return ssa_combat_reward(t->entity->type,v);CHECK(e==SSA_COMBAT_DAMAGE_SOUND);return 0;}
static void compare(SsaNativeGame *g,SsaEntity *target,int16_t *health,uint16_t *timer,SsaInventory *inventory,const SsaEntity *source,const SsaEntity *owner,unsigned credit,uint32_t amount){
    SsaEntity body=*target;int16_t hp=*health;uint16_t clock=timer?*timer:0;SsaInventory inv=inventory?*inventory:(SsaInventory){0};
    uint32_t hits=0,expected_hits=0,score=g->score;uint8_t frags=73;
    g->damage.shot_hit_count=&hits;g->damage.credited_kills=&frags;g->damage.credit_player=15;g->damage.winner=9;
    g->damage.source=&g->players[0].entity;g->damage.source_owner=source;g->damage.hurt_flash=37;g->damage.local_flags=0x1234;
    SsaCombatDamage before=g->damage,baseline=before;SsaCombatDamageOps effects={original,&score};
    baseline.player_count=1;baseline.arena_mode=0;baseline.winner=0;baseline.credited_kills=NULL;
    baseline.source=source;baseline.source_owner=owner;baseline.credit_player=credit;baseline.hurt_flash=0;baseline.shot_hit_count=&expected_hits;
    if(inventory){baseline.local_player=target->player_index;baseline.local_flags=g->players[target->player_index].motion.movement.flags;}
    SsaCombatDamageTarget victim={&body,inventory?&inv.health:&hp,timer?&clock:NULL,inventory?&inv:NULL};
    CHECK(ssa_combat_damage(&baseline,&victim,amount,&effects)==0);
    CHECK(ssa_combat_runtime_damage(&g->combat,target,source,owner,amount,&ops)==0);++cases;
    CHECK(*health==*victim.health && (!timer || *timer==clock) && !memcmp(&target->body,&body.body,sizeof body.body));
    if(inventory)CHECK(!memcmp(inventory,&inv,sizeof inv) && g->players[target->player_index].entity_health==inventory->health);
    CHECK(g->score==score && hits==expected_hits && frags==73 && !g->sound_serial);
    memcpy(before.enemy_hits,baseline.enemy_hits,sizeof before.enemy_hits);memcpy(before.enemy_kills,baseline.enemy_kills,sizeof before.enemy_kills);
    CHECK(!memcmp(&before,&g->damage,sizeof before));
    CHECK(!g->combat.updating && !g->spawn.updating && !g->damage.updating);
    for(unsigned i=0;i<g->player_count;++i)CHECK(!player(g,i)->updating);
    g->damage.shot_hit_count=NULL;g->damage.credited_kills=NULL;
}
static void rejected(SsaNativeGame *g,SsaEntity *target,const SsaEntity *source,const SsaEntity *owner){
    uint32_t hash=state(g);SsaCombatDamage before=g->damage;
    CHECK(ssa_combat_runtime_damage(&g->combat,target,source,owner,20,&ops)==-1 && state(g)==hash && !memcmp(&before,&g->damage,sizeof before));++guards;
}
static void protected_hit(SsaNativeGame *g,SsaEntity *target,const SsaEntity *source,const SsaEntity *owner){
    uint32_t hash=state(g),hits=0;g->damage.shot_hit_count=&hits;SsaCombatDamage before=g->damage;
    CHECK(ssa_combat_runtime_damage(&g->combat,target,source,owner,1000,&ops)==0 && state(g)==hash && !hits && !memcmp(&before,&g->damage,sizeof before));
    g->damage.shot_hit_count=NULL;++protected_hits;
}
typedef struct ScopeCase{SsaNativeGame *g;SsaEntity *source,*target;}ScopeCase;
static int scoped(void *v,SsaCombatScope *scope){ScopeCase *c=v;uint32_t hash=state(c->g);
    CHECK(ssa_combat_scope_explode(scope,c->source,c->source,NULL,1000000,100,2)==-1 && state(c->g)==hash);
    CHECK(ssa_combat_scope_damage(scope,&c->g->players[1].entity,&c->g->players[0].entity,NULL,20)==0 && state(c->g)==hash);
    CHECK(ssa_combat_scope_melee(scope,c->target,c->source,30)==0);return 0;}
int main(int argc,PathChar **argv){size_t rn,n;SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);
        for(unsigned map=0;map<2;++map){uint32_t agreed=0;
        for(unsigned observer=0;observer<c->player_count;++observer){CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && g->combat.coop_campaign==1);
            SsaScriptActor *enemy=&g->spawn.actors[g->custom.first_slot],*other=enemy+1;
            enemy->entity.type=enemy->script.type=0xcd;other->entity.type=other->script.type=0xce;
            enemy->entity.body.flags=other->entity.body.flags=0;enemy->activation.health=other->activation.health=30000;
            for(unsigned slot=0;slot<c->player_count;++slot)for(unsigned difficulty=0;difficulty<3;++difficulty)for(unsigned god=0;god<2;++god)
                for(unsigned armor=0;armor<3;++armor)for(unsigned immune=0;immune<2;++immune)for(unsigned hit=0;hit<6;++hit){
                    static const uint32_t amounts[]={0,1,10,1000,65535,UINT32_MAX};SsaPlayerSpawn *p=&g->players[slot];
                    p->inventory.health=p->entity_health=123;p->inventory.stat_c4=armor==0?0:armor==1?1:40;p->inventory.stat_c6=armor==0?0:armor==1?3:20;
                    p->entity.body.flags=(uint16_t)(0x10|immune);player(g,slot)->frame.timer=42;
                    g->damage.difficulty=(uint8_t)difficulty;g->damage.god_mode=(uint8_t)god;g->damage.frame_counter=cases;
                    compare(g,&p->entity,&p->inventory.health,&player(g,slot)->frame.timer,&p->inventory,&enemy->entity,NULL,0,amounts[hit]);
                }
            for(unsigned i=0;i<c->player_count;++i){g->players[i].inventory.health=g->players[i].entity_health=123;g->players[i].entity.body.flags=0x10;player(g,i)->frame.timer=0;}
            g->damage.god_mode=0;
            for(unsigned slot=0;slot<c->player_count;++slot)for(unsigned kind=0;kind<12;++kind)for(unsigned difficulty=0;difficulty<3;++difficulty){
                other->entity.type=other->script.type=(uint16_t)(0xcd+kind);other->entity.body.flags=0;other->activation.health=50;
                g->damage.difficulty=(uint8_t)difficulty;
                compare(g,&other->entity,&other->activation.health,&other->activation.timer,NULL,&g->players[slot].entity,NULL,slot+1,10);
                other->entity.body.flags&=~1u;
                compare(g,&other->entity,&other->activation.health,&other->activation.timer,NULL,&g->players[slot].entity,NULL,slot+1,1000);
                compare(g,&other->entity,&other->activation.health,&other->activation.timer,NULL,&g->players[slot].entity,NULL,slot+1,1000);
            }
            /* Synthetic registered projectile sources test owner attribution,
             * not projectile motion, collision, allocation or blast delivery. */
            other->entity.type=other->script.type=0xce;g->damage.difficulty=1;
            for(unsigned kind=0x65;kind<=0x69;++kind){enemy->entity.type=(uint16_t)kind;other->entity.body.flags=0;other->activation.health=20;
                compare(g,&other->entity,&other->activation.health,&other->activation.timer,NULL,&enemy->entity,&g->players[1].entity,2,100);
                SsaPlayerSpawn *p=&g->players[1];p->entity.body.flags=0x10;p->inventory.health=p->entity_health=123;
                compare(g,&p->entity,&p->inventory.health,&player(g,1)->frame.timer,&p->inventory,&enemy->entity,&other->entity,0,10);
                protected_hit(g,&p->entity,&enemy->entity,&g->players[0].entity);rejected(g,&other->entity,&enemy->entity,NULL);
            }
            /* Real original damage routine on value copies: self and teammate,
             * direct and all admitted owned-projectile source types. The source
             * bodies are attribution fixtures, not dispatched projectiles. */
            for(unsigned friendly=0;friendly<2;++friendly)for(unsigned slot=0;slot<c->player_count;++slot)
                for(unsigned source_kind=0;source_kind<6;++source_kind)for(unsigned teammate=0;teammate<2;++teammate)
                for(unsigned difficulty=0;difficulty<3;++difficulty)for(unsigned god=0;god<2;++god)
                for(unsigned armor=0;armor<3;++armor)for(unsigned immune=0;immune<2;++immune)for(unsigned hit=0;hit<6;++hit){
                    static const uint32_t amounts[]={0,1,10,1000,65535,UINT32_MAX};SsaPlayerSpawn *p=&g->players[slot];
                    unsigned shooter=teammate?(slot+1)%c->player_count:slot;
                    const SsaEntity *source=source_kind?&enemy->entity:&g->players[shooter].entity;
                    const SsaEntity *owner=source_kind?&g->players[shooter].entity:NULL;
                    enemy->entity.type=(uint16_t)(0x64+source_kind);g->combat.coop_friendly_fire=friendly;
                    p->inventory.health=p->entity_health=123;p->inventory.stat_c4=armor==0?0:armor==1?1:40;p->inventory.stat_c6=armor==0?0:armor==1?3:20;
                    p->entity.body.flags=(uint16_t)(0x10|immune);player(g,slot)->frame.timer=42;
                    g->damage.difficulty=(uint8_t)difficulty;g->damage.god_mode=(uint8_t)god;g->damage.frame_counter=cases;
                    if(teammate && !friendly)protected_hit(g,&p->entity,source,owner);
                    else{compare(g,&p->entity,&p->inventory.health,&player(g,slot)->frame.timer,&p->inventory,source,owner,shooter+1,amounts[hit]);
                        if(teammate)++team_hits;else ++self_hits;}
                }
            g->combat.coop_friendly_fire=0;g->damage.god_mode=0;g->damage.difficulty=1;
            for(unsigned i=0;i<c->player_count;++i){g->players[i].inventory.health=g->players[i].entity_health=123;g->players[i].entity.body.flags=0x10;player(g,i)->frame.timer=0;}
            for(unsigned kind=0xd7;kind<=0xd8;++kind){enemy->entity.type=0x65;other->entity.type=(uint16_t)kind;other->entity.body.flags=0;other->activation.health=42;
                uint32_t hash=state(g);CHECK(ssa_combat_runtime_damage(&g->combat,&other->entity,&enemy->entity,&other->entity,10,&ops)==0 && state(g)==hash);
                g->combat.boss_projectile_immunity=0;
                compare(g,&other->entity,&other->activation.health,&other->activation.timer,NULL,&enemy->entity,&other->entity,0,10);
                g->combat.boss_projectile_immunity=1;
            }
            other->entity.type=other->script.type=0xce;
            enemy->entity.type=enemy->script.type=0xcd;other->entity.body.flags=0;other->activation.health=50;
            compare(g,&other->entity,&other->activation.health,&other->activation.timer,NULL,&enemy->entity,NULL,0,1000);
            SsaEntity foreign=enemy->entity;
            g->combat.coop_friendly_fire=2;rejected(g,&g->players[1].entity,&g->players[0].entity,NULL);rejected(g,&g->players[0].entity,&g->players[0].entity,NULL);g->combat.coop_friendly_fire=0;
            rejected(g,&g->players[1].entity,NULL,NULL);rejected(g,&other->entity,&foreign,NULL);rejected(g,&other->entity,&enemy->entity,&foreign);
            other->entity.type=0xe1;rejected(g,&other->entity,&enemy->entity,NULL);other->entity.type=0xce;
            enemy->entity.type=0xe1;rejected(g,&other->entity,&enemy->entity,NULL);enemy->entity.type=0xcd;
            rejected(g,&other->entity,&enemy->entity,&other->entity);
            uint32_t hash=state(g);CHECK(ssa_combat_runtime_explode(&g->combat,&enemy->entity,&enemy->entity,NULL,1000000,100,2,&ops)==-1 && state(g)==hash);++guards;
            CHECK(ssa_combat_runtime_damage(&g->combat,NULL,NULL,NULL,100,&ops)==0 && state(g)==hash);
            g->combat.arena_authority=1;rejected(g,&other->entity,&enemy->entity,NULL);g->combat.arena_authority=0;
            g->damage.arena_mode=1;rejected(g,&other->entity,&enemy->entity,NULL);g->damage.arena_mode=0;
            g->combat.coop_campaign=2;rejected(g,&other->entity,&enemy->entity,NULL);g->combat.coop_campaign=1;
            other->activation.health=50;other->entity.body.flags=0;ScopeCase call={g,&enemy->entity,&other->entity};CHECK(ssa_combat_scope_run(&g->combat,&ops,scoped,&call)==0 && other->activation.health==20);
            SsaCoopMoveCommand cmd[16]={0};hash=state(g);CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==-1 && state(g)==hash); /* Enemy dispatch is still excluded. */
            hash=state(g);if(observer)CHECK(hash==agreed);else agreed=hash;
            CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(state(g)==hash && !g->frame_game.counter && !g->error_line);ssa_native_game_free(g);++views;
        }}ssa_coop_preview_free(c);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(c);free(rom);
    printf("PASS co-op campaign damage: %u observer/map views, %u original single-player comparisons, %u rejection guards, 88 boss-immunity policy checks, %u self-hit comparisons, %u friendly-fire comparisons, %u protected teammate hits; per-player armor/difficulty/god/immunity, all12 enemy counters/rewards, repeated-hit protection, scoped melee, owner attribution, observer isolation; no audio/network or attack dispatch; Original/Software/Vulkan\n",views,cases,guards,self_hits,team_hits,protected_hits);return 0;
}
