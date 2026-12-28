/* Authored enemies have one lifetime; original scripts may reuse pool slots. */
static const uint64_t enemy_sounds_token=UINT64_C(0xF353430000000000);
static const unsigned enemy_loop_songs[5]={0x3a,0x3d,0x4e,0x51,0x5f};
static unsigned enemy_sound_bit(unsigned song){
    for(unsigned i=0;i<5;++i)if(song==enemy_loop_songs[i])return 1u<<i;
    return 0;
}
static int enemy_sound_send(SsaCoopSession *s,unsigned actor,unsigned song,SsaAudioSourceCommand command,const SsaAudioPoint *p){
    return ssa_audio_source(&s->music->mixer,command,song,enemy_sounds_token+actor+
        (s->game->coop_original?(uint64_t)s->enemy_sound_generations[actor]*100:0),p);
}
static void enemy_sounds_stop(SsaCoopSession *s){
    if(s->music)for(unsigned i=0;i<(s->game->coop_original?100u:64u);++i)enemy_sound_send(s,i,SSA_AUDIO_SONGS,SSA_AUDIO_SOURCE_STOP,NULL);
}
static int enemy_sound_generation(SsaCoopSession *s,unsigned i,uint32_t generation,unsigned audible){
    if(!s->game->coop_original || s->enemy_sound_generations[i]==generation)return 1;
    if(audible && enemy_sound_send(s,i,0,SSA_AUDIO_SOURCE_RETIRE,NULL)<0)return 0;
    s->enemy_sound_loops[i]=0;s->enemy_sound_generations[i]=generation;return 1;
}
static void enemy_sounds_tick(SsaCoopSession *s,const SsaCoopEnemySounds *batch){
    SsaNativeGame *g=s->game;
    unsigned audible=s->music && s->enemy_sounds_enabled;
    if(s->enemy_sounds_error)return;
    if(batch->error || batch->count>SSA_COOP_ENEMY_SOUND_CAPACITY || (!g->coop_original && g->custom.count>64) ||
       g->custom.first_slot>100 || g->custom.count>100-g->custom.first_slot || (audible && sounds_listen(s)!=1))goto fail;
    for(unsigned n=0;n<batch->count;++n){const SsaCoopEnemySound *cue=&batch->cues[n];
        unsigned i=cue->actor,song=cue->song,bit=enemy_sound_bit(song);
        if(i>=ssa_coop_actor_count(g) || song>=SSA_AUDIO_SONGS || cue->stop>1)goto fail;
        /* Cues before and after script allocation can belong to different
         * lifetimes in the same slot and tick. Preserve capture order. */
        if(!enemy_sound_generation(s,i,cue->generation,audible))goto fail;
        if(cue->stop)s->enemy_sound_loops[i]&=(uint8_t)~bit;
        else s->enemy_sound_loops[i]|=(uint8_t)bit;
        if(audible){
            if(enemy_sound_send(s,i,song,cue->stop?SSA_AUDIO_SOURCE_STOP:bit?SSA_AUDIO_SOURCE_ENEMY_LOOP:SSA_AUDIO_SOURCE_ENEMY_PLAY,&cue->point)<0)goto fail;
            if(!cue->stop)++s->enemy_sounds_emitted;
        }
    }
    for(unsigned i=0;i<ssa_coop_actor_count(g);++i){unsigned slot=ssa_coop_actor_slot(g,i);
        const SsaScriptActor *a=&g->spawn.actors[slot];
        if(!enemy_sound_generation(s,i,g->coop_original_actor_generation[slot],audible))goto fail;
        if(ssa_coop_actor_retired(g,i) || !a->owned || !ssa_coop_enemy_type(a->entity.type)){
            /* Like native RETIRE, stop loops and freeze one-shot tails. Keep
             * their private source keys so disabling also stops those tails. */
            if(audible)for(unsigned j=0;j<5;++j)
                if(enemy_sound_send(s,i,enemy_loop_songs[j],SSA_AUDIO_SOURCE_STOP,NULL)<0)goto fail;
            s->enemy_sound_loops[i]=0;continue;
        }
        unsigned before=s->enemy_sound_loops[i];
        if(a->entity.type==0xcd || a->entity.type==0xce){
            unsigned cd=a->entity.type==0xcd,bit=cd?1u:4u;
            const SsaEnemyNavigation *nav=cd?&g->game.owned_cd[slot].navigation:&g->enemies.navigation[slot];
            unsigned active=cd?(g->game.owned_cd[slot].active && !g->game.owned_cd[slot].controller.destroy_requested):
                (g->enemies.active[slot] && !g->enemies.controllers[slot].destroy_requested);
            int distance=nav->distance<32768?(int)nav->distance:(int)nav->distance-65536;
            unsigned loop=active && nav->phase==2 && distance && distance<=((cd?4095:1599)+(!!(before&bit))) &&
                a->activation.state!=(cd?2u:3u);
            s->enemy_sound_loops[i]=(uint8_t)((before&~bit)|(loop?bit:0));
        }
        if(audible){SsaAudioPoint point=ssa_coop_enemy_sound_point(&a->entity);
            if(enemy_sound_send(s,i,0,SSA_AUDIO_SOURCE_MOVE,&point)<0)goto fail;
            for(unsigned j=0;j<5;++j){unsigned bit=1u<<j;
                if((s->enemy_sound_loops[i]&bit) && (s->enemy_sounds_resume ||
                   (a->entity.type==0xcd && bit==1) || (a->entity.type==0xce && bit==4))){
                    if(enemy_sound_send(s,i,enemy_loop_songs[j],SSA_AUDIO_SOURCE_ENEMY_LOOP,&point)<0)goto fail;
                }else if((before&bit) && !(s->enemy_sound_loops[i]&bit) &&
                         enemy_sound_send(s,i,enemy_loop_songs[j],SSA_AUDIO_SOURCE_STOP,NULL)<0)goto fail;
            }
        }
    }
    if(audible)s->enemy_sounds_resume=0;
    return;
fail:enemy_sounds_stop(s);s->enemy_sounds_error=1;
}
int ssa_coop_session_enemy_sounds_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->enemy_sounds_error)))return -1;
    if(!enabled){enemy_sounds_stop(s);s->enemy_sounds_resume=0;}
    else if(!s->enemy_sounds_enabled)s->enemy_sounds_resume=1;
    s->enemy_sounds_enabled=enabled;return 1;
}
