#include "native_player_access.h"
#include "coop_internal.h"
#include "enemy_hostile_internal.h"
#include "enemy_prion_internal.h"
#include "combat_runtime_internal.h"

int ssa_coop_prion_policy_valid(const SsaNativeGame *g){
    if(g->entities.combat!=&g->combat || g->entities.fast_converted!=1 || g->entities.nearest_converted!=1 ||
       g->actor_runtime.fast_converted!=1 || g->actor_runtime.fast_boss_prion!=ssa_balance_boss_prion_active(g->damage.alternate_balance) ||
       g->combat.prion_balance!=1 || g->projectiles.ballistic_player_prion!=1)return 0;
    for(unsigned i=0;i<g->player_count;++i){const SsaPlayerGameplay *p=ssa_native_player_gameplay_const(g,i);
        if(g->entities.players[i]!=p || !p->runtime || p->runtime!=g->combat.players[i] || p->runtime->player!=&g->players[i])return 0;}
    for(unsigned slot=0;slot<100;++slot)if(g->spawn.pool.occupied[slot]){
        const SsaEntity *e=g->spawn.actors[slot].owned?&g->spawn.actors[slot].entity:
            slot<g->combat.reserved_count?g->combat.reserved[slot]:NULL;
        if(!e || g->entities.entities[slot]!=e || e->owner!=&g->world)return 0;
    }
    return 1;
}
int ssa_coop_conversion_valid(const SsaNativeGame *g,const SsaScriptActor *a){
    if(!(a->entity.body.flags&0x400))return !a->parameter34 && !a->parameter36;
    unsigned period=ssa_balance_prion_drain_period(g->damage.alternate_balance,a->entity.type);
    return g->coop_prion_controls && a->activation.state && a->parameter34==period && a->parameter36<=period;
}

/* Private traversal owns these controllers in stable game storage. It never
 * binds them to the ordinary entity dispatcher (which also steps players). */
int ssa_coop_cd_valid(const SsaNativeGame *g,unsigned slot){
    const SsaScriptActor *a=&g->spawn.actors[slot];
    const SsaEnemyCdRuntime *r=&g->game.owned_cd[slot];
    unsigned i=slot-g->custom.first_slot;
    if((!g->coop_original && g->custom.actors[i].reserved) ||
       g->game.cd_game.activation!=&g->spawn.game || g->game.enemy_crowd_slide>1 ||
       g->queries.updating || g->queries.spawn!=&g->spawn || g->queries.math!=&g->math ||
       g->queries.ray.updating || g->combat.explosion.updating || g->damage.arena_mode ||
       g->combat.score!=&g->score || g->level_runtime.script.updating ||
       g->queries.ops.context!=&g->queries || !g->queries.ops.visibility ||
       !g->queries.ops.nearest || !g->queries.ops.path || g->entities.enemies[slot] ||
       r->updating || r->controller.updating || r->navigation.updating ||
       a->activation.updating || a->activation.state>2)return 0;
    if(!a->owned)return g->custom.activated[i] && !g->spawn.pool.occupied[slot] &&
        !r->active && r->controller.destroy_requested;
    if(!g->spawn.pool.occupied[slot] || a->entity.owner!=&g->world ||
       a->script.type!=0xcd || (!g->coop_original && a->script.trigger) || a->activation.entity!=&a->entity ||
       a->entity.type!=((g->coop_original || g->custom.activated[i])?0xcd:0) || a->group_released>1 ||
       (a->entity.body.flags&0x10) ||
       !ssa_coop_conversion_valid(g,a) ||
       (a->activation.state==2)!=!!a->group_released)return 0;
    if(r->active){
        if(r->active!=1 || r->spawn!=&g->spawn || r->math!=&g->math || r->slot!=slot ||
           r->game!=&g->game.cd_game || r->walk_count!=&g->game.walk_count ||
           r->controller.activation!=&a->activation || r->controller.navigation!=&r->navigation ||
           r->navigation.entity!=&a->entity || r->controller.destroy_requested ||
           r->converted_combat!=g->coop_prion_controls || r->crowd_slide!=g->game.enemy_crowd_slide)return 0;
    }else if(a->activation.state || r->controller.destroy_requested)return 0;
    SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
    return ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)>=0;
}
static int presentation(void *v,const SsaEnemyCd *cd,SsaEnemyCdEvent event,SsaEntity *other,int32_t a,int32_t b,int32_t c){
    (void)other;(void)b;(void)c;
    if(event==SSA_ENEMY_CD_SOUND || event==SSA_ENEMY_CD_STOP_SOUND)
        ssa_coop_enemy_sound(v,cd->activation->entity,(unsigned)a,event==SSA_ENEMY_CD_STOP_SOUND);
    return event==SSA_ENEMY_CD_ANIMATION || event==SSA_ENEMY_CD_SOUND || event==SSA_ENEMY_CD_STOP_SOUND?0:-1;
}
static int damage_event(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,enum SsaCombatDamageEvent e,uint32_t a,uint32_t b){
    (void)v;(void)r;(void)t;(void)e;(void)a;(void)b;return -1;
}
/* Distances at1/256 world-unit precision avoid overflow even across signed
 * fixed-point extremes. Strict improvement retains the lowest slot on ties. */
