/* Authored campaign PCM only. No native gameplay callback or world mutation. */
static const uint64_t sounds_token=UINT64_C(0xF353410000000000);
static int sounds_listen(SsaCoopSession *s){
    SsaNativeGame *g=s->game;const SsaPlayerSpawn *observer=&g->players[s->observer];int32_t sine,cosine;
    SsaAudioListener listener={{observer->entity.body.x,observer->entity.body.y,g->player.camera.eye_z},0,0};
    ssa_sincos(&g->math,observer->motion.movement.heading,&sine,&cosine);
    listener.right_x=cosine;listener.right_y=-sine;
    return ssa_audio_listen(&s->music->mixer,&listener);
}
static void sounds_stop(SsaCoopSession *s){
    if(s->music)for(unsigned i=0;i<80;++i)
        ssa_audio_source(&s->music->mixer,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,sounds_token+i,NULL);
}
static void sounds_tick(SsaCoopSession *s){
    const SsaCampaignPreview *c=&s->preview.campaign;SsaNativeGame *g=s->game;
    uint64_t fired=g->custom.events_fired,fresh=fired&~s->sounds_seen;
    const SsaPlayerSpawn *observer=&g->players[s->observer];
    SsaAudio *m=s->sounds_enabled && !s->sounds_error && s->music?&s->music->mixer:NULL;
    if(!c->campaign_sounds)return;
    s->sounds_seen=fired;
    if(m && sounds_listen(s)!=1)goto fail;
    for(unsigned i=0;i<64;++i)if(m && (fresh&(UINT64_C(1)<<i)) && c->sound_events[s->map][i]){
        const SsaPcm *pcm=&c->sounds.sounds[c->sound_events[s->map][i]-1];
        SsaAudioPoint point={observer->entity.body.x,observer->entity.body.y,observer->entity.body.z};
        if(ssa_audio_pcm(m,pcm,sounds_token+16+i,(pcm->flags&4)?NULL:&point,0)<0)goto fail;
    }
    for(unsigned i=0;i<c->emitter_counts[s->map];++i){const SsaAmbientEmitter *e=&c->emitters[s->map][i];unsigned bit=1u<<i;
        if(e->stop!=65535 && (fired&(UINT64_C(1)<<e->stop))){
            s->emitters_stopped|=bit;
            if(m)ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,sounds_token+i,NULL);
            continue;
        }
        if((s->emitters_stopped&bit) || (e->start!=65535 && !(fired&(UINT64_C(1)<<e->start))))continue;
        int64_t dx=((int64_t)observer->entity.body.x-(int32_t)e->x*65536)/256;
        int64_t dy=((int64_t)observer->entity.body.y-(int32_t)e->y*65536)/256;
        int64_t dz=((int64_t)g->player.camera.eye_z-(int32_t)e->z*65536)/256;
        if(dx*dx+dy*dy+dz*dz>=(int64_t)e->radius*e->radius*65536){
            if(m)ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,sounds_token+i,NULL);
            if(!e->loop)s->emitters_started|=bit;
            continue;
        }
        if(e->loop || !(s->emitters_started&bit)){
            SsaAudioPoint point={(int32_t)e->x*65536,(int32_t)e->y*65536,(int32_t)e->z*65536};
            if(m && ssa_audio_pcm(m,&c->sounds.sounds[e->sound],sounds_token+i,&point,e->radius)<0)goto fail;
            s->emitters_started|=bit;
        }
    }
    return;
fail:
    /* A presentation failure must not turn a committed gameplay tick into a
     * retryable rejection. Stop this consumer and expose the error separately. */
    sounds_stop(s);s->sounds_error=1;
}
int ssa_coop_session_sounds_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->sounds_error)))return -1;
    if(!enabled)sounds_stop(s);
    s->sounds_enabled=enabled;return 1;
}
int ssa_coop_session_sounds_info(const SsaCoopSession *s,SsaCoopSoundInfo *out){
    SsaCoopSoundInfo info={0};
    if(!out || !idle(s))return -1;
    info.generation=s->generation;info.tick=s->game->frame_game.counter;
    info.enabled=s->sounds_enabled;info.error=s->sounds_error;info.events_seen=s->sounds_seen;
    info.emitters_started=s->emitters_started;info.emitters_stopped=s->emitters_stopped;
    info.footsteps_enabled=s->footsteps_enabled;info.footsteps_error=s->footsteps_error;info.footsteps_emitted=s->footsteps_emitted;
    info.player_sounds_enabled=s->player_sounds_enabled;info.player_sounds_error=s->player_sounds_error;info.player_sounds_emitted=s->player_sounds_emitted;
    info.enemy_sounds_enabled=s->enemy_sounds_enabled;info.enemy_sounds_error=s->enemy_sounds_error;info.enemy_sounds_emitted=s->enemy_sounds_emitted;
    info.mover_sounds_enabled=s->mover_sounds_enabled;info.mover_sounds_error=s->mover_sounds_error;info.mover_sounds_emitted=s->mover_sounds_emitted;
    info.damage_sounds_enabled=s->damage_sounds_enabled;info.damage_sounds_error=s->damage_sounds_error;info.damage_sounds_emitted=s->damage_sounds_emitted;
    info.effect_sounds_enabled=s->effect_sounds_enabled;info.effect_sounds_error=s->effect_sounds_error;info.effect_sounds_emitted=s->effect_sounds_emitted;
    *out=info;return 1;
}
