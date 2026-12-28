/* Original ROM walking cues only; independent from authored PCM enablement. */
static void footsteps_stop(SsaCoopSession *s){
    if(s->music)for(unsigned i=0;i<s->game->player_count;++i)
        ssa_audio_source(&s->music->mixer,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,32+i,NULL);
}
static void footsteps_tick(SsaCoopSession *s,const SsaCoopFootsteps *steps){
    if(!s->music || !s->footsteps_enabled || s->footsteps_error)return;
    if(sounds_listen(s)!=1)goto fail;
    for(unsigned i=0;i<s->game->player_count;++i)if(steps->song[i]){
        SsaAudioPoint point={steps->x[i],steps->y[i],steps->z[i]};
        /* Match existing PC remote-player source routing/falloff; observer is
         * centered. Numeric source identities never borrow entity storage. */
        if(ssa_audio_source(&s->music->mixer,i==s->observer?SSA_AUDIO_SOURCE_PLAY:SSA_AUDIO_SOURCE_ENEMY_PLAY,
                           steps->song[i],32+i,i==s->observer?NULL:&point)<0)goto fail;
        ++s->footsteps_emitted;
    }
    return;
fail:footsteps_stop(s);s->footsteps_error=1;
}
int ssa_coop_session_footsteps_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->footsteps_error)))return -1;
    if(!enabled)footsteps_stop(s);
    s->footsteps_enabled=enabled;return 1;
}