static SsaPlayerSpawn *target(SsaNativeGame *g,const SsaEntity *e){
    SsaPlayerSpawn *best=NULL;uint64_t distance=UINT64_MAX;
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
        if(!p->active || p->inventory.health<=0 || (p->entity.body.flags&0x20))continue;
        int64_t x=((int64_t)e->body.x-p->entity.body.x)/256,y=((int64_t)e->body.y-p->entity.body.y)/256;
        uint64_t d=(uint64_t)(x*x+y*y);
        if(d<distance){distance=d;best=p;}
    }return best;
}
int ssa_coop_enemies_tick(SsaNativeGame *g){
    const SsaCombatRuntimeOps combat={damage_event,NULL};
    const SsaCombatCdOps ops={&combat,presentation,g};
    SsaEnemyCdGame *shared=&g->game.cd_game;
    SsaEntity *previous=shared->player;int32_t x=shared->player_x,y=shared->player_y;
    uint32_t counter=g->damage.frame_counter;int result=0;
    g->game.walk_count=0;g->queries.path.segment_count=0;
    g->damage.frame_counter=g->frame_game.counter+1;
    /* Once projectiles can reuse slots, follow the native mutable pool order,
     * including its skip of the last slot swapped into a removed position. */
    for(unsigned index=0;index<(g->coop_projectile_controls?g->spawn.pool.active_count:g->custom.count);++index){
        unsigned slot=g->coop_projectile_controls?g->spawn.pool.active_slots[index]:g->custom.first_slot+index;
        if(g->projectiles.active[slot]){if(ssa_coop_projectile_step(g,slot)<0){result=-1;break;}continue;}
        if(!g->coop_original && (slot<g->custom.first_slot || slot>=g->custom.first_slot+g->custom.count))continue;
        unsigned i=slot-g->custom.first_slot;
        if(!g->coop_original && g->coop_actor_retired[i])continue;
        SsaScriptActor *a=&g->spawn.actors[slot];SsaEnemyCdRuntime *r=&g->game.owned_cd[slot];
        if(!a->owned || !ssa_coop_enemy_type(a->entity.type))continue;
        ssa_combat_stop_dying_kamikaze(&g->combat,&a->entity,a->activation.health);
        if((a->entity.blast_x || a->entity.blast_y) && ssa_world_blast_step(&g->world,&a->entity,1)<0){result=-1;break;}
        SsaPlayerSpawn *p=target(g,&a->entity);
        unsigned corpse=ssa_coop_enemy_corpse(a->entity.type);
        if(!p && !g->coop_prion_controls && a->activation.state!=corpse)continue;
        if(!p)p=&g->players[0]; /* Corpse lifecycle does not target a player. */
        SsaEnemyCdFrame frame={1,g->enemy_speeds[a->entity.type-0xcd],g->frame_game.counter+1,0,g->custom.architecture?2:1,0,0};
        unsigned repeats=g->coop_prion_controls &&
            ssa_enemy_prion_fast(a,ssa_balance_boss_prion_active(g->damage.alternate_balance))?2:1;
        for(unsigned pass=0;pass<repeats;++pass){
            SsaEntity *chosen=&p->entity;
            if(g->coop_prion_controls && a->activation.health>0 &&
               (a->entity.type==0xcd || g->enemies.active[slot])){
                SsaEnemyNavigation *nav=a->entity.type==0xcd?&r->navigation:&g->enemies.navigation[slot];
                int selected=ssa_enemy_converted_select(&g->entities,&a->entity,nav,&chosen);
                if(selected<0){result=-1;break;}
                if(selected && !chosen)break;
            }
            /* Original ranged creation reads navigation.target for pitch.
             * Bind it to the chosen canonical player even before Prion policy. */
            if(!g->coop_prion_controls && ssa_coop_enemy_ranged(a->entity.type) &&
               g->enemies.active[slot] && a->activation.health>0){
                SsaEnemyNavigation *nav=&g->enemies.navigation[slot];
                if(nav->target!=chosen){nav->phase=0;nav->navigation_flags&=UINT8_C(0xfe);}
                nav->target=chosen;nav->target_timer=600;
            }
            if(a->entity.type==0xcd){
                shared->player=chosen;shared->player_x=chosen->body.x;shared->player_y=chosen->body.y;
                if(!r->active){
                    if(ssa_enemy_cd_runtime_init(r,&g->spawn,slot,&g->math,shared,&g->game.walk_count)<0){result=-1;break;}
                    r->crowd_slide=g->game.enemy_crowd_slide;
                }
                r->converted_combat=g->coop_prion_controls;
                if(ssa_combat_cd_step(&g->combat,r,&frame,&g->queries.ops,&ops)<0){result=-1;break;}
            }else if(ssa_coop_melee_step(g,slot,chosen,&frame)<0){result=-1;break;}
            if(!a->owned || a->activation.health<=0 || (a->entity.body.flags&0x20))break;
        }
        if(result<0)break;

    }
    shared->player=previous;shared->player_x=x;shared->player_y=y;
    g->damage.frame_counter=counter;return result;
}
