#include "ssa/player_limits.h"
#include "ssa/weapon_runtime.h"
#include "weapon_trace_internal.h"
#include "ssa/enemy_balance.h"
#include "combat_runtime_internal.h"
#include "projectile_runtime_internal.h"
#include <limits.h>
#include <string.h>

static int bound(const SsaWeaponRuntime *r) {
    return r && r->player && r->combat && r->player->runtime &&
        r->player->runtime->player && r->combat->spawn && r->rules &&
        r->inventory_rules && r->animations && r->animations->loaded &&
        r->trace.world==r->player->runtime->world &&
        r->trace.world==r->combat->spawn->world &&
        r->controller.source==&r->player->runtime->player->entity &&
        r->controller.control==&r->player->weapon &&
        r->controller.inventory==&r->player->runtime->player->inventory &&
        r->controller.object==&r->object;
}
static int idle(const SsaWeaponRuntime *r) {
    return bound(r) && !r->updating && !r->controller.updating && !r->player->updating &&
        !r->player->runtime->updating && !r->combat->updating && !r->combat->spawn->updating &&
        !r->trace.world->query_active && !r->trace.updating;
}
static void sync(SsaWeaponRuntime *r) {
    SsaPlayerGameplay *g=r->player;
    g->runtime->player->motion.movement.flags=g->weapon.keys;
    g->runtime->player->motion.movement.weapon_flags=g->weapon.flags;
    g->weapon_action=(uint32_t)r->object.y;
    g->weapon_view.x=r->object.x;g->weapon_view.y=r->object.y;
    g->weapon_view.flags=r->object.type;g->weapon_view.kind=r->object.layer;
    g->weapon_view.player_number=r->object.owner;
}
int ssa_weapon_runtime_respawn(SsaWeaponRuntime *r,uint16_t animation,uint16_t period) {
    SsaRespawnWeaponView *v;
    if(!bound(r) || r->updating || r->controller.updating ||
       (animation>=SSA_WEAPON_ANIMATION_COUNT && animation!=0xffff)) return -1;
    v=&r->player->weapon_view;
    r->object.x=v->x;r->object.y=v->y;r->object.type=v->flags;
    r->object.layer=v->kind;r->object.owner=v->player_number;
    if(ssa_weapon_animation_set(&r->object,animation,period)!=1) return -1;
    r->automatic_remaining=r->automatic_elapsed=r->automatic_weapon=0;
    r->automatic_phase=0;r->automatic_damage_phase=0;
    r->fire_pending_weapon=0;r->switch_wait=0;
    r->time_strike_empty_pending=0;
    r->colt_pair_pending=0;
    r->shotgun_animating=r->shotgun_elapsed=0;
    r->player->weapon_action=(uint32_t)r->object.y;return 0;
}
int ssa_weapon_runtime_init(SsaWeaponRuntime *r,SsaPlayerGameplay *p,SsaCombatRuntime *c,
    const SsaInventoryRules *inv,const SsaWeaponRules *rules,const SsaWeaponAnimations *animations) {
    unsigned i;
    if(!r || r->player || r->updating || !p || p->updating || !p->runtime ||
       p->runtime->updating || !p->runtime->player || !c || !c->spawn || c->updating ||
       c->spawn->updating || p->runtime->world!=c->spawn->world || !inv || !rules ||
       !animations || !animations->loaded || p->weapon.current<1 || p->weapon.current>10 ||
       p->weapon.requested<1 || p->weapon.requested>10) return -1;
    for(i=0;i<c->player_count && c->players[i]!=p->runtime;++i) {}
    if(i==c->player_count) return -1;
    if(ssa_weapon_aim_init(&r->trace,p->runtime->world,p->runtime->tables)<0) return -1;
    if(ssa_map_collision_init(&r->interaction,p->runtime->world->collision.map)!=1) {
        ssa_weapon_aim_free(&r->trace);return -1;
    }
    r->player=p;r->combat=c;r->inventory_rules=inv;r->rules=rules;r->animations=animations;
    r->controller.inventory=&p->runtime->player->inventory;r->controller.control=&p->weapon;
    r->controller.source=&p->runtime->player->entity;r->controller.object=&r->object;
    ssa_weapon_object_init(&r->object);
    return ssa_weapon_runtime_respawn(r,(uint16_t)(p->weapon.current-1),3);
}
int ssa_weapon_runtime_free(SsaWeaponRuntime *r) {
    if(!idle(r) || (r->projectiles && r->projectiles->combat)) return -1;
    if(ssa_weapon_aim_free(&r->trace)<0) return -1;
    ssa_map_collision_free(&r->interaction);memset(r,0,sizeof(*r));return 0;
}
static int starting_object(void *context,unsigned player,SsaWeaponObject **out) {
    SsaWeaponRuntime *const *runtimes=context;
    *out=&runtimes[player]->object;
    return ssa_weapon_object_init(*out)==1?0:-1;
}
int ssa_weapon_runtimes_start(SsaWeaponRuntime *const *runtimes,SsaPlayerGameplay *const *players,
    SsaCombatRuntime *combat,const SsaInventoryRules *inv,const SsaWeaponRules *rules,
    const SsaWeaponAnimations *animations,const SsaWeaponLoadouts *loadouts,unsigned setting,uint8_t god_mode) {
    SsaWeaponLoadout state={0};SsaWeaponLoadoutPlayer load[SSA_MAX_PLAYERS];SsaWeaponControl controls[SSA_MAX_PLAYERS];
    SsaWeaponLoadoutOps ops={starting_object,(void *)runtimes};unsigned i,j,count;int loaded;
    if(!runtimes || !players || !combat || !combat->spawn || !combat->spawn->world || combat->updating ||
       combat->spawn->updating || combat->spawn->world->query_active || !inv || !rules ||
       !animations || !animations->loaded || !loadouts || !loadouts->loaded ||
       setting>SSA_WEAPON_LOADOUT_ROWS || !combat->player_count || combat->player_count>SSA_MAX_PLAYERS) return -1;
    count=combat->player_count;
    for(i=0;i<count;++i) {
        SsaWeaponRuntime *r=runtimes[i];SsaPlayerGameplay *g=players[i];
        if(!r || r->player || r->updating || r->controller.updating || r->projectiles ||
           !g || g->updating || !g->runtime || g->runtime!=combat->players[i] ||
           g->runtime->updating || !g->runtime->player ||
           g->runtime->world!=combat->spawn->world || g->runtime->player->entity.owner!=combat->spawn->world ||
           g->runtime->player->entity.player_index!=i) return -1;
        for(j=0;j<i;++j)if(runtimes[j]==r || players[j]==g) return -1;
    }
    for(i=0;i<count;++i) {
        SsaPlayerGameplay *g=players[i];
        controls[i]=g->weapon;controls[i].keys=g->runtime->player->motion.movement.flags;
        load[i]=(SsaWeaponLoadoutPlayer){&g->runtime->player->inventory,&controls[i],
            NULL,runtimes[i]->controller.cooldown};
    }
    loaded=ssa_weapon_loadout_initialize(&state,load,count,loadouts,inv,setting,god_mode,&ops);
    for(i=0;i<count;++i)if(load[i].object)players[i]->weapon=controls[i];
    if(loaded!=1) return -1;
    for(i=0;i<count;++i) if(load[i].object) {
        SsaPlayerGameplay *g=players[i];SsaWeaponObject object=*load[i].object;
        g->weapon_view.x=object.x;g->weapon_view.y=object.y;g->weapon_view.flags=object.type;
        g->weapon_view.kind=object.layer;g->weapon_view.player_number=object.owner;
        g->weapon_action=(uint32_t)object.y;
        g->runtime->player->motion.movement.weapon_flags=g->weapon.flags;
        if(ssa_weapon_runtime_init(runtimes[i],g,combat,inv,rules,animations)<0) return -1;
        runtimes[i]->object=object;sync(runtimes[i]);
    }
    return 0;
}
int ssa_weapon_runtime_bind_projectiles(SsaWeaponRuntime *r,SsaProjectileRuntime *p) {
    unsigned index;
    if(!idle(r) || r->projectiles || !p || p->updating || p->combat!=r->combat ||
       (!r->credited_kills && r->combat->player_count>1)) return -1;
    index=r->controller.source->player_index;
    if(index>=r->combat->player_count || p->hit_counts[index] || p->credited_kills[index]) return -1;
    p->hit_counts[index]=r->hits;p->credited_kills[index]=r->credited_kills;
    r->projectiles=p;return 0;
}
typedef struct WeaponCall {
    SsaWeaponRuntime *runtime;SsaWeaponGame *game;const SsaWeaponRuntimeOps *ops;
    SsaCombatScope *scope;
    unsigned clear_marker,shotgun_done;
} WeaponCall;
static int32_t attack_range(const SsaWeaponRuntime *r,unsigned weapon,int32_t range) {
    if(weapon==1 && r->chainsaw_range && r->rules->range[0])
        return (int32_t)((int64_t)range*r->chainsaw_range/r->rules->range[0]);
    return range;
}
static int aim_result(WeaponCall *c,const SsaWeaponController *s,SsaWeaponAimResult *out) {
    if(c->runtime->time_strike_requires_target && s->control->current==9) {
        int16_t health=0;SsaEntity *e=out->target;unsigned i;
        int eligible=e && e->type>=0xcd && e->type<=0xd8;
        /* The campaign convenience filter must also admit registered arena
         * opponents. The recovered controller freezes enemies only. */
        if(e && e!=s->source && c->runtime->combat->arena_authority)
            for(i=0;i<c->runtime->combat->player_count;++i)
                if(e==&c->runtime->combat->players[i]->player->entity)eligible=1;
        if(!eligible || (e->body.flags&0x21) ||
           ssa_combat_scope_health(c->scope,e,&health)<0 || health<=0) {
            out->target=NULL;out->marker=0x69696969;
        }
        if(c->runtime->time_strike_empty_pending){out->target=NULL;out->marker=0x69696969;}
    }
    c->clear_marker=1;return 0;
}
static int aim(void *context,const SsaWeaponController *s,uint16_t heading,int32_t range,
    SsaWeaponAimResult *out) {
    WeaponCall *c=context;SsaWeaponAim *a=&c->runtime->trace;
    SsaPlayerRuntime *player=c->runtime->player->runtime;
    int unlimited=c->runtime->unlimited_ranged && s->control->current!=1;
    int centered=unlimited && s->control->current==3 && !c->runtime->alternate_shotgun;
    range=attack_range(c->runtime,s->control->current,range);
    if(player->free_aim){
        SsaWeaponHit hit;int32_t sine,cosine;
        ssa_sincos(player->tables,(uint16_t)player->pitch,&sine,&cosine);
        out->slope=(int32_t)((int64_t)sine*65536/cosine);
        if((unlimited?ssa_weapon_hit_line(a,s->source,heading,
            player->camera.eye_z-s->source->body.z,out->slope,&hit,0,centered):
            ssa_weapon_hit_query_free(a,s->source,heading,player->camera.eye_z-s->source->body.z,
            range,out->slope,&hit))<0)return -1;
        out->target=hit.target;out->marker=hit.target?out->slope:0x69696969;
        out->fraction=INT32_MAX;
        if(hit.impact){int32_t hs,hc;int64_t horizontal;
            ssa_sincos(player->tables,heading,&hs,&hc);
            horizontal=((int64_t)hit.x-s->source->body.x)*hs+((int64_t)hit.y-s->source->body.y)*hc;
            horizontal/=65536;
            if(horizontal>=0 && horizontal<=range)out->fraction=(int32_t)(horizontal*65536/range);}
        return aim_result(c,s,out);
    }
    a->marker=out->marker;a->traversal.blocking_fraction=out->fraction;
    if((centered?ssa_weapon_aim_centered(a,s->source,0x600000,heading,range,&out->slope):
        ssa_weapon_aim_query(a,s->source,0,0,0x600000,heading,range,&out->slope))<0)return -1;
    out->target=a->target;out->marker=a->marker;out->fraction=a->traversal.blocking_fraction;
    if(unlimited && !out->target){SsaWeaponHit hit;
        if(ssa_weapon_hit_line(a,s->source,heading,0x600000,0,&hit,0,centered)<0)return -1;
        out->target=hit.target;out->marker=hit.target?0:0x69696969;
        /* A distant level target must not be mistaken for a close muzzle
         * obstruction. Keep original fractions for actual nearby contacts. */
        if(hit.target)out->fraction=INT32_MAX;
    }
    return aim_result(c,s,out);
}
static int shotgun(WeaponCall *c,const SsaWeaponController *s,const SsaWeaponEvent *e) {
    /* Requested angles, rounded to one turn/65536. Positive vertical is up. */
    static const int16_t pattern[14][2]={
        {-936,470},{0,470},{936,470},
        {-1245,157},{-313,157},{313,157},{1245,157},
        {-936,-157},{0,-157},{936,-157},
        {-1245,-470},{-313,-470},{313,-470},{1245,-470}};
    struct {SsaEntity *entity;unsigned count;} targets[14]={{0}};
    SsaWeaponRuntime *r=c->runtime;SsaPlayerRuntime *p=r->player->runtime;
    SsaViewPose direction={0};unsigned i,j,count=0;uint16_t heading,ignored;
    int32_t pitch,sy,cy,sp,cp,forward[3],right[3],up[3],z;
    if(p->free_aim)pitch=p->pitch;
    else{
        direction.target_y=65536;direction.target_z=s->aim_slope;
        if(!ssa_view_angles(&direction,r->trace.math,&ignored,&pitch))return -1;
    }
    ssa_sincos(r->trace.math,s->heading,&sy,&cy);
    ssa_sincos(r->trace.math,(uint16_t)pitch,&sp,&cp);
    forward[0]=(int32_t)((int64_t)sy*cp/65536);forward[1]=(int32_t)((int64_t)cy*cp/65536);forward[2]=sp;
    right[0]=cy;right[1]=-sy;right[2]=0;
    up[0]=(int32_t)(-(int64_t)sy*sp/65536);up[1]=(int32_t)(-(int64_t)cy*sp/65536);up[2]=cp;
    z=p->free_aim?p->camera.eye_z-s->source->body.z:e->args[2];
    for(i=0;i<14;++i){
        int32_t sh,ch,sv,cv,weights[3],v[3],sine,cosine,slope;int64_t value;
        SsaWeaponHit hit;int16_t health;
        ssa_sincos(r->trace.math,(uint16_t)pattern[i][0],&sh,&ch);
        ssa_sincos(r->trace.math,(uint16_t)pattern[i][1],&sv,&cv);
        weights[0]=(int32_t)((int64_t)cv*ch/65536);weights[1]=(int32_t)((int64_t)cv*sh/65536);weights[2]=sv;
        for(j=0;j<3;++j)v[j]=(int32_t)(((int64_t)forward[j]*weights[0]+(int64_t)right[j]*weights[1]+(int64_t)up[j]*weights[2])/65536);
        direction=(SsaViewPose){0};direction.target_x=v[0];direction.target_y=v[1];direction.target_z=v[2];
        if(!ssa_view_angles(&direction,r->trace.math,&heading,&pitch))return -1;
        ssa_sincos(r->trace.math,(uint16_t)pitch,&sine,&cosine);
        value=(int64_t)sine*65536/(cosine?cosine:1);
        slope=value>INT32_MAX?INT32_MAX:value<INT32_MIN?INT32_MIN:(int32_t)value;
        /* Enhanced rays retain full yaw and vertical offsets in GBA mode too. */
        if(ssa_weapon_hit_query_free(&r->trace,s->source,heading,z,e->args[4],slope,&hit)<0)return -1;
        if(!hit.impact && r->unlimited_ranged &&
           ssa_weapon_hit_query_unlimited(&r->trace,s->source,heading,z,slope,&hit,0)<0)return -1;
        if(!hit.impact)continue;
        if(hit.target){
            if(ssa_combat_scope_health(c->scope,hit.target,&health)<0)return -1;
            if(!health)continue;
        }
        if(c->ops->impact(c->ops->context,r,&hit)<0)return -1;
        if(!hit.target)continue;
        for(j=0;j<count && targets[j].entity!=hit.target;++j){}
        if(j==count){targets[count].entity=hit.target;++count;}
        ++targets[j].count;
    }
    /* Original flag1 prevents a second damage call to an enemy this frame.
     * Aggregate per target so every pellet contributes, keeping per-pellet
     * hit statistics and the original difficulty/reward/death pipeline. */
    for(i=0;i<count;++i){
        if(r->combat->damage->shot_hit_count)*r->combat->damage->shot_hit_count+=targets[i].count-1;
        if(ssa_combat_scope_hitscan(c->scope,targets[i].entity,s->source,3,targets[i].count*5)<0)return -1;
    }
    return 0;
}
static int event(void *context,const SsaWeaponController *s,SsaWeaponEvent *e) {
    WeaponCall *c=context;SsaWeaponRuntime *r=c->runtime;
    if(c->clear_marker) {r->trace.marker=0;c->clear_marker=0;}
    sync(r);
    if(r->alternate_shotgun && s->control->current==3 && e->kind==SSA_WEAPON_HITSCAN){
        if(c->shotgun_done)return 0;
        c->shotgun_done=1;return shotgun(c,s,e);
    }
    if(r->projectiles && e->kind==SSA_WEAPON_PROJECTILE_CREATE){
        int muzzle=(e->args[0]==0x65 && r->projectiles->ballistic_player_rockets) ||
            (e->args[0]==0x69 && r->projectiles->ballistic_player_prion) ||
            (e->args[0]==0x67 && r->projectiles->ballistic_player_cannon);
        if(muzzle){
            /* Common view-weapon muzzle. Keep the original near-wall
             * shortening for rockets/cannon; apply the same clearance to Prion. */
            int32_t distance=0x500000;
            if(s->aim.fraction<INT32_MAX){
                int32_t range=attack_range(r,s->control->current,(int32_t)r->rules->range[s->control->current-1]*65536);
                if(!r->player->runtime->free_aim && (uint16_t)e->args[4]!=s->heading)range/=2;
                int64_t hit=(int64_t)range*s->aim.fraction/65536;
                if(hit>=0 && hit<=0x63ffff)distance=(int32_t)(hit-hit/4);
            }
            e->args[1]=distance;
            /* Eight units to the view's right at the normal80-unit launch.
             * Retract both offsets together when close to an obstacle. */
            e->args[2]=distance/10;
            /* Original no-target autoaim probes can leave CREATE heading
             * offset by512 even at level pitch. Launch on the actual sight
             * heading, retaining the controller's selected aiming slope. */
            e->args[4]=s->heading;
        }
        if(r->player->runtime->free_aim || muzzle){
            int32_t sine,cosine;SsaPlayerRuntime *player=r->player->runtime;
            ssa_sincos(player->tables,(uint16_t)player->pitch,&sine,&cosine);
            e->args[1]=(int32_t)((int64_t)e->args[1]*cosine/65536);
            e->args[3]=(int32_t)((int64_t)player->camera.eye_z-s->source->body.z+(int64_t)e->args[1]*e->args[5]/65536);
            if(muzzle)e->args[3]-=32*65536; /* View weapon below the sight line. */
            if(muzzle && s->aim.target && r->projectiles->weapon_bounds[0].height){
                int32_t hs,hc;int64_t distance,slope;
                /* A sized shot starts below the sight ray. Converge back onto
                 * that ray at its detected target instead of travelling32 units
                 * low forever (and clipping the floor before a low target).
                 * Keep the launch anchor and aim point, including free pitch. */
                ssa_sincos(player->tables,(uint16_t)e->args[4],&hs,&hc);
                distance=(((int64_t)s->aim.target->body.x-s->source->body.x)*hs+
                          ((int64_t)s->aim.target->body.y-s->source->body.y)*hc)/65536-e->args[1];
                if(distance>=65536){
                    slope=(int64_t)e->args[5]+INT64_C(32)*65536*65536/distance;
                    e->args[5]=slope>INT32_MAX?INT32_MAX:slope<INT32_MIN?INT32_MIN:(int32_t)slope;
                }
            }
        }
    }
    if(r->projectiles && (e->kind==SSA_WEAPON_PROJECTILE_CREATE ||
                         e->kind==SSA_WEAPON_PROJECTILE_COMMIT ||
                         e->kind==SSA_WEAPON_EFFECT_ALLOCATE ||
                         e->kind==SSA_WEAPON_EFFECT_ANIMATE ||
                         e->kind==SSA_WEAPON_EFFECT_INSERT))
        return ssa_projectile_runtime_weapon(r->projectiles,c->scope,s->source,e);
    if(e->kind==SSA_WEAPON_HITSCAN) {
        SsaWeaponHit hit;int16_t health;uint32_t amount=(uint32_t)e->args[6];
        if(s->control->current==1 && r->double_chainsaw)amount*=2;
        e->args[4]=attack_range(r,s->control->current,e->args[4]);
        if(r->unlimited_ranged && s->control->current==3){
            /* Original repeats one sight line. Ignore both the controller's
             * side headings and the last auto-aim probe. Use the same full
             * yaw and segment lengths as the crosshair for all three hits. */
            SsaPlayerRuntime *player=r->player->runtime;
            int32_t z=player->free_aim?player->camera.eye_z-s->source->body.z:e->args[2];
            if(ssa_weapon_hit_line(&r->trace,s->source,s->heading,z,e->args[5],&hit,0,1)<0)return -1;
        }else if(r->unlimited_ranged && s->control->current!=1){
            int free_aim=r->player->runtime->free_aim;
            uint16_t heading=free_aim?(uint16_t)e->args[3]:(uint16_t)((unsigned)r->player->runtime->player->motion.facing<<8);
            int32_t z=free_aim?r->player->runtime->camera.eye_z-s->source->body.z:e->args[2];
            /* Preserve original nearby autoaim/impact arithmetic; extend a
             * clear finite ray, never a ray already stopped by an obstacle. */
            if((free_aim?ssa_weapon_hit_query_free(&r->trace,s->source,heading,z,e->args[4],e->args[5],&hit):
                ssa_weapon_hit_query(&r->trace,s->source,(uint8_t)(heading>>8),
                    e->args[0],e->args[1],z,e->args[4],e->args[5],&hit))<0)return -1;
            if(!hit.impact && ssa_weapon_hit_query_unlimited(&r->trace,s->source,heading,z,e->args[5],&hit,0)<0)return -1;
        }else if(r->player->runtime->free_aim){
            if(ssa_weapon_hit_query_free(&r->trace,s->source,s->control->current==3?s->heading:(uint16_t)e->args[3],
                r->player->runtime->camera.eye_z-s->source->body.z,e->args[4],e->args[5],&hit)<0)return -1;
        }else if(ssa_weapon_hit_query(&r->trace,s->source,r->player->runtime->player->motion.facing,
            e->args[0],e->args[1],e->args[2],e->args[4],e->args[5],&hit)<0) return -1;
        if(!hit.impact) return 0;
        if(hit.target) {
            if(!e->args[6]) return 0;
            if(ssa_combat_scope_health(c->scope,hit.target,&health)<0) return -1;
            if(!health) return 0;
        }
        if(c->ops->impact(c->ops->context,r,&hit)<0) return -1;
        if(hit.target)amount=ssa_enemy_balance_boss_hit(r->combat->damage->arena_mode?0:r->combat->damage->alternate_balance,
            ssa_combat_difficulty(r->combat->damage),hit.target->type,s->control->current,amount);
        return hit.target ? ssa_combat_scope_hitscan(c->scope,hit.target,s->source,s->control->current,amount) : 0;
    }
    if(e->kind==SSA_WEAPON_EXPLOSION)
        return ssa_combat_scope_explode(c->scope,s->source,s->source,NULL,
            (uint32_t)e->args[0],(uint32_t)e->args[1],e->args[2]);
    return c->ops->event(c->ops->context,r,e);
}
static unsigned automatic_ticks(SsaWeaponRuntime *r,const SsaWeaponGame *g) {
    SsaWeaponController *s=&r->controller;unsigned w=s->control->current,ticks=g->ticks;
    int clocked=w==4 || w==5 || (w==1 && r->clocked_chainsaw);
    int chainsaw=w==1 && r->clocked_chainsaw==SSA_CHAINSAW_GBA_CADENCE;
    uint64_t clock=(uint64_t)16777216*(w==5 && r->double_minigun?2u:1u);
    unsigned refreshes=chainsaw?SSA_CHAINSAW_GBA_REFRESHES:r->automatic_period;
    /* Discrete cadence retains its rational remainder between shots. */
    if(!clocked){
        if(w!=r->automatic_weapon){r->automatic_phase=0;r->automatic_weapon=w;}
        return 0;
    }
    if(chainsaw)clock*=SSA_CHAINSAW_GBA_INTERVALS;
    if(w!=r->automatic_weapon || !(s->held&1) || !s->source_health ||
       !s->inventory->ammo[w-1] || !(s->control->flags&0x400)){
        r->automatic_remaining=r->automatic_elapsed=0;r->automatic_weapon=w;r->automatic_phase=0;
        r->automatic_damage_phase=0;
    }
    if(r->automatic_gba_clock && clocked && (s->held&1) && s->source_health &&
       s->inventory->ammo[w-1] && !(s->control->flags&0x400))
        r->automatic_remaining=(unsigned)(((uint64_t)refreshes*280896*60+clock-1)/clock);
    if(!clocked || !(s->control->flags&0x400) || !(s->held&1) ||
       !s->source_health || !s->inventory->ammo[w-1] || !ticks)return 0;
    r->automatic_elapsed+=ticks;
    if(r->automatic_gba_clock){
        uint64_t period=(uint64_t)refreshes*280896*60;
        r->automatic_phase+=(uint64_t)ticks*clock;
        if(r->automatic_phase<period){
            r->automatic_remaining=(unsigned)((period-r->automatic_phase+clock-1)/clock);return 0;
        }
        r->automatic_phase%=period;r->automatic_elapsed=0;
        r->automatic_remaining=(unsigned)((period-r->automatic_phase+clock-1)/clock);
        if(chainsaw){
            r->automatic_damage_phase+=SSA_CHAINSAW_GBA_REFRESHES;
            ticks=r->automatic_damage_phase/SSA_CHAINSAW_GBA_INTERVALS;
            r->automatic_damage_phase%=SSA_CHAINSAW_GBA_INTERVALS;return ticks;
        }
        return r->automatic_period;
    }
    if(r->automatic_remaining>ticks){r->automatic_remaining-=ticks;return 0;}
    ticks=r->automatic_elapsed;r->automatic_elapsed=0;
    r->automatic_remaining=r->automatic_period;
    return ticks;
}
static void discrete_cooldown(SsaWeaponRuntime *r,unsigned weapon) {
    unsigned animation=r->object.animation,refreshes=r->automatic_period;
    if(!r->automatic_gba_clock || !refreshes || r->rules->continuous[weapon-1] ||
       (weapon==2 && (r->double_colt || r->colt_pair || r->alternate_shotgun)) || (weapon==3 && r->alternate_shotgun) ||
       animation>=SSA_WEAPON_ANIMATION_COUNT)return;
    /* ROM animation advances by elapsed VBlanks, but its controller can only
     * observe completion on the next original frame. Quantize the ROM duration
     * to the measured seven-refresh frame, then retain that extra frame.
     * Keep animation smooth at60Hz; only admission of the next shot is gated. */
    unsigned duration=(r->animations->lengths[animation]-1u)*r->rules->period[weapon-1];
    if(weapon==8 && duration<120)duration=120;
    unsigned interval=((duration+refreshes-1)/refreshes+1)*refreshes;
    uint64_t numerator=(uint64_t)interval*280896*60;
    uint64_t previous=r->automatic_phase;
    unsigned ticks=(unsigned)((previous+numerator+16777215)/16777216-(previous+16777215)/16777216);
    r->automatic_phase=(previous+numerator)%16777216;
    /* Controller starts an animation one tick before committing its attack. */
    r->controller.cooldown[weapon-1]=(uint16_t)(ticks-1);
}
static int run(void *context,SsaCombatScope *scope) {
    WeaponCall *c=context;SsaWeaponRuntime *r=c->runtime;
    SsaWeaponController *s=&r->controller;SsaWeaponControl *w=s->control;
    SsaCombatDamage *d=r->combat->damage;SsaWeaponControllerOps ops={aim,event,c};
    uint8_t *previous_kills=d->credited_kills;
    SsaPlayerSpawn *p=r->player->runtime->player;size_t i;int result=-1;
    unsigned pending,held=s->held,coast=0,button_near=0;uint32_t previous_shots,was_firing;
    uint8_t players=c->game->players;
    /* Keep actual team bindings; project only this controller's campaign math
     * (notably continuous damage) through the original single-player branch. */
    if(r->combat->coop_campaign)c->game->players=1;
    c->scope=scope;
    d->source=s->source;d->credit_player=s->source->player_index+1;
    d->shot_hit_count=&r->hits[w->current-1];
    d->credited_kills=r->credited_kills;
    w->keys=p->motion.movement.flags;w->flags=p->motion.movement.weapon_flags;
    s->source_health=p->inventory.health;s->heading=p->motion.movement.heading;
    if(r->shotgun_animating && (!r->alternate_shotgun || w->current!=3 || !s->source_health)){
        if(w->current==3 && (r->object.animation==12 || r->object.animation==22))r->object.period=r->rules->period[2];
        r->shotgun_animating=r->shotgun_elapsed=0;
    }
    if(r->alternate_shotgun && r->shotgun_animating && r->shotgun_elapsed==105 &&
       r->object.done && (w->flags&0x1000)){
        /* Consume completion before the controller, admitting the next shot
         * exactly105ticks after start rather than adding an idle update. */
        if(ssa_weapon_animation_idle(&r->object,w)<0)goto done;
        r->shotgun_animating=0;
    }
    c->game->local_flags=r->combat->players[d->local_player]->player->motion.movement.flags;
    if(w->keys&4) {
        if(ssa_weapon_controller_cooldowns(s,c->game->ticks)<0) goto done;
        if(!(w->flags&0x2000) || r->buffer_fire) {
            const SsaMapAssets *m=r->interaction.map;
            if(ssa_player_interaction_query(&r->interaction,s->source,p->motion.facing,r->trace.math)<0) goto done;
            for(i=0;i<r->interaction.special_count;++i) {
                const uint8_t *line=m->data+m->lines+r->interaction.special_lines[i]*40;
                if((line[36]|(unsigned)line[37]<<8)==2){
                    button_near=1;if(!(w->flags&0x2000))w->flags|=0x100;
                }
            }
        }
        if((r->pc_weapon_order?ssa_weapon_update_pc:ssa_weapon_update)(s->inventory,w,r->inventory_rules,c->game->players)<0)goto done;
        if(r->buffer_fire && button_near){
            r->fire_pending_weapon=r->time_strike_empty_pending=r->colt_pair_pending=0;
            s->held&=(uint16_t)~1u;s->pressed&=(uint16_t)~1u;
        }
        pending=r->fire_pending_weapon;
        if(pending && (pending!=w->requested || !s->inventory->ammo[pending-1] ||
           !s->source_health || (c->game->local_flags&8)))pending=r->fire_pending_weapon=0;
        if(pending!=9 || !r->time_strike_requires_target)r->time_strike_empty_pending=0;
        if(w->requested!=2 || !s->source_health || (c->game->local_flags&8))r->colt_pair_pending=0;
        previous_shots=pending?c->game->shots[pending-1]:0;
        if(pending){
            /* A real release still acknowledges the original held-fire gate.
             * Keep only this buffered attack held through start/cadence waits. */
            if(!(s->held&1) && c->game->motion_index==s->source->player_index)
                c->game->flags&=(uint16_t)~0x400u;
            if(w->current==pending)s->held|=1;
            else s->held&=(uint16_t)~1u;
        }
        if(r->colt_pair && r->colt_pair_pending && w->current==2)s->held|=1;
        held=s->held;
        if(r->fire_inhibited || ((r->switch_blocked || r->double_colt) && w->requested!=w->current))s->held&=(uint16_t)~1u;
        if(r->alternate_shotgun && w->current==3 && w->requested!=3)s->held&=(uint16_t)~1u;
        was_firing=w->flags&0x400;
        /* Sixteen-player arenas/co-op can exhaust the original shared pool.
         * Finish this attempted projectile shot as an empty gesture instead
         * of reaching the recovered constructor's required allocation. Do
         * not spend ammo, report a shot, or retain a click for delayed fire.
         * Ordinary recovered/single-player callers keep their contract. */
        if((r->combat->arena_authority || r->combat->coop_campaign) && r->projectiles && was_firing &&
           !(w->flags&0x1000) && (w->current==6 || w->current==7 || w->current==10) &&
           (r->combat->spawn->pool.active_count>=100 ||
            r->trace.world->entity_count>=r->trace.world->capacity)){
            w->flags|=0x1000;
            r->fire_pending_weapon=r->time_strike_empty_pending=0;
        }
        if(r->finish_fire_before_switch && w->requested!=w->current && (w->flags&0x400)){
            if(r->rules->continuous[w->current-1]){
                if(!r->switch_wait){
                    unsigned animation=r->object.animation;
                    /* Loop completion is sticky. Wait for the next boundary,
                     * rather than accepting a marker from an earlier cycle. */
                    if(animation<SSA_WEAPON_ANIMATION_COUNT &&
                       r->animations->words[r->animations->offsets[animation]+r->animations->lengths[animation]-1]==0xffff)
                        r->object.done=0;
                }
                if(!r->object.done)coast=1;
                else s->held&=(uint16_t)~1u; /* Normal stop/wind-down at the boundary. */
            }
            r->switch_wait=1;
        }else r->switch_wait=0;
        if(coast){
            /* Animation still ticks in the later global animation stage.
             * No more bullets/damage while finishing a queued switch. */
        }else if(r->time_strike_requires_target && w->current==9){
            if(ssa_weapon_controller_step_targeted(s,c->game,r->rules,&ops,
                r->player->runtime->free_aim!=0)<0)goto done;
        }else if(r->automatic_period && (w->current!=1 || r->clocked_chainsaw)){
            uint32_t frame=c->game->frame;unsigned ticks=automatic_ticks(r,c->game);int fired;
            /* ROM muzzle flashes occur on every fourth original frame, not
             * every admitted attack and not every fourth PC update. */
            if(r->automatic_gba_clock && (w->current==4 || w->current==5))
                c->game->frame=(uint32_t)((uint64_t)frame*16777216*(w->current==5 && r->double_minigun?2u:1u)/((uint64_t)r->automatic_period*280896*60));
            fired=ssa_weapon_controller_step_clocked(s,c->game,r->rules,&ops,ticks,r->player->runtime->free_aim!=0);
            c->game->frame=frame;
            if(fired<0)goto done;
        }else if((r->player->runtime->free_aim?
            ssa_weapon_controller_step_free(s,c->game,r->rules,&ops):
            ssa_weapon_controller_step(s,c->game,r->rules,&ops))<0)goto done;
        s->held=held;
        if(r->alternate_shotgun && w->current==3 && !was_firing && (w->flags&0x400)){
            r->shotgun_animating=1;r->shotgun_elapsed=0;r->object.period=0;
        }
        if(r->colt_pair && w->current==2 && !was_firing && (w->flags&0x400)){
            /* Held fire opens another pair only when its first shot starts.
             * A released click keeps its second shot through cadence/reload. */
            if(!r->colt_pair_pending)r->colt_pair_pending=2;
            --r->colt_pair_pending;
        }
        /* Discrete Time Strike completes itself after start. Consume its
         * buffered click at that boundary, including a visual-only attempt. */
        if(pending==9 && r->time_strike_requires_target && w->current==9 && !was_firing && (w->flags&0x400)){
            r->fire_pending_weapon=0;r->time_strike_empty_pending=0;
        }else if(pending==9 && r->time_strike_requires_target && w->current==9 && !s->aim.target){
            /* Latch only after all original adjacent-aim retries complete. */
            r->time_strike_empty_pending=1;
        }
        if(pending && c->game->shots[pending-1]!=previous_shots)r->fire_pending_weapon=0;
        if(c->clear_marker) {r->trace.marker=0;c->clear_marker=0;}
        if(!(r->switch_blocked && w->requested!=w->current) &&
           !(r->finish_fire_before_switch && w->requested!=w->current && (w->flags&0x400))){
            r->switch_wait=0;
            if(ssa_weapon_controller_switch(s,c->game->ticks)<0) goto done;
        }
    }
    result=0;
done:
    c->game->players=players;
    s->held=held;sync(r);d->credit_player=0;d->shot_hit_count=NULL;d->credited_kills=previous_kills;
    return result;
}
static int step_valid(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops) {
    if(!idle(r) || r->automatic_period>255 || r->automatic_gba_clock>1 || r->double_minigun>1 ||
       r->clocked_chainsaw>SSA_CHAINSAW_GBA_CADENCE || r->double_chainsaw>1 || r->chainsaw_range>32767 ||
       (r->clocked_chainsaw==SSA_CHAINSAW_GBA_CADENCE && !r->automatic_gba_clock) ||
       (r->chainsaw_range && !r->rules->range[0]) || r->buffer_fire>1 || r->fire_pending_weapon>10 ||
       r->pc_weapon_order>1 || r->finish_fire_before_switch>1 || r->switch_wait>1 || r->time_strike_requires_target>1 || r->time_strike_empty_pending>1 || r->fire_inhibited>1 || r->discard_fire>1 || r->double_colt>1 || r->switch_blocked>1 || r->colt_pair>1 || r->alternate_shotgun>1 || r->shotgun_animating>1 || r->shotgun_elapsed>105 ||
       !game || game->players!=r->combat->player_count || !ops ||
       !ops->combat || !ops->combat->event || !ops->event || !ops->impact ||
       r->player->weapon.current<1 || r->player->weapon.current>10 ||
       r->object.owner!=r->controller.source->player_index+1 ||
       !r->combat->damage || (!r->credited_kills && game->players>1) ||
       r->combat->damage->local_player>=r->combat->player_count) return 0;
    return 1;
}
static int campaign_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops,unsigned attacks) {
    if(!step_valid(r,game,ops))return 0;
    const SsaInventory *v=&r->player->runtime->player->inventory;
    if(r->player->weapon.requested<1 || r->player->weapon.requested>10 ||
       (!(attacks&(1u<<(r->player->weapon.current-1))) &&
        ((r->player->weapon.flags|r->player->runtime->player->motion.movement.weapon_flags)&0x1400)) ||
       (attacks?((r->controller.held|r->controller.pressed)&~1u):r->controller.held|r->controller.pressed) ||
       r->fire_pending_weapon>10 || (r->fire_pending_weapon && !(attacks&(1u<<(r->fire_pending_weapon-1)))) || (r->time_strike_empty_pending && !(attacks&0x100)) ||
       ((!r->combat->coop_campaign || !r->alternate_shotgun) && (r->colt_pair_pending || r->double_colt || r->alternate_shotgun || r->shotgun_animating)) ||
       r->player->life_game.input_state==3 || v->pending_count>SSA_PENDING_WEAPON_CAPACITY ||
       r->interaction.map!=r->trace.world->collision.map || !r->interaction.visited || !r->interaction.special_lines ||
       r->interaction.line_capacity<r->interaction.map->line_count)return 0;
    for(unsigned i=0;i<v->pending_count;++i)if(v->pending_weapons[i]<1 || v->pending_weapons[i]>10)return 0;
    SsaWeaponObject object=r->object;
    return ssa_weapon_animation_step(&object,r->animations,game->flags,game->ticks)>=0;
}
int ssa_weapon_runtime_passive_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops) {
    return campaign_ready(r,game,ops,0);
}
int ssa_weapon_runtime_hitscan_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops) {
    return campaign_ready(r,game,ops,0x1f);
}
int ssa_weapon_runtime_rockets_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops) {
    return campaign_ready(r,game,ops,0x3f);
}
int ssa_weapon_runtime_cannon_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops) {
    return campaign_ready(r,game,ops,0x23f);
}
int ssa_weapon_runtime_bomb_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops,unsigned projectiles) {
    return projectiles<=1 && campaign_ready(r,game,ops,projectiles?0x2bf:0x9f);
}
int ssa_weapon_runtime_strike_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops,unsigned projectiles) {
    return projectiles<=1 && campaign_ready(r,game,ops,projectiles?0x3bf:0x9f);
}
int ssa_weapon_runtime_prion_ready(const SsaWeaponRuntime *r,const SsaWeaponGame *game,const SsaWeaponRuntimeOps *ops,unsigned projectiles,unsigned prion) {
    return projectiles<=1 && prion<=projectiles && campaign_ready(r,game,ops,prion?0x3ff:projectiles?0x3bf:0x9f);
}
static int step_once(SsaWeaponRuntime *r,SsaWeaponGame *game,uint16_t held,
    uint16_t pressed,const SsaWeaponRuntimeOps *ops) {
    WeaponCall c={r,game,ops,NULL,0,0};int result;uint32_t shots_before[10];unsigned i;
    if(!step_valid(r,game,ops))return -1;
    /* F150 runs before122AC: paused objects retain visibility; input-state3
     * objects still refresh it. Display-local index differs from motion index. */
    if(game->flags&1){r->fire_pending_weapon=r->time_strike_empty_pending=r->colt_pair_pending=0;return 0;}
    if(r->combat->players[r->combat->damage->local_player]->player->motion.movement.flags&8)
        r->object.flags&=~1u;
    else r->object.flags|=1;
    if(r->player->life_game.input_state==3){r->fire_pending_weapon=r->time_strike_empty_pending=r->colt_pair_pending=0;return 0;}
    if(r->buffer_fire){
        unsigned current=r->player->weapon.current;
        unsigned flags=r->player->runtime->player->motion.movement.weapon_flags;
        /* A committed discrete shot is recovering/reloading. Colt recoil is
         * separate from its explicit magazine reload, and accepted dual pairs
         * still finish their second shot. A held trigger is live input, not a queue. */
        if(r->discard_fire || (current!=2 && !r->rules->continuous[current-1] &&
           (flags&0x1400)==0x1400)){
            r->fire_pending_weapon=r->time_strike_empty_pending=0;
            if(r->discard_fire)r->colt_pair_pending=0;
            if(pressed&1)held&=(uint16_t)~1u;
            pressed&=(uint16_t)~1u;
        }
    }
    if(!r->colt_pair || r->player->weapon.requested!=2)r->colt_pair_pending=0;
    if(!r->controller.inventory->health || !(r->player->runtime->player->motion.movement.flags&4))
        r->fire_pending_weapon=r->time_strike_empty_pending=r->colt_pair_pending=0;
    else if(r->buffer_fire && (pressed&1) && r->player->weapon.requested>=1 && r->player->weapon.requested<=10){
        r->fire_pending_weapon=r->player->weapon.requested;
        if(r->colt_pair && r->player->weapon.requested==2 && r->colt_pair_pending<=UINT_MAX-2)
            r->colt_pair_pending+=2;
    }
    r->updating=1;r->player->updating=1;
    r->controller.held=held;r->controller.pressed=pressed;
    memcpy(shots_before,game->shots,sizeof shots_before);
    result=ssa_combat_scope_run(r->combat,ops->combat,run,&c);
    for(i=0;i<10;++i){
        if(result>=0 && game->shots[i]!=shots_before[i])discrete_cooldown(r,i+1);
        r->shot_serial+=game->shots[i]-shots_before[i];
    }
    r->player->updating=0;r->updating=0;return result;
}
int ssa_weapon_runtime_step(SsaWeaponRuntime *r,SsaWeaponGame *game,uint16_t held,
    uint16_t pressed,const SsaWeaponRuntimeOps *ops) {
    uint16_t cooldowns[10];int result=step_once(r,game,held,pressed,ops);
    if(result<0 || !r->double_colt || (game->flags&1) || r->player->life_game.input_state==3 ||
       r->player->weapon.current!=2 || r->player->weapon.requested!=2 || r->object.y!=0x5000)return result;
    /* Two controller/animation phases per world tick only for dual Colts.
     * Feed the click edge once and retain the normal clock for other guns'
     * cooldowns. Presentation plays each hand's recoil at the original speed. */
    memcpy(cooldowns,r->controller.cooldown,sizeof cooldowns);
    if(ssa_weapon_runtime_animate(r,game->flags,game->ticks)<0)return -1;
    /* Do not replay a rejected sub-tick pulse in the second Colt phase.
     * Retain raw held input otherwise; synthesized pending fire is local. */
    if((pressed&1) && !(r->controller.pressed&1))held&=(uint16_t)~1u;
    result=step_once(r,game,held,0,ops);
    memcpy(r->controller.cooldown,cooldowns,sizeof cooldowns);
    return result;
}
int ssa_weapon_runtime_animate(SsaWeaponRuntime *r,uint16_t flags,unsigned ticks) {
    if(!idle(r) || ticks>255) return -1;
    if(r->alternate_shotgun && r->shotgun_animating && r->player->weapon.current==3 &&
       (r->object.animation==12 || r->object.animation==22)){
        unsigned drawable,count,position;uint16_t idle_frame;
        if((flags&1) && r->object.type==2)return 0;
        drawable=r->animations->lengths[r->object.animation]-1u;
        if(!drawable)return -1;
        idle_frame=r->animations->words[r->animations->offsets[2]]&0x3fff;
        count=drawable+(unsigned)((r->animations->words[r->animations->offsets[r->object.animation]+drawable-1]&0x3fff)!=idle_frame);
        r->shotgun_elapsed=r->shotgun_elapsed+ticks>105?105:r->shotgun_elapsed+ticks;
        position=(r->shotgun_elapsed?r->shotgun_elapsed-1:0)*count/105;
        /* Include idle as the final timed slot, without ending the controller's
         * firing state early. The last-shell sequence already ends on idle.
         * Keep a valid sequence index if the option is disabled mid-cycle. */
        r->object.frame_index=(uint16_t)(position<drawable?position:drawable-1);r->object.elapsed=0;
        r->object.done=(uint8_t)(r->shotgun_elapsed==105);
        if(position==drawable){r->object.frame=(uint16_t)((r->object.frame&0xc000)|idle_frame);return 0;}
        return ssa_weapon_animation_resolve(&r->object,r->animations)<0?-1:0;
    }
    if(r->shotgun_animating){
        if(r->player->weapon.current==3)r->object.period=r->rules->period[2];
        r->shotgun_animating=r->shotgun_elapsed=0;
    }
    return ssa_weapon_animation_step(&r->object,r->animations,flags,ticks)<0 ? -1 : 0;
}
