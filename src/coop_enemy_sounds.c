#include "coop_internal.h"

SsaAudioPoint ssa_coop_enemy_sound_point(const SsaEntity *e){
    int64_t z=(int64_t)e->body.z+e->body.height/2;
    return (SsaAudioPoint){e->body.x,e->body.y,z>INT32_MAX?INT32_MAX:z<INT32_MIN?INT32_MIN:(int32_t)z};
}
void ssa_coop_enemy_sound(SsaNativeGame *g,const SsaEntity *e,unsigned song,unsigned stop){
    SsaCoopEnemySounds *b=g?g->coop_enemy_sounds:NULL;
    if(!b || b->error)return;
    if(!e || song>=SSA_AUDIO_SONGS || stop>1 || (!g->coop_original && g->custom.count>64) ||
       g->custom.first_slot>100 || g->custom.count>100-g->custom.first_slot)goto fail;
    for(unsigned i=0;i<ssa_coop_actor_count(g);++i){unsigned slot=ssa_coop_actor_slot(g,i);
        if(e!=&g->spawn.actors[slot].entity)continue;
        if(!g->spawn.actors[slot].owned || ssa_coop_actor_retired(g,i) || !ssa_coop_enemy_type(e->type))goto fail;
        /* Native PC world-sync owns these distance-controlled loops. */
        if((e->type==0xcd && song==0x3a) || (e->type==0xce && song==0x4e))return;
        if(b->count>=SSA_COOP_ENEMY_SOUND_CAPACITY)goto fail;
        b->cues[b->count++]=(SsaCoopEnemySound){i,song,stop,ssa_coop_enemy_sound_point(e),
            g->coop_original?g->coop_original_actor_generation[slot]:0};return;
    }
fail:b->error=1;
}
