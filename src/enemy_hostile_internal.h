#ifndef SSA_ENEMY_HOSTILE_INTERNAL_H
#define SSA_ENEMY_HOSTILE_INTERNAL_H
#include "ssa/entity_runtime.h"

/* PC conversion policy. Use canonical health and the active pool, never stale
 * navigation pointers. The distance is between body centers in3D, at1/256-unit
 * precision; differences/squares fit64bits even across the full coordinate
 * range. Equal distances retain active order with no player/type preference. */
static inline int ssa_enemy_hostile_target(SsaEntityRuntime *r,SsaEntity *source,SsaEntity **out)
{
    SsaScriptSpawn *s=r->combat->spawn;SsaEntity *best=NULL;uint64_t distance=UINT64_MAX;
    unsigned i,j;
    for(i=0;i<s->pool.active_count;++i){
        unsigned slot=s->pool.active_slots[i];SsaEntity *e;
        int living=0;int64_t dx,dy,dz;uint64_t squared;
        if(slot>=100 || !s->pool.occupied[slot] || s->pool.positions[slot]!=i)return -1;
        e=r->entities[slot];if(!e || e->owner!=s->world)return -1;
        if(e==source || (e->body.flags&0x20))continue;
        if(e->body.flags&0x10){
            for(j=0;j<r->combat->player_count;++j)if(e==&r->players[j]->runtime->player->entity){
                SsaPlayerSpawn *p=r->players[j]->runtime->player;
                living=p->inventory.health>0 && (p->motion.movement.flags&4);break;
            }
        }else if(e->type>=0xcd && e->type<=0xd8 && s->actors[slot].owned &&
                 ((source->body.flags|e->body.flags)&0x400))
            living=s->actors[slot].activation.health>0;
        if(!living)continue;
        dx=((int64_t)e->body.x-source->body.x)/256;
        dy=((int64_t)e->body.y-source->body.y)/256;
        dz=((int64_t)e->body.z+e->body.height/2-source->body.z-source->body.height/2)/256;
        squared=(uint64_t)(dx*dx)+(uint64_t)(dy*dy)+(uint64_t)(dz*dz);
        if(squared<distance){distance=squared;best=e;}
    }
    *out=best;return 0;
}
static inline int ssa_enemy_converted_select(SsaEntityRuntime *r,SsaEntity *e,SsaEnemyNavigation *n,SsaEntity **target)
{
    if(!r->nearest_converted || e->type<0xcd || e->type>0xd8 ||
       (e->body.flags&0x20))
        return 0;
    if(ssa_enemy_hostile_target(r,e,target)<0)return -1;
    if(n->target!=*target){n->phase=0;n->navigation_flags&=UINT8_C(0xfe);}
    n->target=*target;n->target_timer=600;
    return 1;
}
#endif
