#ifndef SSA_WEAPON_SWITCH_H
#define SSA_WEAPON_SWITCH_H
#include "ssa/weapon_runtime.h"
/* Commit a validated ordinary weapon request. Enhanced Colt hand changes are
 * handled by the existing alternate controller before this ordinary path. */
static inline void ssa_weapon_switch_request(SsaWeaponRuntime *runtime,unsigned weapon)
{
    SsaWeaponControl *control=&runtime->player->weapon;
    control->requested=(uint16_t)weapon;
    if(runtime->finish_fire_before_switch && weapon==control->current && (control->flags&0x400)){
        control->flags&=~0x2100u;runtime->switch_wait=0;
    }else control->flags|=0x2100;
}
#endif
