#ifndef SSA_CUSTOM_LEVEL_H
#define SSA_CUSTOM_LEVEL_H
#include <stdint.h>
enum { SSA_CUSTOM_ACTORS=64, SSA_CUSTOM_TEXT=2048, SSA_CUSTOM_SKY=640*120, SSA_CUSTOM_MOVERS=25 };
/* Declarative, bounded campaign content. Original actor controllers remain the
 * authority for combat; these conditions only schedule their first appearance. */
typedef struct SsaCustomActor {
    int16_t x,y;
    uint16_t type,heading,sector,kills,delay,reserved;
} SsaCustomActor;
typedef struct SsaCustomMover {
    uint16_t sector,kind,speed,wait,radius;
    int16_t lower,upper,x,y;
} SsaCustomMover;
typedef struct SsaCustomSwitch {
    uint16_t line,off_texture,on_texture;
    uint32_t movers;
} SsaCustomSwitch;
typedef struct SsaCustomTeleport {
    uint16_t sector,heading;
    int16_t x,y;
} SsaCustomTeleport;
typedef struct SsaCustomEvent {
    int16_t min_x,min_y,max_x,max_y;
    uint16_t region,switches,delay;
    uint32_t movers;
    uint64_t all_events,any_events;
} SsaCustomEvent;
typedef struct SsaCustomLevel {
    unsigned enabled,count,sky,loadout,exit_ankh;
    unsigned architecture;
    uint8_t surfaces[2048]; /* Wide maps admit 2047; ordinary sector-tree maps retain 512. */
    uint16_t weapons,selected,health,armor,ammo[10];
    char title[64],tactical[SSA_CUSTOM_TEXT],strategic[SSA_CUSTOM_TEXT];
    SsaCustomActor actors[SSA_CUSTOM_ACTORS];
    uint8_t sky_pixels[SSA_CUSTOM_SKY];
    unsigned mover_count;
    SsaCustomMover movers[SSA_CUSTOM_MOVERS];
    unsigned mover_wait[SSA_CUSTOM_MOVERS];
    unsigned switch_count;
    SsaCustomSwitch switches[16];
    uint16_t actor_switch[SSA_CUSTOM_ACTORS]; /* 0=none, otherwise index+1. */
    unsigned switches_on,controlled_movers,unlocked_movers;
    unsigned teleport_count,teleport_cooldown;
    SsaCustomTeleport teleports[16];
    unsigned event_count;
    SsaCustomEvent events[64];
    uint16_t actor_event[SSA_CUSTOM_ACTORS];
    unsigned boss_actor; /* 0=legacy/unbound, otherwise the sole boss actor index+1. */
    uint64_t boss_members[2]; /* Authored non-boss enemies in each one-shot phase. */
    unsigned boss_armed; /* Runtime phase bits; never serialized. */
    uint64_t events_fired;
    unsigned event_armed[64];
    /* Per-level runtime state, never serialized into source content. */
    unsigned first_slot,ticks,activated[SSA_CUSTOM_ACTORS];
    unsigned armed_at[SSA_CUSTOM_ACTORS],ankh_collected;
    unsigned defeated[SSA_CUSTOM_ACTORS];
} SsaCustomLevel;
#endif
