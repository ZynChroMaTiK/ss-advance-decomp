#ifndef SSA_COMBAT_RUNTIME_INTERNAL_H
#define SSA_COMBAT_RUNTIME_INTERNAL_H
#include "ssa/combat_runtime.h"
#include "ssa/enemy_balance.h"
/* A kamikaze's death sprite is the explosion itself. Clear old impulses as
 * well as new lethal-hit pushes, before movement and on proximity detonation.
 * Old package revisions retain their original simulation behavior. */
static inline int ssa_combat_stop_dying_kamikaze(const SsaCombatRuntime *r,SsaEntity *e,int health){
    if(r->damage->alternate_balance<SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD || r->arena_authority ||
       !e || e->type!=0xcd || (e->body.flags&0x10) || (health>0 && !(e->body.flags&0x20)))return 0;
    e->blast_x=e->blast_y=0;return 1;
}
/* Private synchronous composition interface. A scope exists only during run;
 * it owns combat, player and spawn update locks. It must never escape callback
 * storage or be exposed to presentation callbacks. World tracing can temporarily
 * take query_active, but must release it before applying hits/explosions. */
typedef struct SsaCombatScope SsaCombatScope;
static inline int ssa_combat_boss_projectile(const SsaCombatRuntime *r,
    const SsaEntity *projectile,const SsaEntity *owner)
{
    return r->boss_projectile_immunity && projectile && owner &&
        (owner->type==0xd7 || owner->type==0xd8) &&
        projectile->type>=0x64 && projectile->type<=0x6b;
}
int ssa_combat_scope_run(SsaCombatRuntime *, const SsaCombatRuntimeOps *,
    int (*run)(void *,SsaCombatScope *),void *);
int ssa_combat_scope_health(SsaCombatScope *,SsaEntity *,int16_t *);
int ssa_combat_scope_damage(SsaCombatScope *,SsaEntity *,const SsaEntity *,
    const SsaEntity *,uint32_t);
/* Player hitscan damage: Classic shotgun impulses share the original health
 * gates, apply only to movable enemies, and survive lethal hits except for
 * current-policy kamikazes whose death sprite is an explosion. */
int ssa_combat_scope_hitscan(SsaCombatScope *,SsaEntity *,const SsaEntity *,unsigned,uint32_t);
int ssa_combat_scope_melee(SsaCombatScope *,SsaEntity *,const SsaEntity *,uint32_t);
int ssa_combat_scope_explode(SsaCombatScope *,SsaEntity *,const SsaEntity *,
    const SsaEntity *,uint32_t,uint32_t,int);
#endif
