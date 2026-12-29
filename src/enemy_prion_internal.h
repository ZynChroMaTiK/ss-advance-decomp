#ifndef SSA_ENEMY_PRION_INTERNAL_H
#define SSA_ENEMY_PRION_INTERNAL_H
#include "ssa/script_spawn.h"
/* The same living-actor gate drives controllers and animations in both solo
 * and co-op. Old boss policies keep their original scheduling. */
static inline unsigned ssa_enemy_prion_fast(const SsaScriptActor *a,unsigned bosses){
    return a->owned && a->entity.type>=0xcd && a->entity.type<=(bosses?0xd8:0xd6) &&
        (a->entity.body.flags&0x400) && !(a->entity.body.flags&0x20) && a->activation.health>0;
}
#endif
