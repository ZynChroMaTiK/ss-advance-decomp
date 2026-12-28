/* Stationary world snapshots, like native particle play_at; never follow a
 * shooter or reused projectile slot. One key owns all this consumer's tails. */
static const uint64_t effect_sounds_token=UINT64_C(0xF353460000000000);
static void effect_sounds_stop(SsaCoopSession *s){
    if(s->music)ssa_audio_source(&s->music->mixer,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,effect_sounds_token,NULL);
}
static void effect_sounds_tick(SsaCoopSession *s,const SsaCoopEffectSounds *b){
    if(s->effect_sounds_error)return;
    if(b->error || b->count>SSA_COOP_EFFECT_SOUND_CAPACITY || b->impact.updating)goto fail;
    for(unsigned i=0;i<b->count;++i){unsigned song=b->cues[i].song;
        if(song!=0x1e && (song<0x22 || song>0x27) && song!=0x64)goto fail;}
    s->effect_impact=b->impact;
    if(!s->music || !s->effect_sounds_enabled)return;
    if(sounds_listen(s)!=1)goto fail;
    for(unsigned i=0;i<b->count;++i){const SsaCoopEffectCue *c=&b->cues[i];
        if(ssa_audio_source(&s->music->mixer,SSA_AUDIO_SOURCE_PLAY,c->song,effect_sounds_token,&c->point)<0)goto fail;
        ++s->effect_sounds_emitted;
    }return;
fail:effect_sounds_stop(s);s->effect_sounds_error=1;
}
int ssa_coop_session_effect_sounds_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->effect_sounds_error)))return -1;
    if(!enabled)effect_sounds_stop(s);
    s->effect_sounds_enabled=enabled;return 1;
}
