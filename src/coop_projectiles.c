#include "native_player_access.h"
#include "coop_internal.h"
#include <string.h>

/* Authored identities belong to the map, not to reusable native pool slots. */
void ssa_coop_retire_actors(SsaNativeGame *g){
    if(g->coop_original || !g->coop_projectile_controls)return;
    for(unsigned i=0;i<ssa_coop_actor_count(g);++i)
        if(g->custom.activated[i] && !g->spawn.actors[ssa_coop_actor_slot(g,i)].owned)
            g->coop_actor_retired[i]=1;
}
int ssa_coop_projectiles_valid(const SsaNativeGame *g,unsigned controls){
    const SsaProjectileRuntime *r=&g->projectiles;
    if(g->coop_prion_controls>g->coop_projectile_controls || g->coop_projectile_controls>1 || (!controls && g->coop_projectile_controls) ||
       (g->coop_prion_controls && !ssa_coop_prion_policy_valid(g)) ||
       g->custom.count>SSA_CUSTOM_ACTORS || g->custom.first_slot>100 || g->custom.count>100-g->custom.first_slot ||
       r->combat!=&g->combat || r->math!=&g->math || r->updating || r->creator.updating ||
       r->bounce.updating || r->bounce.ray.updating || g->combat.explosion.updating ||
       r->bounce.ray.walls.map!=&g->map || r->bounce.ray.walls.updating ||
       r->bounce.ray.traversal.updating || !r->bounce.ray.traversal.intercepts ||
       r->bounce.ray.traversal.capacity<g->map.line_count || !r->bounce.ray.walls.visited ||
       r->bounce.ray.walls.capacity<g->map.line_count ||
       g->combat.score!=&g->score || g->damage.arena_mode || g->spawn.failed ||
       r->unlimited_player_range!=1 || r->ballistic_player_rockets!=1 || r->ceiling_impacts!=1 ||
       r->ballistic_player_cannon!=1 || r->rolling_cannonballs!=1 ||
       r->time_strike_gba_clock!=1 || r->time_strike_impact_sound!=0x1e ||
       r->particle_rules!=&g->particle_rules || !r->particle_sound || r->particle_context!=g)return 0;
    SsaEntityPool pool=g->spawn.pool;unsigned allocated;
    if(ssa_entity_pool_allocate(&pool,&allocated)<0)return 0;
    for(unsigned i=0;i<SSA_CUSTOM_ACTORS;++i)
        if(g->coop_actor_retired[i]>1 || (g->coop_actor_retired[i] &&
           (!g->coop_projectile_controls || i>=g->custom.count || !g->custom.activated[i])))return 0;
    for(unsigned i=0;i<g->player_count;++i){
        const SsaWeaponRuntime *w=ssa_native_player_weapon_const(g,i);
        if(w->projectiles!=r || r->hit_counts[i]!=w->hits || w->credited_kills!=&g->frags[i] ||
           r->credited_kills[i]!=w->credited_kills)return 0;
    }
    for(unsigned slot=0;slot<100;++slot){
        const SsaScriptActor *a=&g->spawn.actors[slot];const SsaProjectile *p=&r->projectiles[slot];
        unsigned authored=!g->coop_original && slot>=g->custom.first_slot && slot<g->custom.first_slot+g->custom.count;
        unsigned enemy=g->combat.coop_enemy_sources[slot];
        unsigned prion=a->entity.type==0x69,overlay=a->entity.type==0xe2;
        unsigned strike=a->entity.type==0xe3,caster=g->combat.coop_strike_casters[slot];
        if(r->active[slot]>1 || (!r->active[slot] && enemy) || enemy>100 || ((!r->active[slot] || !strike) && caster))return 0;
        if(!r->active[slot]){
            if(authored && g->coop_actor_retired[slot-g->custom.first_slot] && g->spawn.pool.occupied[slot])return 0;
            if(!g->coop_original && a->owned && slot>=g->spawn.reserved && !authored)return 0;
            continue;
        }
        if(!g->coop_projectile_controls || !a->owned || !g->spawn.pool.occupied[slot] ||
           (!g->coop_original && (authored?!g->coop_actor_retired[slot-g->custom.first_slot]:slot<g->spawn.reserved)) ||
           g->entities.enemies[slot] || g->game.owned_cd[slot].active || g->enemies.active[slot] ||
           p->updating || p->entity!=&a->entity || a->entity.owner!=&g->world ||
           a->activation.entity!=&a->entity || a->activation.updating || a->activation.state>(a->entity.type==0x6a?2:1) ||
           (enemy?(a->entity.type!=0x66 && a->entity.type!=0x67 && a->entity.type!=0x6a && a->entity.type!=0x6b):((prion || overlay)?!g->coop_prion_controls:(a->entity.type!=0x65 && a->entity.type!=0x67 && !strike))) || a->script.type!=a->entity.type || a->script.trigger || r->effects[slot].type!=a->entity.type ||
           a->entity.player_index!=p->owner || p->weapon!=((enemy || prion || overlay)?0:strike?9:a->entity.type==0x65?6:10) || p->parameter34 || a->parameter34 || a->parameter36 ||
           a->entity.sector<0 || (unsigned)a->entity.sector>=g->map.sector_count ||
           p->state!=a->activation.state || p->timer!=a->activation.timer ||
           a->activation.health<0 || a->activation.health>(a->entity.type==0x67?160:0) ||
           (a->entity.body.flags&(0x10|0x400|0x4000)))return 0;
        if(enemy){
            unsigned source=enemy-1;
            if(!g->coop_original && (source<g->custom.first_slot || source>=g->custom.first_slot+g->custom.count))return 0;
            unsigned index=source-g->custom.first_slot;
            if(!g->coop_original && (g->custom.actors[index].type>=64 || !g->custom.activated[index]))return 0;
            unsigned type=g->coop_original?g->combat.coop_enemy_types[slot]:g->definitions.thing[g->custom.actors[index].type].type;
            if((!ssa_coop_enemy_ranged(type) && type!=0xd7 && type!=0xd8) ||
               a->entity.type!=(type>=0xd7?0x6a:type==0xd6?0x67:type==0xd2?0x6b:0x66) ||
               p->owner || p->source!=&g->spawn.actors[source].entity ||
               r->time_strike_phase[slot] || r->time_strike_tick_phase[slot])return 0;
            if(type>=0xd7 && (g->combat.boss_projectile_immunity!=1 ||
               (p->state==2?(p->animation!=(type==0xd7?0x83:0x85) || !(a->entity.body.flags&0x20)):
                              p->state!=type-0xd7)))return 0;
        }else if(strike){
            unsigned target=0;
            for(unsigned i=0;i<ssa_coop_actor_count(g);++i)
                if(p->source==&g->spawn.actors[ssa_coop_actor_slot(g,i)].entity)target=1;
            if(!target || p->owner || !caster || caster>g->player_count || p->animation<0x60 || p->animation>0x62 || p->animation_period!=5 ||
               r->time_strike_phase[slot]>=(uint64_t)SSA_TIME_STRIKE_GBA_REFRESHES*280896*60 ||
               r->time_strike_tick_phase[slot]>=SSA_TIME_STRIKE_GBA_INTERVALS)return 0;
        }else if(overlay){
            const SsaScriptActor *target=NULL;
            for(unsigned i=0;i<ssa_coop_actor_count(g);++i){const SsaScriptActor *candidate=&g->spawn.actors[ssa_coop_actor_slot(g,i)];
                if(p->source==&candidate->entity && !ssa_coop_actor_retired(g,i))target=candidate;
            }
            if(!target || !target->owned || !(target->entity.body.flags&0x400) ||
               !ssa_coop_enemy_type(target->entity.type) ||
               p->owner || p->state || p->timer || p->animation!=0x5b || (p->animation_period!=5 && !(p->animation_period==255 && p->animation_done==254)) ||
               r->time_strike_phase[slot] || r->time_strike_tick_phase[slot])return 0;
        }else if(!p->owner || p->owner>g->player_count || p->source!=&g->players[p->owner-1].entity ||
                 r->time_strike_phase[slot] || r->time_strike_tick_phase[slot])return 0;
        SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
        if(ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)<0)return 0;
    }
    return 1;
}
static int damage_event(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,enum SsaCombatDamageEvent e,uint32_t a,uint32_t b){
    (void)v;(void)r;(void)t;(void)e;(void)a;(void)b;return -1;
}
static int particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)r;if(id!=4 && id!=7 && id!=13 && id!=14 && id!=15)return -1;
    ssa_coop_effect_particle(v,id,x,y,z);return 0;
}
static int landing_sound(void *v,const SsaProjectileRuntime *r,const SsaProjectile *p,unsigned song){
    (void)r;const SsaBody *b=&p->entity->body;ssa_coop_effect_sound(v,song,b->x,b->y,b->z);return 0;
}
int ssa_coop_projectile_step(SsaNativeGame *g,unsigned slot){
    const SsaCombatRuntimeOps combat={damage_event,NULL};
    const SsaProjectileRuntimeOps ops={&combat,particle,g};
    SsaCombatDamage saved=g->damage;
    const SsaParticleRules *rules=g->projectiles.particle_rules;
    unsigned landing=g->projectiles.time_strike_impact_sound;
    int (*saved_sound)(void *,const SsaProjectileRuntime *,const SsaProjectile *,unsigned)=g->projectiles.particle_sound;
    void *saved_context=g->projectiles.particle_context;
    const SsaProjectile *p=&g->projectiles.projectiles[slot];
    /* Cannon penetration precedes explosion credit. Supply the original
     * runtime's incoming owner/hit-counter projection for this projectile. */
    if(p->entity->type==0x67 && p->owner){g->damage.credit_player=p->owner;
        g->damage.shot_hit_count=&g->projectiles.hit_counts[p->owner-1][9];
        g->damage.credited_kills=g->projectiles.credited_kills[p->owner-1];}
    if(g->combat.coop_enemy_sources[slot]){g->damage.credit_player=0;
        g->damage.shot_hit_count=NULL;g->damage.credited_kills=NULL;}
    /* Detached presentation capture: no native96 gameplay-pool allocation.
     * Flight, collision and explosion still use the original runtime. */
    g->projectiles.particle_rules=NULL;
    g->projectiles.particle_sound=landing_sound;g->projectiles.particle_context=g;
    int result=ssa_projectile_runtime_step(&g->projectiles,slot,1,&ops);
    g->projectiles.particle_rules=rules;
    g->projectiles.time_strike_impact_sound=landing;
    g->projectiles.particle_sound=saved_sound;g->projectiles.particle_context=saved_context;
    memcpy(saved.enemy_hits,g->damage.enemy_hits,sizeof saved.enemy_hits);
    memcpy(saved.enemy_kills,g->damage.enemy_kills,sizeof saved.enemy_kills);
    g->damage=saved;return result;
}
int ssa_coop_projectiles_animate(SsaNativeGame *g){
    for(unsigned slot=0;slot<100;++slot)if(g->projectiles.active[slot]){
        SsaScriptActor *a=&g->spawn.actors[slot];
        SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
        if(ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)<0)return -1;
        a->animation_display_frame=state.frame;a->animation_frame=state.index;
        a->animation_counter=state.elapsed;a->animation_ticks=state.period;a->animation_flags=state.done;
    }return 0;
}
