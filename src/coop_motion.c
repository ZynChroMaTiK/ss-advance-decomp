#include "native_player_access.h"
#include "native_ledge_rescue.h"
#include "ssa/coop_preview.h"
#include "coop_internal.h"
#include <string.h>
typedef struct MoveContext {
    SsaNativeGame *game;
    SsaCoopFootsteps footsteps;
    SsaBody before[SSA_MAX_PLAYERS];
    int health[SSA_MAX_PLAYERS];
    unsigned flags[SSA_MAX_PLAYERS],jump[SSA_MAX_PLAYERS];
    unsigned capture;
} MoveContext;


typedef struct SwitchSound {SsaNativeGame *game;unsigned player;} SwitchSound;
static int switch_sound(void *v,unsigned song){SwitchSound *c=v;ssa_coop_player_sound(c->game,c->player,song,0);return 0;}
static int original_line_sound(void *v,unsigned song){
    SwitchSound *c=v;
    if(song==0x67 || song==0x68)return ssa_coop_mover_sound(c->game,song);
    return switch_sound(v,song);
}
static int original_line(void *v,SsaPlayerHazards *target,unsigned kind,uint16_t line){
    (void)target;
    SwitchSound *c=v;SsaSectorMoverOps sound_ops={original_line_sound,c};
    return ssa_level_runtime_line(&c->game->level_runtime,kind,line,&sound_ops);
}
/* Native map interactions/hazards retain their player phase. Weapons run later. */
static int stage(void *v,SsaPlayerRuntime *r,enum SsaPlayerFrameStage s)
{
    SsaNativeGame *g=((MoveContext *)v)->game;SsaPlayerSpawn *p=r->player;
    if(s==SSA_PLAYER_FRAME_DEATH)return g->coop_player_lifecycle?ssa_coop_death_tick(g,p->entity.player_index):0;
    if(s!=SSA_PLAYER_FRAME_HAZARDS)return -1;
    if(g->coop_player_lifecycle && p->inventory.health<=0)return 0;
    if(g->custom.switch_count && (p->motion.movement.keys&UINT32_C(0x10000)) && !(p->motion.movement.flags&8)){
    SsaMapCollision *query=&ssa_native_player_gameplay(g,p->entity.player_index)->interaction;
    /* Original ordered 64-unit interaction sweep and immediate PC Use policy.
     * Each player owns its view gate/scratch; the render observer has no role. */
    if(ssa_player_interaction_query(query,&p->entity,p->motion.facing,&g->math)<0)return -1;
    for(size_t i=0;i<query->special_count;++i){unsigned line=query->special_lines[i];
        const uint8_t *record=g->map.data+g->map.lines+40*line;
        if((record[36]|(unsigned)record[37]<<8)!=2)return -1;
        SwitchSound cue={g,p->entity.player_index};SsaSectorMoverOps sound_ops={switch_sound,&cue};
        if(ssa_level_runtime_line(&g->level_runtime,2,line,&sound_ops)<0)return -1;
    }
    }
    int32_t hazards[8];SsaPlayerHazardGame rules={0};
    for(unsigned i=0;i<g->level_runtime.movers.hazard_count;++i)hazards[i]=(int32_t)g->level_runtime.movers.hazard_sectors[i];
    rules.frame_counter=g->frame_game.counter+1; /* Original frame increments before player updates. */
    rules.hazard_sectors=hazards;rules.hazard_count=g->level_runtime.movers.hazard_count;
    rules.floor_policy=g->custom.architecture?2:1;
    SsaPlayerHazards target={&p->entity,&p->motion.movement,&p->inventory,0,p->motion.facing};
    if(g->coop_original){SwitchSound cue={g,p->entity.player_index};SsaPlayerHazardOps ops={original_line,&cue};
        rules.local_flags=p->motion.movement.flags;rules.level_counter=(uint16_t)g->level;
        return ssa_player_hazards_step_immediate_use(&target,&ssa_native_player_gameplay(g,p->entity.player_index)->interaction,&g->math,&rules,&ops);}
    return ssa_player_hazards_apply(&target,&g->map,&rules);
}
static int sector(void *v,SsaPlayerRuntime *r,int16_t s)
{SsaNativeGame *g=((MoveContext *)v)->game;
 if(s<0 || (unsigned)s>=g->map.sector_count)return -1;
 return g->coop_original && r->player->inventory.health>0?ssa_level_runtime_sector(&g->level_runtime,(unsigned)s):0;}
