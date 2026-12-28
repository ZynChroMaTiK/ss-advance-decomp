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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop blast line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned blasts,evaluations,guards,views;
static SsaPlayerRuntime *player(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static uint32_t state(SsaNativeGame *g){uint32_t h=2166136261u;
    bytes(&h,&g->score,sizeof g->score);bytes(&h,g->damage.enemy_hits,sizeof g->damage.enemy_hits);bytes(&h,g->damage.enemy_kills,sizeof g->damage.enemy_kills);
    for(unsigned i=0;i<g->player_count;++i){bytes(&h,&g->players[i].inventory,sizeof g->players[i].inventory);bytes(&h,&g->players[i].entity.body,sizeof g->players[i].entity.body);bytes(&h,&g->players[i].entity.sector,sizeof g->players[i].entity.sector);bytes(&h,&player(g,i)->frame.timer,sizeof player(g,i)->frame.timer);}
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->activation.health,sizeof a->activation.health);bytes(&h,&a->entity.body,sizeof a->entity.body);bytes(&h,&a->entity.sector,sizeof a->entity.sector);}
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;CHECK(ssa_world_insert(&g->world,&p->entity)==1);
    p->entity.body.z=p->entity.body.floor*65536;p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;}
static int quiet(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){(void)v;(void)r;(void)t;(void)e;(void)a;(void)b;CHECK(0);return -1;}
static const SsaCombatRuntimeOps ops={quiet,NULL};
static void reset(SsaNativeGame *g,unsigned source,unsigned difficulty,unsigned god,unsigned variant){
    g->score=0;memset(g->damage.enemy_hits,0,sizeof g->damage.enemy_hits);memset(g->damage.enemy_kills,0,sizeof g->damage.enemy_kills);
    g->damage.difficulty=(uint8_t)difficulty;g->damage.god_mode=(uint8_t)god;g->damage.frame_counter=42;
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];p->inventory.health=p->entity_health=123;
        p->inventory.stat_c4=variant==0?40:variant==1?1:0;p->inventory.stat_c6=variant==1?3:0;
        p->entity.body.flags=(uint16_t)(0x10|(variant==1?1:variant==2 && (i&1)?0x20:0));player(g,i)->frame.timer=0;
    }
    for(unsigned i=0;i<3;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        a->entity.type=a->script.type=(uint16_t)(0xcd+(source*3+variant+difficulty+i)%12);
        a->entity.body.flags=(uint16_t)(variant==1?1:variant==2 && i==2?0x20:0);a->script.flags=a->entity.body.flags;a->activation.health=80;a->activation.timer=a->script.timer=0;
    }
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];a->entity.type=a->script.type=(uint16_t)(source==1 || source==3?0x67:0xcd);
}
typedef struct Expected {SsaEntity *actual,body;SsaInventory inventory;int16_t health;uint16_t timer;int player;unsigned slot;} Expected;
typedef struct Prediction {SsaNativeGame *g;SsaCombatDamage damage;Expected *current;const SsaEntity *source,*owner;unsigned credit;uint32_t score,hits;} Prediction;
static int original_effect(void *v,const SsaCombatDamageTarget *t,SsaCombatDamageEvent e,uint32_t a,uint32_t b){Prediction *p=v;(void)a;(void)b;
    if(e==SSA_COMBAT_DAMAGE_REWARD)return ssa_combat_reward(t->entity->type,&p->score);
    CHECK(e==SSA_COMBAT_DAMAGE_SOUND);return 0;
}
static int original_hit(void *v,SsaEntity *target,uint32_t amount){Prediction *p=v;Expected *x=p->current;CHECK(target==x->actual);
    if(target==p->owner && ssa_combat_boss_projectile(&p->g->combat,p->source,p->owner))return 0;
    if(x->player>=0 && p->credit && (unsigned)x->player!=p->credit-1 && !p->g->combat.coop_friendly_fire)return 0;
    SsaCombatDamage d=p->damage;SsaCombatDamageOps effects={original_effect,p};
    d.player_count=1;d.arena_mode=0;d.winner=0;d.credited_kills=NULL;d.credit_player=p->credit;
    d.source=p->source;d.source_owner=p->owner;d.hurt_flash=0;d.shot_hit_count=&p->hits;
    if(x->player>=0){d.local_player=(uint16_t)x->player;d.local_flags=p->g->players[x->player].motion.movement.flags;}
    SsaCombatDamageTarget victim={&x->body,x->player>=0?&x->inventory.health:&x->health,&x->timer,x->player>=0?&x->inventory:NULL};
    CHECK(ssa_combat_damage(&d,&victim,amount,&effects)==0);
    memcpy(p->damage.enemy_hits,d.enemy_hits,sizeof d.enemy_hits);memcpy(p->damage.enemy_kills,d.enemy_kills,sizeof d.enemy_kills);return 0;
}
typedef struct ScopeBlast {SsaEntity *source;const SsaEntity *owner;uint32_t radius,amount;int players;} ScopeBlast;
static int scoped(void *v,SsaCombatScope *scope){ScopeBlast *c=v;return ssa_combat_scope_explode(scope,c->source,c->source,c->owner,c->radius,c->amount,c->players);}
static void compare(SsaNativeGame *g,SsaEntity *source,const SsaEntity *owner,unsigned credit,uint32_t radius,uint32_t amount,int players){
    Expected expected[100]={0};Prediction prediction={0};uint8_t frags=73;uint32_t hits=0;unsigned count=g->spawn.pool.active_count;
    g->damage.shot_hit_count=&hits;g->damage.credited_kills=&frags;g->damage.credit_player=15;g->damage.winner=9;
    g->damage.source=&g->players[0].entity;g->damage.source_owner=source;g->damage.hurt_flash=37;g->damage.local_flags=0x1234;
    prediction.g=g;prediction.damage=g->damage;prediction.source=source;prediction.owner=owner;prediction.credit=credit;prediction.score=g->score;
    for(unsigned i=0;i<count;++i){Expected *x=&expected[i];unsigned slot=g->spawn.pool.active_slots[i];x->slot=slot;
        x->actual=ssa_script_spawn_entity(&g->spawn,g->combat.reserved,slot);CHECK(x->actual);x->body=*x->actual;x->player=-1;
        for(unsigned j=0;j<g->player_count;++j)if(x->actual==&g->players[j].entity){x->player=(int)j;x->inventory=g->players[j].inventory;x->timer=player(g,j)->frame.timer;}
        if(x->player<0){x->health=g->spawn.actors[slot].activation.health;x->timer=g->spawn.actors[slot].activation.timer;}
        prediction.current=x;SsaCombatExplosion workspace={0};SsaCombatExplosionOps callbacks={original_hit,&prediction};
        /* Independent calls preserve the original per-target formula without
         * multiplying the0x67 player reduction through the shared roster. */
        CHECK(ssa_combat_explode(&workspace,&g->map,source,&x->actual,1,1,radius,amount,players,&callbacks)==0);++evaluations;
    }
    if(blasts&1){ScopeBlast call={source,owner,radius,amount,players};CHECK(ssa_combat_scope_run(&g->combat,&ops,scoped,&call)==0);}
    else CHECK(ssa_combat_runtime_explode(&g->combat,source,source,owner,radius,amount,players,&ops)==0);
    ++blasts;
    for(unsigned i=0;i<count;++i){Expected *x=&expected[i];CHECK(!memcmp(&x->actual->body,&x->body.body,sizeof x->body.body));
        if(x->player>=0){CHECK(!memcmp(&g->players[x->player].inventory,&x->inventory,sizeof x->inventory));CHECK(g->players[x->player].entity_health==x->inventory.health && player(g,(unsigned)x->player)->frame.timer==x->timer);}
        else CHECK(g->spawn.actors[x->slot].activation.health==x->health && g->spawn.actors[x->slot].activation.timer==x->timer);
    }
    CHECK(g->score==prediction.score && hits==prediction.hits && frags==73 && !g->sound_serial);
    CHECK(!memcmp(&g->damage,&prediction.damage,sizeof g->damage) && !g->combat.updating && !g->spawn.updating && !g->combat.explosion.updating);
    g->damage.shot_hit_count=NULL;g->damage.credited_kills=NULL;
}
static void rejected(SsaNativeGame *g,SsaEntity *origin,const SsaEntity *source,const SsaEntity *owner,uint32_t radius,int players){
    uint32_t hash=state(g);SsaCombatDamage before=g->damage;
    CHECK(ssa_combat_runtime_explode(&g->combat,origin,source,owner,radius,1000,players,&ops)==-1 && state(g)==hash && !memcmp(&before,&g->damage,sizeof before));++guards;
}
int main(int argc,PathChar **argv){size_t rn,n;SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);
        for(unsigned map=0;map<2;++map){uint32_t agreed=0;
        for(unsigned observer=0;observer<c->player_count;++observer){CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && g->custom.count==3);
            SsaScriptActor *actor=&g->spawn.actors[g->custom.first_slot];int offset=g->custom.actors[0].x-1536;
            for(unsigned i=0;i<g->player_count;++i){static const int dx[]={-256,-128,0,128,256,768};place(g,i,offset+1536+dx[i%6],offset+512+(int)(i/6)*64);}
            for(unsigned friendly=0;friendly<2;++friendly)for(unsigned source=0;source<4;++source)for(int players=0;players<2;++players){
                g->combat.coop_friendly_fire=friendly;
                for(unsigned radius=0;radius<4;++radius)for(unsigned difficulty=0;difficulty<3;++difficulty)for(unsigned god=0;god<2;++god)for(unsigned variant=0;variant<3;++variant){
                    static const uint32_t radii[]={0,256*256,1024*1024,UINT32_MAX};reset(g,source,difficulty,god,variant);
                    SsaEntity *origin=source==2?&g->players[0].entity:&actor[0].entity;
                    const SsaEntity *owner=source==1?&actor[1].entity:source==3?&g->players[1].entity:NULL;
                    compare(g,origin,owner,source==2?1:source==3?2:0,radii[radius],variant==2?37:1000,players);
                }
            }
            g->combat.coop_friendly_fire=0;
            for(unsigned kind=0xd7;kind<=0xd8;++kind){reset(g,1,1,0,0);actor[1].entity.type=actor[1].script.type=(uint16_t)kind;
                compare(g,&actor[0].entity,&actor[1].entity,0,1024*1024,1000,1);CHECK(actor[1].activation.health==80);}
            /* Reversing active-pool order must not redistribute blast strength. */
            reset(g,1,1,0,0);compare(g,&actor[0].entity,&actor[1].entity,0,1024*1024,1000,1);uint32_t canonical=state(g);
            SsaEntityPool pool=g->spawn.pool;unsigned count=pool.active_count;
            for(unsigned i=0;i<count;++i){unsigned slot=pool.active_slots[count-1-i];g->spawn.pool.active_slots[i]=(uint8_t)slot;g->spawn.pool.positions[slot]=(uint8_t)i;}
            reset(g,1,1,0,0);compare(g,&actor[0].entity,&actor[1].entity,0,1024*1024,1000,1);CHECK(state(g)==canonical);g->spawn.pool=pool;
            reset(g,1,1,0,0);SsaEntity foreign=actor[0].entity;
            rejected(g,&actor[0].entity,&foreign,&actor[1].entity,1000000,1);
            rejected(g,&foreign,&actor[0].entity,&actor[1].entity,1000000,1);
            rejected(g,&actor[1].entity,&actor[0].entity,&actor[1].entity,1000000,1);
            rejected(g,&actor[0].entity,&actor[0].entity,NULL,1000000,1);
            rejected(g,&actor[0].entity,&actor[0].entity,&foreign,1000000,1);
            rejected(g,&actor[0].entity,&actor[0].entity,&actor[1].entity,1000000,2);
            g->combat.coop_friendly_fire=2;
            rejected(g,&g->players[0].entity,&g->players[0].entity,NULL,0,1);
            rejected(g,&actor[0].entity,&actor[0].entity,&g->players[1].entity,0,1);
            g->combat.coop_friendly_fire=0;
            int16_t sector=actor[2].entity.sector;actor[2].entity.sector=-1;rejected(g,&actor[0].entity,&actor[0].entity,&actor[1].entity,0,1);actor[2].entity.sector=sector;
            /* A late invalid protected teammate must still reject the entire
             * read-only plan, preserving prior self/enemy hits. */
            unsigned last=c->player_count-1;sector=g->players[last].entity.sector;g->players[last].entity.sector=-1;
            rejected(g,&actor[0].entity,&actor[0].entity,&g->players[0].entity,0,1);g->players[last].entity.sector=sector;
            actor[2].entity.body.flags=0x10;rejected(g,&actor[0].entity,&actor[0].entity,&actor[1].entity,100000000,1);actor[2].entity.body.flags=0;
            uint16_t type=g->players[1].entity.type;g->players[1].entity.type=0xcd;
            rejected(g,&actor[0].entity,&actor[0].entity,&g->players[0].entity,100000000,0);g->players[1].entity.type=type;
            actor[0].entity.type=0xe1;rejected(g,&actor[0].entity,&actor[0].entity,NULL,1000000,1);actor[0].entity.type=0xcd;
            g->combat.arena_authority=1;rejected(g,&actor[0].entity,&actor[0].entity,NULL,1000000,1);g->combat.arena_authority=0;
            reset(g,0,1,0,0);uint32_t hash=state(g);SsaCoopMoveCommand commands[16]={0};CHECK(ssa_coop_preview_traverse(g,0,commands,c->player_count)==-1 && state(g)==hash);
            if(observer)CHECK(hash==agreed);else agreed=hash;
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
    printf("PASS co-op blasts: %u observer/map views, %u blast plans, %u original single-target evaluations, %u atomic rejection guards; self-damage with friendly fire on/off, independent player scaling, original radius/reject/armor/rewards, boss immunity, pool-order independence, scoped/direct parity, no projectile or actor dispatch; Original/Software/Vulkan\n",views,blasts,evaluations,guards);return 0;
}
