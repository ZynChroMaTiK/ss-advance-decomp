#include "native_player_access.h"
#include "ssa/native_game.h"
static void word(uint32_t *h,uint32_t n){unsigned i;for(i=0;i<4;++i){*h^=(n>>(i*8))&255;*h*=16777619u;}}
/* Pointer identity is meaningful, but addresses differ between processes.
 * Give stable player/actor storage explicit IDs, including released slots
 * still referenced by an original delayed effect. Never hash host pointers. */
static uint32_t entity_id(const SsaNativeGame *g,const SsaEntity *e){unsigned i;
    if(!e)return 0;
    for(i=0;i<g->player_count;++i)if(e==&g->players[i].entity)return i+1;
    for(i=0;i<100;++i)if(e==&g->spawn.actors[i].entity)return SSA_MAX_PLAYERS+i+1;
    return UINT32_MAX;
}
uint32_t ssa_native_game_arena_checksum(const SsaNativeGame *g){uint32_t h=2166136261u;unsigned i,j;
    if(!g || !g->loaded || g->game.updating)return 0;
#define H(n) word(&h,(uint32_t)(n))
    H(g->level);H(g->player_count);H(g->arena_rules);H(g->frame_game.counter);H(g->damage.winner);H(g->spawn.pool.active_count);
    H(g->pickup_respawn.state.elapsed);H(g->pickup_respawn.state.sequence);H(g->pickup_respawn.state.marker);
    /* Only the live free suffix determines subsequent allocations. Stale
     * entries in the rest of the free/active arrays are deliberately omitted. */
    for(i=g->spawn.pool.active_count;i<100;++i)H(g->spawn.pool.free_slots[i]);
    for(i=0;i<g->player_count;++i){const SsaPlayerSpawn *p=&g->players[i];const SsaWeaponRuntime *w=g->game.weapons[i];
        const SsaPlayerRuntime *pr=ssa_native_player_runtime_const(g,i);
        const SsaAlternateWeapons *a=ssa_native_player_alternates_const(g,i);
        H(pr->pitch);H(pr->free_aim);H(pr->jump.was_down);H(pr->arena_mode);
        H(a->enabled);H(a->dual_colts);H(a->variant);H(a->requested_variant);H(a->equip_dual);
        H(a->weapon);H(a->next_left);H(a->left_y);H(a->clock);H(a->clock>>32);
        H(a->next_shot);H(a->next_shot>>32);H(a->reload_end);H(a->reload_end>>32);
        H(a->rounds[0]);H(a->rounds[1]);H(a->reload_phase);H(a->reload_dual);H(a->shot_serial);
        H(w->colt_pair_pending);H(w->fire_pending_weapon);H(w->shotgun_elapsed);H(w->shotgun_animating);
        H(w->automatic_period);H(w->automatic_remaining);H(w->automatic_elapsed);H(w->automatic_weapon);
        H(w->automatic_phase);H(w->automatic_phase>>32);H(w->automatic_damage_phase);
        H(w->switch_wait);H(w->time_strike_empty_pending);
        for(j=0;j<2;++j){H(a->hands[j].animation);H(a->hands[j].frame_index);H(a->hands[j].elapsed);H(a->hands[j].done);}
        H(p->motion.movement.heading);H(p->motion.movement.flags);H(p->inventory.health);H(p->inventory.stat_c4);H(p->inventory.stat_c6);
        H(p->inventory.weapons);H(p->inventory.pending_count);H(g->frags[i]);H(g->deaths[i]);
        for(j=0;j<10;++j){H(p->inventory.ammo[j]);H(w->controller.cooldown[j]);}
        for(j=0;j<p->inventory.pending_count;++j)H(p->inventory.pending_weapons[j]);
        H(w->player->weapon.current);H(w->player->weapon.requested);H(w->player->weapon.flags);
        H(w->object.animation);H(w->object.frame_index);H(w->object.elapsed);H(w->object.done);H(w->object.y);
        H(g->combat.players[i]->frame.timer);H(w->player->lifecycle.death_ticks);
    }
    for(i=0;i<g->spawn.pool.active_count;++i){unsigned slot=g->spawn.pool.active_slots[i];const SsaScriptActor *a=&g->spawn.actors[slot];
        const SsaEntity *e=a->owned?&a->entity:g->combat.reserved[slot];H(slot);H(a->owned);
        H(e->type);H(e->player_index);H(e->body.flags);H(e->body.x);H(e->body.y);H(e->body.z);
        H(e->body.velocity_x);H(e->body.velocity_y);H(e->body.velocity_z);H(e->body.floor);H(e->body.ceiling);
        if(a->owned){H(a->animation);H(a->animation_frame);H(a->animation_counter);H(a->animation_ticks);H(a->animation_flags);
            H(a->activation.health);H(a->activation.timer);H(a->activation.state);H(a->activation.facing);H(a->parameter34);}
        H(g->projectiles.active[slot]);
        if(g->projectiles.active[slot]){const SsaProjectile *p=&g->projectiles.projectiles[slot];
            /* Health/timer/state/animation live in the actor between ticks.
             * Flight and credit metadata remain in the projectile runtime. */
            H(entity_id(g,p->source));H(p->speed);H(p->owner);H(p->weapon);
            H(g->projectiles.time_strike_phase[slot]);H(g->projectiles.time_strike_phase[slot]>>32);
            H(g->projectiles.time_strike_tick_phase[slot]);
        }
    }
    H(g->level_runtime.movers.count);
    for(i=0;i<g->level_runtime.movers.count;++i)for(j=0;j<20;++j)H(g->level_runtime.movers.records[i][j]);
    H(g->level_runtime.movers.hazard_count);
    for(i=0;i<g->level_runtime.movers.hazard_count;++i)H(g->level_runtime.movers.hazard_sectors[i]);
    /* Movers change sector heights separately from their command records. */
    for(i=0;i<g->map.sector_count;++i)for(j=0;j<4;++j)H(g->map.data[g->map.sectors+i*20+j]);
    H(g->level_runtime.switches.count);
    for(i=0;i<g->level_runtime.switches.count;++i)H(g->level_runtime.switches.entries[i].flags);
    {const SsaLevelScript *s=&g->level_runtime.script;
        H(s->count);H(s->game_state);H(s->exit_toggle);H(s->alive_before);
        for(i=0;i<s->count;++i){H(s->pc[i]);for(j=0;j<5;++j)H(s->state[i][j]);}
        for(i=0;i<256;++i){H(s->alive[i]);H(s->visited[i]);}
    }
#undef H
    return h;
}
