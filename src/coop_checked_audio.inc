/* The checked owner is the only reader of its session mixer. Device calls run
 * under the same reentry guard as the frame, load and transport callbacks. */
static int audio_attached(const SsaCoopChecked *c){
#ifdef _WIN32
    if(c->wave)return 1;
#endif
    return c->device!=NULL;
}
static int audio_configurable(const SsaCoopChecked *c){
    return c && !c->busy && (c->info.state==SSA_CHECKED_ADMITTING || c->info.state==SSA_CHECKED_INPUT);
}
int ssa_coop_checked_audio_levels(SsaCoopChecked *c,unsigned music,unsigned sounds){
    if(!audio_configurable(c) || !audio_attached(c) || c->info.state!=SSA_CHECKED_ADMITTING)return -1;
    return ssa_coop_session_levels(c->session,music,sounds);
}
static void audio_suspend(SsaCoopChecked *c){
    unsigned busy=c->busy;
    c->busy=1;
#ifdef _WIN32
    if(c->wave)(void)ssa_coop_win32_audio_suspend(c->wave);
#endif
    if(c->device)(void)ssa_coop_audio_device_suspend(c->device);
    c->busy=busy;
}
static void audio_pump(SsaCoopChecked *c){
    const SsaCoopSessionInfo *s=&c->info.current;
#ifdef _WIN32
    if(c->wave)(void)ssa_coop_win32_audio_pump(c->wave,c->session,s->generation,s->tick);
#endif
    if(c->device)(void)ssa_coop_audio_device_pump(c->device,c->session,s->generation,s->tick);
}
static int audio_release(SsaCoopChecked *c){
#ifdef _WIN32
    if(c->wave)return ssa_coop_win32_audio_close(&c->wave);
#endif
    return c->device?ssa_coop_audio_device_close(&c->device):1;
}
int ssa_coop_checked_audio_open_buffered(SsaCoopChecked *c,uint32_t gen,uint32_t tick,
                                unsigned rate,unsigned gain,const SsaCoopAudioSink *sink,unsigned buffers){
    if(!audio_configurable(c) || audio_attached(c) || gen!=c->info.current.generation ||
       tick!=c->info.current.tick || gain>100 || (rate!=8000 && rate!=44100 && rate!=48000) ||
       buffers<SSA_COOP_AUDIO_BUFFERS || buffers>SSA_COOP_AUDIO_BUFFER_LIMIT)return -1;
    SsaCoopSession *s=c->session;
    int result=-1;
    c->busy=1;
    if(ssa_coop_session_gameplay_music_start(s,gen,tick,rate,NULL)!=1)goto done;
    if(ssa_coop_session_sounds_set(s,gen,tick,1)==1 &&
       ssa_coop_session_footsteps_set(s,gen,tick,1)==1 &&
       ssa_coop_session_player_sounds_set(s,gen,tick,1)==1 &&
       ssa_coop_session_enemy_sounds_set(s,gen,tick,1)==1 &&
       ssa_coop_session_mover_sounds_set(s,gen,tick,1)==1 &&
       ssa_coop_session_damage_sounds_set(s,gen,tick,1)==1 &&
       ssa_coop_session_effect_sounds_set(s,gen,tick,1)==1){
        if(sink)result=ssa_coop_audio_device_open_buffered(&c->device,s,sink,gain,buffers);
#ifdef _WIN32
        else result=ssa_coop_win32_audio_open_buffered(&c->wave,s,gain,buffers);
#endif
    }
    if(result!=1)(void)ssa_coop_session_music_stop(s,gen,tick);
    else audio_suspend(c);
done:
    c->busy=0;
    return result;
}
int ssa_coop_checked_audio_open(SsaCoopChecked *c,uint32_t gen,uint32_t tick,
                                unsigned rate,unsigned gain,const SsaCoopAudioSink *sink){
    return ssa_coop_checked_audio_open_buffered(c,gen,tick,rate,gain,sink,SSA_COOP_AUDIO_BUFFERS);
}
int ssa_coop_checked_audio_info(const SsaCoopChecked *c,SsaCoopCheckedAudioInfo *out){
    SsaCoopCheckedAudioInfo a={0};
    if(!c || c->busy || !out || !audio_attached(c) ||
       ssa_coop_session_music_info(c->session,&a.music)!=1 ||
       ssa_coop_session_sounds_info(c->session,&a.sounds)!=1)return -1;
#ifdef _WIN32
    if(c->wave && ssa_coop_win32_audio_info(c->wave,&a.device,&a.native_error)!=1)return -1;
#endif
    if(c->device && ssa_coop_audio_device_info(c->device,&a.device)!=1)return -1;
    *out=a;
    return 1;
}
int ssa_coop_checked_audio_gain(SsaCoopChecked *c,unsigned gain){
    if(!c || c->busy || !audio_attached(c) || gain>100)return -1;
    int result=-1;
    c->busy=1;
#ifdef _WIN32
    if(c->wave)result=ssa_coop_win32_audio_gain(c->wave,gain);
#endif
    if(c->device)result=ssa_coop_audio_device_gain(c->device,gain);
    c->busy=0;
    return result;
}
int ssa_coop_checked_audio_close(SsaCoopChecked *c){
    if(!audio_configurable(c))return -1;
    if(!audio_attached(c))return 1;
    c->busy=1;
    int result=audio_release(c);
    if(result==1)result=ssa_coop_session_music_stop(c->session,c->info.current.generation,c->info.current.tick);
    c->busy=0;
    return result;
}
