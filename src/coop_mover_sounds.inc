static const uint64_t mover_sounds_token=UINT64_C(0xF353440000000000);
static int mover_sound_send(SsaCoopSession *s,unsigned i,unsigned song,SsaAudioSourceCommand command,const SsaAudioPoint *p){
    return ssa_audio_source(&s->music->mixer,command,song,mover_sounds_token+i,p);
}
static void mover_sounds_stop(SsaCoopSession *s){
    if(s->music)for(unsigned i=0;i<25;++i)mover_sound_send(s,i,SSA_AUDIO_SONGS,SSA_AUDIO_SOURCE_STOP,NULL);
}
static void mover_sounds_tick(SsaCoopSession *s,const SsaCoopMoverSounds *b){
    unsigned audible=s->music && s->mover_sounds_enabled;
    if(s->mover_sounds_error)return;
    if(b->error || b->count>SSA_COOP_MOVER_SOUND_CAPACITY || b->movers>25 ||
       b->movers!=s->game->level_runtime.movers.count || (b->movers && !b->count))goto fail;
    uint32_t allowed=(1u<<b->movers)-1;
    for(unsigned n=0;n<b->count;++n)if(b->snapshots[n].active&~allowed)goto fail;
    if(audible && sounds_listen(s)!=1)goto fail;
    for(unsigned n=0;n<b->count;++n){const SsaCoopMoverSound *v=&b->snapshots[n];
        for(unsigned i=0;i<b->movers;++i){unsigned bit=1u<<i;
            if(audible){
                if(v->active&bit){
                    if(mover_sound_send(s,i,0x67,SSA_AUDIO_SOURCE_LOOP,&v->points[i])<0)goto fail;
                }else if(s->mover_sound_active&bit){
                    if(mover_sound_send(s,i,0x67,SSA_AUDIO_SOURCE_STOP,NULL)<0 ||
                       mover_sound_send(s,i,0x68,SSA_AUDIO_SOURCE_PLAY,&v->points[i])<0)goto fail;
                    ++s->mover_sounds_emitted;
                }
            }
        }
        s->mover_sound_active=v->active;
    }
    return;
fail:mover_sounds_stop(s);s->mover_sounds_error=1;
}
int ssa_coop_session_mover_sounds_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->mover_sounds_error)))return -1;
    if(!enabled)mover_sounds_stop(s);
    s->mover_sounds_enabled=enabled;return 1;
}
