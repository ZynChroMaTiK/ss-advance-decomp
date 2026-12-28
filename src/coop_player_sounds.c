#include "coop_internal.h"

void ssa_coop_player_sound(SsaNativeGame *g,unsigned player,unsigned song,unsigned stop){
    if(!g || !g->coop_player_sounds)return;
    SsaCoopPlayerSounds *out=g->coop_player_sounds;
    if(player>=g->player_count || song>=SSA_AUDIO_SONGS || stop>1 || out->count>=SSA_COOP_PLAYER_SOUND_CAPACITY){out->error=1;return;}
    const SsaBody *body=&g->players[player].entity.body;
    out->cues[out->count++]=(SsaCoopPlayerSound){player,song,stop,{body->x,body->y,body->z}};
}
