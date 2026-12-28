#include "native_player_access.h"
#include "coop_internal.h"
#include "ssa/entity_timer.h"

int ssa_coop_pickups_valid(const SsaNativeGame *g,unsigned controls){
    const SsaCustomLevel *c=&g->custom;const SsaPickupRuntime *p=&g->pickup;
    unsigned ankhs=0,collected=0;
    if(c->exit_ankh>1 || c->ankh_collected>1 || c->count>SSA_CUSTOM_ACTORS || (!controls && c->count) || c->first_slot>100 || c->count>100-c->first_slot ||
       c->first_slot+c->count>g->plan.object_count || !p->loaded || p->failed || p->updating ||
       p->combat!=&g->combat || p->game.rules!=&g->inventory_rules || p->pc_pickups!=1 ||
       p->collect_owned_weapons>1 || p->repeat_weapon>10 || !p->ops.event ||
       g->combat.spawn!=&g->spawn || g->combat.damage!=&g->damage || g->combat.player_count!=g->player_count ||
       g->damage.player_count!=g->player_count || g->damage.local_player!=g->local_player ||
       g->spawn.world!=&g->world || g->spawn.level!=&g->level_runtime || g->spawn.reserved>100 ||
       g->combat.reserved_count!=g->spawn.reserved || g->spawn.pool.active_count>100 ||
       g->spawn.pool.active_count+g->spawn.scenery_count!=g->world.entity_count ||
       g->combat.updating || g->damage.updating || g->spawn.updating || g->combat.arena_authority || g->combat.coop_campaign!=1 || g->combat.coop_friendly_fire>1 ||
       g->world.execute_special!=ssa_pickup_runtime_execute_coop || g->world.execute_context!=p)return 0;
    for(unsigned i=0;i<g->player_count;++i)
        if(g->combat.players[i]!=(ssa_native_player_runtime_const(g,i)))return 0;
    if(g->coop_original)return controls && ssa_coop_original_actors_valid(g);
    if(!ssa_coop_boss_valid(g))return 0;
    for(unsigned i=0;i<c->count;++i){unsigned slot=c->first_slot+i;const SsaCustomActor *v=&c->actors[i];
        const SsaScriptActor *a=&g->spawn.actors[slot];
        if(v->type>=64 || v->kills>64 || (v->sector!=65535 && v->sector>=g->map.sector_count) ||
           c->actor_event[i]>c->event_count || c->actor_switch[i]>c->switch_count || c->activated[i]>1 || c->defeated[i]>1)return 0;
        const SsaSpawnDefinition *d=&g->definitions.thing[v->type];
        if(v->type==48){++ankhs;if(c->activated[i] && (ssa_coop_actor_retired(g,i) || !a->owned))collected=1;}
        if(c->defeated[i] && (!c->activated[i] || d->type<0xcd || d->type>0xd8 ||
           (!ssa_coop_actor_retired(g,i) && a->owned && (!a->activation.state || a->activation.health>0))))return 0;
        if(ssa_coop_actor_retired(g,i)){
            if(!c->activated[i] || (a->owned && !g->projectiles.active[slot]))return 0;
            if(ssa_coop_enemy_type(d->type)){if(!c->defeated[i])return 0;}
            else if(v->reserved || d->type!=0xe1 || d->animation<0x20 || d->animation==0x24 ||
                    (d->animation>0x3d && !(v->type==48 && d->animation==0x3f)))return 0;
            continue;
        }
        if(d->type==0xcd){if(!ssa_coop_cd_valid(g,slot))return 0;continue;}
        if(d->type>=0xce && d->type<=0xd8){if(!ssa_coop_melee_valid(g,slot))return 0;continue;}
        if(v->reserved)return 0;
        if(d->type!=0xe1 || d->animation<0x20 || d->animation==0x24 || (d->animation>0x3d && !(v->type==48 && d->animation==0x3f)))return 0;
        if(!a->owned){if(!c->activated[i] || g->spawn.pool.occupied[slot])return 0;continue;}
        if(!g->spawn.pool.occupied[slot] || a->entity.owner!=&g->world || a->activation.updating || a->script.trigger ||
           a->script.type!=0xe1 || a->animation!=d->animation || a->entity.type!=(c->activated[i]?0xe1:0))return 0;
        SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
        if(ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)<0)return 0;
    }
    return (!c->exit_ankh || ankhs==1) && (!c->ankh_collected || collected);
}
int ssa_coop_pickups_tick(SsaNativeGame *g,unsigned animation){
    for(unsigned i=0;i<ssa_coop_actor_count(g);++i){SsaScriptActor *a=&g->spawn.actors[ssa_coop_actor_slot(g,i)];
        if(!a->owned || ssa_coop_actor_retired(g,i))continue;
        if(animation){SsaActorAnimation state={a->animation,a->animation_display_frame,a->animation_frame,a->animation_counter,a->animation_ticks,a->animation_flags};
            if(ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)<0)return -1;
            if(g->coop_prion_controls && a->entity.type>=0xcd && a->entity.type<=0xd6 &&
               (a->entity.body.flags&0x400) && !(a->entity.body.flags&0x20) && a->activation.health>0 &&
               ssa_actor_animation_step(&state,&g->actor_animations,a->entity.body.flags,1)<0)return -1;
            a->animation_display_frame=state.frame;a->animation_frame=state.index;
            a->animation_counter=state.elapsed;a->animation_ticks=state.period;a->animation_flags=state.done;
        }else if(a->entity.type==0xe1){
            if(ssa_entity_timer_step(&a->entity.body.flags,&a->activation.timer,1)<0)return -1;
            a->script.flags=a->entity.body.flags;a->script.timer=a->activation.timer;
        }
    }return 0;
}