static int sound(void *v,SsaPlayerRuntime *r,unsigned s)
{
    MoveContext *c=v;unsigned i=r->player->entity.player_index;
    if(!c->capture)return 0;
    if(i>=c->game->player_count || (s!=13 && s!=14) || c->footsteps.song[i])return -1;
    const SsaBody *b=&r->player->entity.body,*before=&c->before[i];
    int64_t dx=(int64_t)b->x-before->x,dy=(int64_t)b->y-before->y;
    /* Same PC grounded, actual-displacement filter as native player_sound. */
    if(!r->player->inventory.health || !(r->player->motion.movement.keys&0x3c0) ||
       b->z!=(int32_t)b->floor*65536 || before->z>(int32_t)before->floor*65536 ||
       (dx> -4096 && dx<4096 && dy> -4096 && dy<4096))return 0;
    c->footsteps.song[i]=s;c->footsteps.x[i]=b->x;c->footsteps.y[i]=b->y;c->footsteps.z[i]=b->z;
    return 0;
}
static int pose(void *v,SsaPlayerRuntime *r,unsigned id,unsigned period)
{return ssa_actor_animation_set(ssa_native_player_animation(((MoveContext *)v)->game,r->player->entity.player_index),(uint16_t)id,(uint16_t)period)==1?0:-1;}

/* Keep lift clearance and original door behavior; do not add crushing lifts. */
static int movers_allowed(const SsaNativeGame *g,unsigned controls){
    if(g->coop_original)return controls && ssa_coop_original_valid(g);
    const SsaCustomLevel *c=&g->custom;uint32_t openers=0;
    if(c->mover_count>SSA_CUSTOM_MOVERS || c->mover_count!=g->level_runtime.movers.count ||
       g->level_runtime.movers.updating || (!controls && c->mover_count))return 0;
    for(unsigned i=0;i<c->event_count;++i)openers|=c->events[i].movers;
    for(unsigned i=0;i<c->switch_count;++i)openers|=c->switches[i].movers;
    if(openers!=c->controlled_movers)return 0;
    for(unsigned i=0;i<c->mover_count;++i){const SsaCustomMover *v=&c->movers[i];
        if(v->sector>=g->map.sector_count || v->kind>1)return 0;
        if(v->kind){const uint8_t *s=g->map.data+g->map.sectors+20*v->sector;
            int ceiling=(int16_t)(s[2]|(unsigned)s[3]<<8);
            if((int)v->upper+100>ceiling)return 0;
        }
    }
    return 1;
}

static int environmental_event(void *v,const SsaCombatDamageTarget *t,enum SsaCombatDamageEvent kind,uint32_t a,uint32_t b)
{(void)b;if(kind!=SSA_COMBAT_DAMAGE_SOUND)return -1;ssa_coop_damage_sound(v,t->entity->player_index,a);return 0;}
static int lava_tick(SsaNativeGame *g){
    if(++g->lava_ticks<30)return 0;
    g->lava_ticks=0;
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];const SsaEntity *e=&p->entity;
        if(p->inventory.health<=0 || (e->body.flags&0x20))continue;
        const uint8_t *s=g->map.data+g->map.sectors+20*e->sector;
        if(g->custom.architecture?g->custom.surfaces[e->sector]!=2:(g->level<6 || s[10]!=35))continue;
        int floor=(int16_t)(s[0]|(unsigned)s[1]<<8);if(e->body.z>floor*65536)continue;
        /* Use the campaign damage branch independently for each player. The
         * original linked/arena branch would route a packet or change scaling.
         * Keep observer presentation, credit, statistics and audio outside it. */
        SsaEntity source={0};SsaCombatDamage damage={0};SsaCombatDamageOps ops={environmental_event,g};
        damage.source=&source;damage.player_count=1;damage.local_player=(uint16_t)i;
        damage.local_flags=p->motion.movement.flags;damage.difficulty=g->damage.difficulty;damage.god_mode=g->damage.god_mode;
        damage.alternate_balance=g->damage.alternate_balance;damage.balance_difficulty=g->damage.balance_difficulty;
        damage.frame_counter=g->frame_game.counter+1;
        SsaCombatDamageTarget target={&p->entity,&p->inventory.health,&ssa_native_player_runtime(g,i)->frame.timer,&p->inventory};
        if(ssa_combat_damage(&damage,&target,10,&ops)<0)return -1;
        p->entity_health=p->inventory.health;
    }
    return 0;
}

