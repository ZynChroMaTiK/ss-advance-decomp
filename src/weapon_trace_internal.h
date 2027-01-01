#ifndef SSA_WEAPON_TRACE_INTERNAL_H
#define SSA_WEAPON_TRACE_INTERNAL_H
#include "ssa/weapon_hit.h"

/* Keep the original block walk, but allow PC sight lines to intersect
 * geometry and actors from their true origin even on a block boundary. */
int ssa_weapon_trace_line(SsaWeaponAim *,int32_t x,int32_t y,int32_t ex,int32_t ey,
    SsaRayPredicate,void *,int centered);
int ssa_weapon_aim_centered(SsaWeaponAim *,SsaEntity *,int32_t z,uint16_t heading,
    int32_t range,int32_t *slope);
int ssa_weapon_hit_line(SsaWeaponAim *,SsaEntity *,uint16_t heading,int32_t z,
    int32_t slope,SsaWeaponHit *,int exact,int centered);
#endif
