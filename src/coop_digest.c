#include "native_player_access.h"
#include "coop_digest_internal.h"
#include "coop_internal.h"

/* IDs retain stable storage identity after actor retirement/reuse. No pointer
 * subtraction, ordering or dereference is used to recognize foreign references. */
static uint32_t entity_id(CoopDigestWriter *w,const SsaNativeGame *g,const SsaEntity *e){
    if(!e)return 0;
    for(unsigned i=0;i<g->player_count;++i)if(e==&g->players[i].entity)return i+1;
    for(unsigned i=0;i<100;++i)if(e==&g->spawn.actors[i].entity)return 17+i;
    for(unsigned i=0;i<g->static_prop_count;++i)if(e==&g->static_props[i].entity)return 117+i;
    w->failed=1;return 0;
}
#define H(x) cd_word(w,(uint32_t)(x))
#define R(x) H(entity_id(w,g,(x)))
static void entity(CoopDigestWriter *w,const SsaNativeGame *g,const SsaEntity *e){
    const SsaBody *b=&e->body;
    H(b->x);H(b->y);H(b->z);H(b->velocity_x);H(b->velocity_y);H(b->velocity_z);H(b->height);
    H(b->flags);H(b->floor);H(b->ceiling);H(b->hover_offset);H(b->step_adjust);
    if(ssa_balance_blast(g->damage.alternate_balance)){H(e->blast_x);H(e->blast_y);}
    H(e->radius);H(e->type);H(e->player_index);H(e->leaf);H(e->sector);
    cd_u64(w,e->cell==SIZE_MAX?UINT64_MAX:(uint64_t)e->cell);H(e->owner!=NULL);if(e->owner && e->owner!=&g->world)w->failed=1;
    R(e->block_next);R(e->block_previous);R(e->sector_next);R(e->sector_previous);
}
static void navigation(CoopDigestWriter *w,const SsaNativeGame *g,const SsaEnemyNavigation *n,const SsaEnemyCrowd *c){
    if(n->updating || c->updating)w->failed=1;
    R(n->entity);R(n->target);H(n->speed);H(n->phase);H(n->distance);H(n->heading);H(n->waypoint_x);H(n->waypoint_y);
    H(n->target_timer);H(n->desired_facing);H(n->move_result);H(n->navigation_flags);
    R(c->blocker);R(c->contact);H(c->side);H(c->axis);
}
static void rules(CoopDigestWriter *w,const SsaNativeGame *g){
    H(g->player_count);H(g->level);H(g->coop_player_lifecycle);H(g->coop_weapon_controls);H(g->coop_weapon_attacks);
    H(g->coop_prion_controls);H(g->coop_projectile_controls);H(g->frame_game.counter);H(g->frame_game.flags);
    H(g->lava_ticks);H(g->score);H(g->combat.coop_friendly_fire);H(g->combat.boss_projectile_immunity);H(g->combat.prion_balance);
    H(g->damage.difficulty);H(g->damage.god_mode);H(g->enemies.crowd_slide);H(g->enemies.converted_combat);
    if(g->damage.alternate_balance){H(g->damage.alternate_balance==1?0x42414c31:0x42414c32);H(g->damage.alternate_balance);}
    if(ssa_balance_classic(g->damage.alternate_balance)){H(g->damage.balance_difficulty);for(unsigned i=0;i<g->player_count;++i)H(g->balance_regen[i]);}
    H(g->enemies.game.prion_targets);H(g->enemies.game.contact_player_knockback);
    H(g->entities.fast_converted);H(g->entities.nearest_converted);H(g->entities.dispatch.active_tail);
    H(g->projectiles.unlimited_player_range);H(g->projectiles.ballistic_player_rockets);H(g->projectiles.ballistic_player_prion);
    H(g->projectiles.ballistic_player_cannon);H(g->projectiles.rolling_cannonballs);H(g->projectiles.ceiling_impacts);H(g->projectiles.time_strike_gba_clock);
    H(g->pickup.pc_pickups);H(g->pickup.collect_owned_weapons);H(g->pickup.repeat_weapon);
    for(unsigned i=0;i<12;++i){H(g->damage.enemy_hits[i]);H(g->damage.enemy_kills[i]);H(g->spawn.game.spawned[i]);}
    for(unsigned i=0;i<10;++i)H(g->weapon_game.shots[i]);
    R(g->spawn.game.boss);H(g->spawn.game.boss_phase);
    if(g->coop_rules_set){H(g->coop_rules_set);H(g->coop_rules);}
    if(g->coop_original){H(g->coop_original);H(g->coop_original_exit);}
    if(g->coop_original_rescue){H(0x52534331);H(g->slave_rescue_routes);H(g->slave_rescue_pending);H(g->slave_rescue_actor);}
}
static void players(CoopDigestWriter *w,const SsaNativeGame *g){
    for(unsigned i=0;i<g->player_count;++i){const SsaPlayerSpawn *p=&g->players[i];
        const SsaPlayerRuntime *r=ssa_native_player_runtime_const(g,i);
        const SsaPlayerGameplay *gp=ssa_native_player_gameplay_const(g,i);
        const SsaWeaponRuntime *v=ssa_native_player_weapon_const(g,i);
        const SsaActorAnimation *a=ssa_native_player_animation_const(g,i);
        if(r->updating || gp->updating || gp->lifecycle.updating || v->updating || v->controller.updating ||
           r->player!=p || gp->runtime!=r || v->player!=gp || r->world!=&g->world || g->combat.players[i]!=r)w->failed=1;
        H(i);entity(w,g,&p->entity);H(p->active);H(p->entity_health);H(p->animation);H(p->animation_ticks);
        cd_inventory(w,&p->inventory);
        const SsaMovement *m=&p->motion.movement;
        H(m->keys);H(m->weapon_flags);H(m->turn_velocity);H(m->forward_velocity);H(m->strafe_velocity);H(m->impulse);
        H(m->velocity_x);H(m->velocity_y);H(m->heading);H(m->move_heading);H(m->flags);H(m->modifier_ticks);H(m->impulse_heading);
        H(p->motion.x);H(p->motion.y);H(p->motion.z);H(p->motion.velocity_z);H(p->motion.facing);
        H(p->vertical.eye_offset);H(p->vertical.eye_velocity);H(p->vertical.flags);H(p->vertical.lowered);
        H(r->frame.timer);H(r->frame.animation_state);H(r->jump.launch_velocity);H(r->jump.was_down);H(r->contact_impulse);
        H(r->pitch);H(r->free_aim);H(gp->lifecycle.death_ticks);H(gp->weapon.flags);H(gp->weapon.current);H(gp->weapon.requested);
        H(gp->weapon.keys);H(gp->weapon_action);H(gp->immediate_use);H(g->coop_teleport_cooldowns[i]);H(g->death_facing[i]);
        H(a->animation);H(a->frame);H(a->index);H(a->elapsed);H(a->period);H(a->done);
        for(unsigned j=0;j<10;++j){H(v->controller.cooldown[j]);H(v->hits[j]);}
        H(v->object.type);H(v->object.y);H(v->object.animation);H(v->object.frame_index);H(v->object.period);H(v->object.elapsed);H(v->object.done);
        H(v->unlimited_ranged);H(v->automatic_period);H(v->automatic_remaining);H(v->automatic_elapsed);H(v->automatic_weapon);
        H(v->automatic_gba_clock);H(v->double_minigun);H(v->clocked_chainsaw);H(v->double_chainsaw);H(v->chainsaw_range);
        H(v->automatic_damage_phase);cd_u64(w,v->automatic_phase);H(v->buffer_fire);H(v->fire_pending_weapon);
        H(v->finish_fire_before_switch);H(v->switch_wait);H(v->pc_weapon_order);H(v->time_strike_requires_target);H(v->time_strike_empty_pending);
        H(v->fire_inhibited);H(v->discard_fire);H(v->double_colt);H(v->switch_blocked);H(v->colt_pair);H(v->colt_pair_pending);
        H(v->alternate_shotgun);H(v->shotgun_animating);H(v->shotgun_elapsed);
        if(g->coop_rules_set && (g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS)){
            const SsaAlternateWeapons *alt=ssa_native_player_alternates_const(g,i);
            H(alt->enabled);H(alt->dual_colts);H(alt->variant);H(alt->requested_variant);H(alt->previous_variant);
            H(alt->equip_dual);H(alt->weapon);H(alt->firing_left);H(alt->next_left);H(alt->left_y);
            cd_u64(w,alt->clock);cd_u64(w,alt->next_shot);cd_u64(w,alt->reload_end);
            H(alt->rounds[0]);H(alt->rounds[1]);H(alt->reload_phase);H(alt->reload_dual);H(alt->shot_serial);H(alt->shotgun_inserting);
            for(unsigned hand=0;hand<2;++hand){const SsaWeaponObject *object=&alt->hands[hand];
                H(object->type);H(object->y);H(object->animation);H(object->frame);H(object->frame_index);H(object->period);H(object->elapsed);H(object->done);}
        }
    }
}
static void actors(CoopDigestWriter *w,const SsaNativeGame *g){
    const SsaEntityPool *p=&g->spawn.pool;H(p->active_count);H(g->spawn.reserved);H(g->combat.reserved_count);
    unsigned used[100]={0};
    for(unsigned i=0;i<100;++i){unsigned slot=i<p->active_count?p->active_slots[i]:p->free_slots[i];
        if(slot>=100 || used[slot]++){w->failed=1;return;}H(slot);
        if(i<p->active_count && (!p->occupied[slot] || p->positions[slot]!=i)){w->failed=1;return;}
        if(i>=p->active_count && p->occupied[slot]){w->failed=1;return;}
    }
    for(unsigned i=0;i<g->combat.reserved_count;++i)R(g->combat.reserved[i]);
    for(unsigned i=0;i<100;++i){const SsaScriptActor *a=&g->spawn.actors[i];const SsaEnemyCdRuntime *cd=&g->game.owned_cd[i];
        H(i);H(a->owned);H(p->occupied[i]);entity(w,g,&a->entity);
        if(a->activation.updating || (a->owned && a->activation.entity!=&a->entity))w->failed=1;
        H(a->script.x);H(a->script.y);H(a->script.z);H(a->script.type);H(a->script.flags);H(a->script.trigger);
        H(a->script.timer);H(a->script.floor);H(a->script.variant);H(a->script.facing);
        H(a->activation.health);H(a->activation.timer);H(a->activation.saved_facing);H(a->activation.state);H(a->activation.facing);H(a->activation.boss_ticks);
        H(a->animation);H(a->animation_ticks);H(a->animation_frame);H(a->animation_counter);H(a->animation_flags);
        H(a->animation_display_frame);H(a->group_released);H(a->parameter34);H(a->parameter36);
        H(g->combat.coop_enemy_sources[i]);H(g->combat.coop_strike_casters[i]);H(g->projectiles.active[i]);
        if(g->coop_original)H(g->combat.coop_enemy_types[i]);
        if(g->projectiles.active[i]){const SsaProjectile *v=&g->projectiles.projectiles[i];if(v->updating || v->entity!=&a->entity)w->failed=1;
            R(v->source);H(v->speed);H(v->owner);H(v->weapon);cd_u64(w,g->projectiles.time_strike_phase[i]);H(g->projectiles.time_strike_tick_phase[i]);}
        H(cd->active);if(cd->active){if(cd->updating || cd->controller.updating)w->failed=1;
            H(cd->slot);H(cd->crowd_slide);H(cd->converted_combat);navigation(w,g,&cd->navigation,&cd->crowd);
            H(cd->controller.drain_period);H(cd->controller.drain_countdown);H(cd->controller.animation_done);H(cd->controller.destroy_requested);}
        H(g->enemies.active[i]);if(g->enemies.active[i]){const SsaEnemyControl *v=&g->enemies.controllers[i];if(v->updating)w->failed=1;
            navigation(w,g,&g->enemies.navigation[i],&g->enemies.crowd[i]);H(v->drain_period);H(v->drain_countdown);
            H(v->animation_done);H(v->destroy_requested);H(v->bob_direction);H(g->enemies.bosses[i].animation_index);H(g->enemies.bosses[i].summon_cycles);
            if(ssa_balance_boss_prion_active(g->damage.alternate_balance))H(g->enemies.bosses[i].prion_wait);}
    }
}
static void world(CoopDigestWriter *w,const SsaNativeGame *g){
    const SsaWorld *v=&g->world;const SsaMapAssets *m=&g->map;uint8_t digest[32];
    cd_u64(w,m->size);ssa_preview_sha256(m->data,m->size,digest);cd_bytes(w,digest,32);
    H(m->masked_portals);H(m->sector_tree);H(m->wide_coordinates);H(m->sector_count);H(m->line_count);H(m->leaf_count);
    H(v->origin_x);H(v->origin_y);H(v->width);H(v->height);cd_u64(w,v->entity_count);
    for(size_t i=0;i<(size_t)v->width*v->height;++i)R(v->cells[i]);
    for(unsigned i=0;i<m->sector_count;++i)R(v->sectors[i]);
    H(g->static_prop_count);for(unsigned i=0;i<g->static_prop_count;++i)entity(w,g,&g->static_props[i].entity);
    H(g->plan.player_count);for(size_t i=0;i<g->plan.player_count;++i){const SsaSpawnMarker *p=&g->plan.player_starts[i];H(p->x);H(p->y);H(p->z);H(p->heading);}
}
static void controls(CoopDigestWriter *w,const SsaNativeGame *g){
    const SsaCustomLevel *c=&g->custom;H(c->count);H(c->first_slot);H(c->ticks);H(c->architecture);H(c->exit_ankh);H(c->ankh_collected);
    for(unsigned i=0;i<g->map.sector_count;++i)H(c->surfaces[i]);
    for(unsigned i=0;i<c->count;++i){H(c->activated[i]);H(0);/* Reserved SSACDG01 slot. */H(c->armed_at[i]);H(c->defeated[i]);H(g->coop_actor_retired[i]);}
    H(c->mover_count);H(c->controlled_movers);H(c->unlocked_movers);H(c->switch_count);H(c->switches_on);
    H(c->teleport_count);H(c->event_count);cd_u64(w,c->events_fired);for(unsigned i=0;i<c->event_count;++i)H(c->event_armed[i]);
    H(c->boss_actor);cd_u64(w,c->boss_members[0]);cd_u64(w,c->boss_members[1]);H(c->boss_armed);
    for(unsigned i=0;i<c->mover_count;++i){H(c->mover_wait[i]);cd_bytes(w,g->level_runtime.movers.records[i],20);}
    H(g->level_runtime.movers.hazard_count);for(unsigned i=0;i<g->level_runtime.movers.hazard_count;++i)H(g->level_runtime.movers.hazard_sectors[i]);
    for(unsigned i=0;i<c->switch_count;++i){const SsaSwitchEntry *v=&g->level_runtime.switches.entries[i];H(v->line);H(v->off_texture);H(v->on_texture);H(v->flags);H(v->type);H(v->trigger);}
    for(unsigned i=0;i<256;++i){H(g->level_runtime.script.alive[i]);H(g->level_runtime.script.visited[i]);}
    H(g->pickup.game.collected);
    if(g->coop_original){const SsaLevelScript *s=&g->level_runtime.script;
        H(g->coop_original_pending_count);for(unsigned i=0;i<g->coop_original_pending_count;++i)H(g->coop_original_pending[i]);
        H(s->count);H(s->alive_before);H(s->game_state);H(s->exit_toggle);
        for(unsigned i=0;i<5;++i){H(s->pc[i]);for(unsigned j=0;j<5;++j)H(s->state[i][j]);}
        H(g->level_runtime.movers.count);
        for(unsigned i=0;i<g->level_runtime.movers.count;++i)cd_bytes(w,g->level_runtime.movers.records[i],20);
        H(g->level_runtime.switches.count);
        for(unsigned i=0;i<g->level_runtime.switches.count;++i){const SsaSwitchEntry *v=&g->level_runtime.switches.entries[i];
            H(v->line);H(v->off_texture);H(v->on_texture);H(v->flags);H(v->type);H(v->trigger);}
    }
}
#undef R
#undef H
int ssa_coop_native_digest(const SsaNativeGame *g,SsaCoopDigest *out){
    if(!g || !out || !g->loaded || !g->coop_entry || g->arena_mode || (!g->room_preview && !g->coop_original) || g->error_line || g->finished ||
       g->player_count<1 || g->player_count>16 || g->local_player>=g->player_count || (g->frame_game.flags&1) ||
       g->game.updating || g->frame.updating || g->world.query_active || g->spawn.updating || g->spawn.failed ||
       g->combat.updating || g->combat.explosion.updating || g->damage.updating || g->projectiles.updating ||
       g->enemies.updating || g->entities.updating || g->entities.dispatch.updating || g->level_runtime.updating || g->level_runtime.script.updating ||
       g->level_runtime.movers.updating || g->level_runtime.switches.updating || g->pickup.updating ||
       g->spawn.pool.active_count>100 || g->combat.reserved_count>100 || g->static_prop_count>SSA_ACTOR_STATIC_LIMIT ||
       (!g->custom.enabled && !g->coop_original) || g->custom.count>64 || g->custom.first_slot>100-g->custom.count ||
       g->custom.mover_count>25 || (!g->coop_original && g->custom.mover_count!=g->level_runtime.movers.count) ||
       g->custom.switch_count>16 || (!g->coop_original && g->custom.switch_count!=g->level_runtime.switches.count) ||
       (g->custom.switch_count && !g->level_runtime.switches.entries) || g->custom.teleport_count>16 || g->custom.event_count>64 ||
       (!g->coop_original && g->level_runtime.script.count) || g->level_runtime.movers.hazard_count>8 ||
       !g->map.data || !g->map.size || g->map.size>16u*1024u*1024u || g->map.sector_count>2048 ||
       !g->world.cells || !g->world.sectors || !g->world.width || !g->world.height ||
       g->world.width>1048576u/g->world.height || g->plan.player_count!=g->player_count || !g->plan.player_starts)return -1;
    if(g->coop_original && !ssa_coop_original_valid(g))return -1;
    if(g->map.blockmap>g->map.size || g->map.size-g->map.blockmap<8)return -1;
    const uint8_t *grid=g->map.data+g->map.blockmap;
    if(g->world.width!=((unsigned)grid[4]|(unsigned)grid[5]<<8) ||
       g->world.height!=((unsigned)grid[6]|(unsigned)grid[7]<<8) ||
       (size_t)g->world.width*g->world.height>(g->map.size-g->map.blockmap-8)/2)return -1;
    CoopDigestWriter writer={0};SsaCoopDigest result={0};
    void (*const sections[])(CoopDigestWriter *,const SsaNativeGame *)={rules,players,actors,world,controls};
    for(unsigned i=0;i<5 && !writer.failed;++i){cd_begin(&writer,i);sections[i](&writer,g);cd_end(&writer,result.sections[i]);}
    free(writer.data);if(writer.failed)return -1;*out=result;return 1;
}