#include "coop_original_runtime.inc"
static int move(SsaNativeGame *g,uint32_t expected_tick,
                const SsaCoopMoveCommand *commands,unsigned count,unsigned controls,SsaCoopFootsteps *out)
{
    SsaCoopMoveCommand batch[SSA_MAX_PLAYERS];
    unsigned selections[SSA_MAX_PLAYERS]={0},selection=0,attacks=0,rockets=0,prion=0;
    const SsaEntity *peers[SSA_MAX_PLAYERS];
    MoveContext context={0};context.game=g;context.capture=out!=NULL;
    SsaPlayerRuntimeOps ops={stage,sector,pose,sound,&context};
    unsigned i;
    if(!g || !g->loaded || !g->coop_entry || (!g->room_preview && !g->coop_original) || g->arena_mode ||
       g->error_line || g->finished || g->game.updating || g->frame.updating ||
       g->coop_player_lifecycle>1 || (!controls && g->coop_player_lifecycle) ||
       g->coop_weapon_controls>1 || (!controls && (g->coop_weapon_controls || g->coop_weapon_attacks)) ||
       g->world.query_active || !commands || count<1 || count>SSA_MAX_PLAYERS ||
       count!=g->player_count || g->local_player>=count || expected_tick==UINT32_MAX ||
       (g->coop_weapon_attacks>>count) ||
       expected_tick!=g->frame_game.counter || (!g->custom.enabled && !g->coop_original) ||
       g->custom.switch_count>16 ||
       (!g->coop_original && g->custom.switch_count!=g->level_runtime.switches.count) ||
       g->level_runtime.switches.updating || g->level_runtime.updating ||
       (g->custom.switch_count && (!controls || !g->level_runtime.switches.entries)) ||
       (!controls && (g->custom.teleport_count || g->custom.event_count || g->custom.ticks || g->custom.exit_ankh)) ||
       g->custom.teleport_count>16 || g->custom.event_count>64 || g->custom.ticks==UINT32_MAX ||
       g->level_runtime.movers.hazard_count>8 || (!controls && g->level_runtime.movers.hazard_count) ||
       (!g->coop_original && g->level_runtime.script.count) ||
       g->map.sector_count>sizeof g->custom.surfaces)return -1;
    if(!movers_allowed(g,controls) || !ssa_coop_projectiles_valid(g,controls) || !ssa_coop_pickups_valid(g,controls))return -1;
    for(i=0;i<g->map.sector_count;++i){unsigned floor=g->map.data[g->map.sectors+20*i+10];
        if(g->custom.surfaces[i]>2 || (!g->custom.architecture && g->custom.surfaces[i]) ||
           (!controls && (g->custom.surfaces[i] || (!g->custom.architecture && (floor==255 || (g->level>=6 && floor==35))))))return -1;
    }
    for(i=0;i<g->level_runtime.movers.hazard_count;++i)if(g->level_runtime.movers.hazard_sectors[i]>=g->map.sector_count)return -1;
    memcpy(batch,commands,count*sizeof(*commands));
    /* Check the entire batch and every runtime binding before slot0 moves. */
    for(i=0;i<count;++i){
        SsaPlayerRuntime *r=ssa_native_player_runtime(g,i);SsaPlayerSpawn *p=&g->players[i];
        SsaActorAnimation a=*ssa_native_player_animation(g,i);
        SsaPlayerGameplay *gp=ssa_native_player_gameplay(g,i);
        if(batch[i].weapon>10 || (!controls && batch[i].weapon) ||
           batch[i].fire_held>1 || batch[i].fire_pressed>1 || (!controls && (batch[i].fire_held || batch[i].fire_pressed)) ||
           batch[i].keys&~(controls?UINT32_C(0x103f0):UINT32_C(0x3f0)) || batch[i].yaw_delta< -32768 ||
           batch[i].yaw_delta>32767 || batch[i].jump_down>1 || batch[i].controls_enabled>1 ||
           batch[i].pitch_delta< -32768 || batch[i].pitch_delta>32767 || batch[i].free_aim>1 || batch[i].reload_pressed>1 || batch[i].variant>1 ||
           (!batch[i].free_aim && batch[i].pitch_delta) || (batch[i].variant && batch[i].weapon!=2) ||
           (!controls && (batch[i].pitch_delta || batch[i].free_aim || batch[i].reload_pressed || batch[i].variant)) ||
           r->updating || r->contact_impulse>1 || r->player!=p || r->world!=&g->world || r->tables!=&g->math ||
           !r->slide || r->slide->map!=&g->map || r->view_collision.map!=&g->map ||
           r->frame.entity!=&p->entity || r->frame.movement!=&p->motion.movement ||
           gp->updating || gp->runtime!=r || gp->interaction.map!=&g->map ||
           !gp->interaction.visited || !gp->interaction.special_lines || gp->interaction.line_capacity<g->map.line_count ||
           !p->active || p->entity.owner!=&g->world || p->entity.player_index!=i ||
           p->entity.sector<0 || (unsigned)p->entity.sector>=g->map.sector_count ||
           (g->coop_player_lifecycle?!ssa_coop_lifecycle_valid(g,i):(p->inventory.health<=0 || (p->entity.body.flags&(0x20|0x80)))) ||
           p->motion.x!=p->entity.body.x || p->motion.y!=p->entity.body.y ||
           ssa_actor_animation_step(&a,&g->actor_animations,p->entity.body.flags,1)!=1)return -1;
        peers[i]=&p->entity;
        if(g->coop_player_lifecycle && p->inventory.health<=0)continue;
        if(batch[i].fire_held || batch[i].fire_pressed){
            selection=1;
            if(batch[i].controls_enabled){attacks|=1u<<i;
                if(gp->weapon.current==7 || gp->weapon.requested==7 || batch[i].weapon==7){prion=1;rockets=1;}
                if(gp->weapon.current==6 || gp->weapon.requested==6 || batch[i].weapon==6 ||
                   gp->weapon.current==9 || gp->weapon.requested==9 || batch[i].weapon==9 ||
                   gp->weapon.current==10 || gp->weapon.requested==10 || batch[i].weapon==10)rockets=1;
            }
        }
        if(batch[i].weapon && batch[i].controls_enabled && !(p->motion.movement.flags&8) &&
           (p->inventory.weapons&(1u<<(batch[i].weapon-1))) && p->inventory.ammo[batch[i].weapon-1]){
            selections[i]=batch[i].weapon;selection=1;
        }
    }
    /* Authored ranged controllers need native mutable-pool scheduling from
     * the first active tick, even without any player fire command. */
    if(controls)for(unsigned j=0;j<g->custom.count;++j)
        if(ssa_coop_enemy_ranged(g->definitions.thing[g->custom.actors[j].type].type))rockets=1;
    if(prion && !ssa_coop_prion_policy_valid(g))return -1;
    if(g->coop_player_lifecycle){unsigned living=0;for(i=0;i<count;++i)living+=g->players[i].inventory.health>0;if(!living)return -1;}
    if(controls && !ssa_coop_weapons_valid(g,selection,g->coop_weapon_attacks))return -1;
    if(g->frame_game.flags&1)return 0;
    SsaLedgeBefore ledge;ssa_native_ledge_capture(g,&ledge);
    g->game.updating=1;
    if(selection)ssa_coop_weapons_select(g,selections);
    if(selection && (g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS))for(i=0;i<count;++i)
        if(selections[i])ssa_coop_alternate_select(g,i,selections[i],batch[i].variant);
    g->coop_weapon_attacks|=attacks;
    g->coop_projectile_controls|=rockets;
    g->coop_prion_controls|=prion;
    g->enemies.converted_combat=g->coop_prion_controls;
    ssa_coop_retire_actors(g);
    if(controls && !g->coop_original && ssa_coop_controls_tick(g)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    if(controls && ssa_coop_pickups_tick(g,0)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    /* Native audio snapshots at the entity phase, after shared teleports. */
    if(out || g->coop_player_sounds)for(i=0;i<count;++i){
        context.before[i]=g->players[i].entity.body;context.health[i]=g->players[i].inventory.health;
        context.flags[i]=g->players[i].motion.movement.flags;context.jump[i]=ssa_native_player_runtime(g,i)->jump.was_down;
    }
    for(i=0;i<count;++i){
        SsaPlayerRuntimeInput in={0};
        /* All slots are authoritative, independently of the render observer.
         * Original peer push is ordered; preserve that order, not a new rule. */
        in.motion=(SsaMotionFrame){peers,1,(uint8_t)count,(uint8_t)i,(uint8_t)i};
        in.keys=batch[i].keys;in.yaw_delta=batch[i].yaw_delta;
        in.jump_down=(uint8_t)((g->coop_rules&SSA_ARENA_JUMP)?batch[i].jump_down:0);in.controls_enabled=(uint8_t)batch[i].controls_enabled;
        if(in.controls_enabled)ssa_native_player_runtime(g,i)->free_aim=(uint8_t)((g->coop_rules&SSA_ARENA_VERTICAL_AIM) && batch[i].free_aim);
        if(!(g->coop_rules&SSA_ARENA_VERTICAL_AIM))ssa_native_player_runtime(g,i)->free_aim=0;
        if(!ssa_native_player_runtime(g,i)->free_aim)ssa_native_player_runtime(g,i)->pitch=0;
        in.pitch_delta=ssa_native_player_runtime(g,i)->free_aim?batch[i].pitch_delta:0;
        in.local_player=(uint8_t)i;in.footsteps_muted=(uint8_t)!out;in.camera_counter=(uint16_t)expected_tick;
        if(g->coop_player_lifecycle && g->players[i].inventory.health<=0){in.keys=0;in.yaw_delta=0;in.pitch_delta=0;in.jump_down=0;in.controls_enabled=0;}
        int moved=ssa_player_runtime_step(ssa_native_player_runtime(g,i),&in,&ops);
        /* The mute flag gates callback delivery only. Retain the historical
         * low-level traversal projection, including on unexpected failure. */
        if(out)ssa_native_player_runtime(g,i)->camera_frame.footsteps_muted=1;
        if(moved<0 ||
           ssa_actor_animation_step(ssa_native_player_animation(g,i),&g->actor_animations,g->players[i].entity.body.flags,1)!=1){
            g->error_line=__LINE__;g->game.updating=0;return -1;
        }
    }
    ssa_coop_retire_actors(g);
    if(controls && ssa_coop_enemies_tick(g)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    ssa_coop_retire_actors(g);
    if(g->coop_player_sounds)for(i=0;i<count;++i){
        const SsaBody *before=&context.before[i],*body=&g->players[i].entity.body;
        int32_t floor=(int32_t)body->floor*65536,old_floor=(int32_t)before->floor*65536;
        if(context.health[i]<=0 || g->players[i].inventory.health<=0 ||
           (context.flags[i]&SSA_PLAYER_CONTROL_LOCK) || (g->players[i].motion.movement.flags&SSA_PLAYER_CONTROL_LOCK) ||
           (body->flags&SSA_BODY_NO_GRAVITY) || body->hover_offset)continue;
        if(!context.jump[i] && ssa_native_player_runtime(g,i)->jump.was_down && before->z==old_floor &&
           before->velocity_z<=0 && body->z>before->z && body->z>floor)ssa_coop_player_sound(g,i,14,0);
        if(before->z>old_floor && before->velocity_z<0 && body->z==floor && body->velocity_z<=0)ssa_coop_player_sound(g,i,13,0);
    }
    /* Match the existing campaign phase: refresh contacts/choose commands
     * before players, then advance sector heights after player movement. */
    SsaSectorMoverOps mover_audio={ssa_coop_mover_sound,g};
    if(controls && !ssa_sector_movers_step(&g->level_runtime.movers,1,g->coop_mover_sounds?&mover_audio:NULL)){
        g->error_line=__LINE__;g->game.updating=0;return -1;
    }
    if(controls && lava_tick(g)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    if(g->coop_original && original_scripts(g)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    if(controls && ssa_coop_pickups_tick(g,1)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    if(controls && ssa_coop_projectiles_animate(g)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    if(controls && ssa_coop_weapons_tick(g,batch)<0){g->error_line=__LINE__;g->game.updating=0;return -1;}
    if(controls)ssa_native_game_balance_tick(g,1);
    ++g->frame_game.counter;
    ++g->decoration_ticks;
    g->game.updating=0;
    unsigned living=0;
    SsaScriptSpawnOps rescue_effects={original_particle,NULL,g};
    if(ssa_native_ledge_step(g,&ledge,g->coop_mover_sounds?&mover_audio:NULL,&rescue_effects)<0){g->error_line=__LINE__;return -1;}
    for(i=0;i<count;++i){if(g->players[i].inventory.health>0)++living;else if(!g->coop_player_lifecycle)return SSA_COOP_TRAVERSE_FATAL;}
    if(!living)return SSA_COOP_TRAVERSE_FATAL;
    if(out)*out=context.footsteps;
    return 1;
}
int ssa_coop_preview_move(SsaNativeGame *g,uint32_t tick,const SsaCoopMoveCommand *commands,unsigned count)
{return move(g,tick,commands,count,0,NULL);}
int ssa_coop_preview_traverse(SsaNativeGame *g,uint32_t tick,const SsaCoopMoveCommand *commands,unsigned count)
{return move(g,tick,commands,count,1,NULL);}
int ssa_coop_traverse_footsteps(SsaNativeGame *g,uint32_t tick,const SsaCoopMoveCommand *commands,unsigned count,SsaCoopFootsteps *out)
{return out?move(g,tick,commands,count,1,out):-1;}
