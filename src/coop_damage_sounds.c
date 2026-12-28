#include "coop_internal.h"

void ssa_coop_damage_cue(void *context,unsigned player,uint32_t value,int32_t x,int32_t y,int32_t z){
    SsaCoopDamageSounds *b=context;if(!b || b->error)return;
    if(b->players<1 || b->players>SSA_MAX_PLAYERS || player>=b->players ||
       (value!=15 && value!=16 && value!=0x80000009u && value!=0x40000009u) ||
       b->count>=SSA_COOP_DAMAGE_SOUND_CAPACITY){b->error=1;return;}
    b->cues[b->count++]=(SsaCoopDamageCue){player,value,{x,y,z}};
}
void ssa_coop_damage_sound(SsaNativeGame *g,unsigned player,uint32_t value){
    if(!g || !g->combat.coop_damage_cue)return;
    if(player>=g->player_count || player>=SSA_MAX_PLAYERS){
        g->combat.coop_damage_cue(g->combat.coop_damage_context,SSA_MAX_PLAYERS,value,0,0,0);return;}
    const SsaBody *b=&g->players[player].entity.body;
    g->combat.coop_damage_cue(g->combat.coop_damage_context,player,value,b->x,b->y,b->z);
}
