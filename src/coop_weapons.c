#include "native_player_access.h"
#include "coop_internal.h"
#include "ssa/weapon_switch.h"
#include "ssa/coop_preview.h"
#include <string.h>

static int event(void *v,const SsaWeaponRuntime *r,SsaWeaponEvent *e){
    if(e->kind==SSA_WEAPON_REQUEST &&
       ((r->player->weapon.current==8 && (uint32_t)e->args[0]==0x80000009u) ||
        (r->player->weapon.current==9 && (uint32_t)e->args[0]==0x40000009u))){
        ssa_coop_damage_sound(v,r->player->runtime->player->entity.player_index,(uint32_t)e->args[0]);e->result=0;return 0;}
    if(e->kind!=SSA_WEAPON_SOUND_PLAY && e->kind!=SSA_WEAPON_SOUND_STOP &&
       !(e->kind==SSA_WEAPON_PARTICLE && e->args[0]>=8 && e->args[0]<=12))return -1;
    SsaNativeGame *g=v;
    if(e->kind==SSA_WEAPON_PARTICLE && e->args[0]==8 && (g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS))ssa_coop_alternate_shot(g,r);
    if(e->kind==SSA_WEAPON_PARTICLE && r==&g->weapon && g->coop_visuals.enabled)
        ssa_coop_effect_particle(g,(unsigned)e->args[0],e->args[1],e->args[2],e->args[3]);
    if(e->kind==SSA_WEAPON_SOUND_PLAY || e->kind==SSA_WEAPON_SOUND_STOP)
        ssa_coop_player_sound(v,r->player->runtime->player->entity.player_index,(unsigned)e->args[0],e->kind==SSA_WEAPON_SOUND_STOP);
    e->result=0;return 0;
}
static int combat(void *v,const SsaCombatRuntime *r,const SsaCombatDamageTarget *t,enum SsaCombatDamageEvent e,uint32_t a,uint32_t b)
{(void)v;(void)r;(void)t;(void)e;(void)a;(void)b;return -1;}
static int impact(void *v,const SsaWeaponRuntime *r,const SsaWeaponHit *h)
{ssa_coop_effect_impact(v,r,h);return 0;}
static const SsaCombatRuntimeOps combat_ops={combat,NULL};
static const SsaWeaponRuntimeOps ops={&combat_ops,event,impact,NULL};
static SsaWeaponGame frame(const SsaNativeGame *g,unsigned i){
    SsaWeaponGame f={0};f.frame=g->frame_game.counter+1;f.flags=(uint16_t)g->frame_game.flags;
    f.ticks=1;f.players=(uint8_t)g->player_count;f.motion_index=(uint8_t)i;return f;
}
static int has_weapons(const SsaNativeGame *g){
    if(g->coop_original)return 1;
    for(unsigned i=0;i<ssa_coop_actor_count(g);++i){unsigned type=g->custom.actors[i].type;
        if(type<64){unsigned animation=g->definitions.thing[type].animation;
            if(animation>=0x20 && animation<=0x29 && animation!=0x24)return 1;}}
    return 0;
}
int ssa_coop_weapons_valid(const SsaNativeGame *g,unsigned selection,unsigned attacks){
    if(g->coop_weapon_controls>1)return 0;
    if(!selection && !g->coop_weapon_controls && !attacks && !has_weapons(g))return 1;
    unsigned remaining=0;
    for(unsigned i=0;i<ssa_coop_actor_count(g);++i){const SsaScriptActor *a=&g->spawn.actors[ssa_coop_actor_slot(g,i)];
        if(!ssa_coop_actor_retired(g,i) && a->owned && a->animation>=0x20 && a->animation<=0x29)++remaining;
    }
    for(unsigned i=0;i<g->player_count;++i){const SsaWeaponRuntime *r=ssa_native_player_weapon_const(g,i);
        SsaWeaponGame f=frame(g,i);
        const SsaAlternateWeapons *alt=ssa_native_player_alternates_const(g,i);
        unsigned enhanced=(g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS)!=0;
        if(alt->enabled!=enhanced || r->alternate_shotgun!=enhanced ||
           (!enhanced && (r->double_colt || r->colt_pair_pending || r->shotgun_animating)))return 0;
        if(r->player!=(ssa_native_player_gameplay_const(g,i)) || r->combat!=&g->combat ||
           !((attacks&(1u<<i))?ssa_weapon_runtime_prion_ready(r,&f,&ops,g->coop_projectile_controls,g->coop_prion_controls):ssa_weapon_runtime_passive_ready(r,&f,&ops)) ||
           (g->coop_original?0:remaining)+g->players[i].inventory.pending_count>SSA_PENDING_WEAPON_CAPACITY)return 0;
    }return 1;
}
void ssa_coop_weapons_select(SsaNativeGame *g,const unsigned *selections){
    for(unsigned i=0;i<g->player_count;++i)if(selections[i]){
        SsaWeaponRuntime *r=ssa_native_player_weapon(g,i);SsaWeaponControl *w=&r->player->weapon;
        /* The caller checked ownership/ammo/input gates and all bindings before
         * mutation. Match ordinary direct selection without observer HUD state. */
        ssa_weapon_switch_request(r,selections[i]);
        g->players[i].motion.movement.weapon_flags=w->flags;
        g->coop_weapon_controls=1;
    }
}
int ssa_coop_weapons_tick(SsaNativeGame *g,const SsaCoopMoveCommand *commands){
    if(!g->coop_weapon_controls && !g->coop_weapon_attacks && !has_weapons(g))return 0;
    SsaCombatDamage saved=g->damage;
    SsaWeaponRuntimeOps active_ops=ops;active_ops.context=g;
    for(unsigned i=0;i<g->player_count;++i){SsaWeaponGame f=frame(g,i);SsaWeaponRuntime *r=ssa_native_player_weapon(g,i);
        if(g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS)
            ssa_coop_alternate_before(g,i,commands[i].reload_pressed,commands[i].controls_enabled);
        /* Preserve the established passive fatal-tick phase for slots that
         * never admitted attacks. A dead shooter cannot commit another shot. */
        if(g->players[i].inventory.health<=0 && (g->coop_player_lifecycle || (g->coop_weapon_attacks&(1u<<i))))continue;
        /* Each living canonical player owns input and view gating. Preserve
         * real shared damage counters while restoring observer/source fields. */
        g->damage.local_player=(uint16_t)i;
        g->damage.frame_counter=f.frame;
        unsigned held=commands[i].controls_enabled?commands[i].fire_held:0;
        unsigned pressed=commands[i].controls_enabled?commands[i].fire_pressed:0;
        int result=ssa_weapon_runtime_step(r,&f,(uint16_t)held,(uint16_t)pressed,&active_ops);
        memcpy(saved.enemy_hits,g->damage.enemy_hits,sizeof saved.enemy_hits);
        memcpy(saved.enemy_kills,g->damage.enemy_kills,sizeof saved.enemy_kills);g->damage=saved;
        /* Special REQUEST is an original presentation flash, never a network
         * request here. Require the matching committed shot, then discard it. */
        if(result<0 || f.shots[7]+f.shots[8]>1 || f.request!=(f.shots[7]?0x80000009u:f.shots[8]?0x40000009u:0))return -1;
        for(unsigned j=0;j<10;++j){if(f.shots[j] && j>=5 && j!=7 && (!g->coop_projectile_controls || (j!=5 && j!=8 && j!=9 && !(j==6 && g->coop_prion_controls))))return -1;g->weapon_game.shots[j]+=f.shots[j];}
    }
    for(unsigned i=0;i<g->player_count;++i){
        /* Original HUD dispatch writes999 for the requested unlimited weapon.
         * Co-op has no HUD objects; apply that inventory rule to every slot. */
        unsigned requested=ssa_native_player_weapon(g,i)->player->weapon.requested;
        if(requested<=2)g->players[i].inventory.ammo[requested-1]=999;
        if(ssa_weapon_runtime_animate(ssa_native_player_weapon(g,i),(uint16_t)g->frame_game.flags,1)<0)return -1;
        if(g->coop_rules&SSA_ARENA_ENHANCED_WEAPONS)ssa_coop_alternate_after(g,i);
    }
    return 0;
}
