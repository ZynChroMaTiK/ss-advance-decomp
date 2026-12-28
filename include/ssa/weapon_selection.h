#ifndef SSA_WEAPON_SELECTION_H
#define SSA_WEAPON_SELECTION_H
#include <stdint.h>
#include "ssa/weapon_order.h"
/* Local selection decisions only. Sessions decide when to commit the result. */
typedef struct SsaWeaponSelection {
    unsigned available,dual,weapon,variant,previous,previous_variant;
} SsaWeaponSelection;
static inline int ssa_weapon_selection_available(const SsaWeaponSelection *s,unsigned weapon,unsigned variant)
{
    return weapon>=1 && weapon<=10 && variant<=1 && (s->available&(1u<<(weapon-1))) &&
        (!variant || (weapon==2 && s->dual));
}
static inline int ssa_weapon_selection_set(SsaWeaponSelection *s,unsigned weapon,unsigned variant)
{
    if(!ssa_weapon_selection_available(s,weapon,variant))return 0;
    s->weapon=weapon;s->variant=variant;return 1;
}
static inline int ssa_weapon_selection_direct(SsaWeaponSelection *s,unsigned weapon)
{
    unsigned variant=weapon==2 && s->dual && (s->weapon!=2 || !s->variant);
    return ssa_weapon_selection_set(s,weapon,variant);
}
static inline int ssa_weapon_selection_previous(SsaWeaponSelection *s)
{
    if(s->previous==s->weapon && s->previous_variant==s->variant)return 0;
    return ssa_weapon_selection_set(s,s->previous,s->previous_variant);
}
static inline int ssa_weapon_selection_cycle(SsaWeaponSelection *s,int steps)
{
    unsigned weapons[11],variants[11],count=0,current=0,found=0;
    int64_t magnitude=steps;
    if(!steps)return 0;
    for(unsigned i=0;i<10;++i){unsigned id=ssa_weapon_order_id(i);
        if(ssa_weapon_selection_available(s,id,0)){
            weapons[count]=id;variants[count++]=0;
            if(id==2 && s->dual){weapons[count]=2;variants[count++]=1;}
        }
    }
    if(!count)return 0;
    int direction=steps<0?-1:1;if(magnitude<0)magnitude=-magnitude;
    for(unsigned i=0;i<count;++i)if(weapons[i]==s->weapon && variants[i]==s->variant){current=i;found=1;break;}
    if(!found){unsigned rank=ssa_weapon_order_rank(s->weapon)*2+s->variant;
        if(direction>0){current=count-1;for(unsigned i=0;i<count;++i)
            if(ssa_weapon_order_rank(weapons[i])*2+variants[i]>rank){current=(i+count-1)%count;break;}}
        else{current=0;for(unsigned i=0;i<count;++i)
            if(ssa_weapon_order_rank(weapons[i])*2+variants[i]<rank)current=(i+1)%count;}
    }
    unsigned next=current,hops=(unsigned)((magnitude-1)%count)+1;
    for(unsigned i=0;i<hops;++i)next=direction>0?(next+1)%count:(next+count-1)%count;
    return found && next==current?0:ssa_weapon_selection_set(s,weapons[next],variants[next]);
}
/* History records completed living-player switches, never a respawn loadout. */
static inline int ssa_weapon_selection_changed(unsigned old_weapon,unsigned old_variant,
    unsigned weapon,unsigned variant,int old_health,int health)
{
    return old_health>0 && health>0 && old_weapon>=1 && old_weapon<=10 &&
        (old_weapon!=weapon || old_variant!=variant);
}
/* Wheel deltas and remainder are in Win32 wheel units, including high-resolution mice. */
static inline int ssa_weapon_wheel_steps(int *remainder,int delta)
{
    int64_t total=(int64_t)*remainder+delta;
    *remainder=(int)(total%120);return (int)(total/120);
}
#endif
