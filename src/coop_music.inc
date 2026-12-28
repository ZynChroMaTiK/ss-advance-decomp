/* Optional private, synchronous consumer, initially music-only. No device or worker owns
 * these decoders; session operations and rendering require caller serialization. */
#include "ssa/audio.h"
struct CoopMusic {
    SsaAudio mixer;
    unsigned gameplay;
    SsaXm *original[SSA_MUSIC_COUNT];
    SsaXm *initial,*tracks[64];
    unsigned initial_gain,gains[64];
};
static void music_free(CoopMusic *m){
    if(!m)return;
    ssa_xm_free(m->initial);
    for(unsigned i=0;i<SSA_MUSIC_COUNT;++i)ssa_xm_free(m->original[i]);
    for(unsigned i=0;i<64;++i)ssa_xm_free(m->tracks[i]);
    free(m);
}
static void music_select(CoopMusic *m,unsigned selection){
    SsaXm *track=NULL;unsigned gain=65536;
    if(!m)return;
    if(!selection){track=m->initial;gain=m->initial_gain;}
    else if(selection!=65535){track=m->tracks[selection-1];gain=m->gains[selection-1];}
    if(track)ssa_xm_restart(track);
    ssa_audio_set_xm(&m->mixer,track,gain/65536.0,1);
}
/* Resolve only songs reachable on this map. The mixer borrows decoders and
 * owns native fades, post-boss return and the ROM fallback for sparse banks. */
static int original_prepare(CoopMusic *m,const SsaCoopSession *s,unsigned map,unsigned command){
    static const unsigned commands[]={2,19,20};
    const SsaMusicReplacements *bank=&s->preview.music_replacements;
    for(unsigned i=0;i<sizeof commands/sizeof *commands;++i){
        unsigned song;
        int found=ssa_audio_music_select(s->rom,s->rom_size,commands[i],map,1,&song);
        if(found<0)return 0;
        if(!found)continue;
        /* Native level songs 134 and 135 are outside SSAXMR01. */
        if(song<SSA_MUSIC_FIRST || song>=SSA_MUSIC_FIRST+SSA_MUSIC_COUNT)continue;
        unsigned slot=song-SSA_MUSIC_FIRST;
        if(!bank->sizes[slot] || m->original[slot])continue;
        m->original[slot]=ssa_xm_load(bank->tracks[slot],bank->sizes[slot],m->mixer.sample_rate,bank->repeat[slot]);
        if(!m->original[slot])return 0;
    }
    ssa_audio_set_original_music(&m->mixer,m->original,bank->gains);
    return ssa_audio_music(&m->mixer,command,map)>=0;
}
static CoopMusic *music_prepare(const SsaCoopSession *s,unsigned map,unsigned rate,unsigned selection,unsigned gameplay,unsigned command){
    const SsaCampaignPreview *c=&s->preview.campaign;uint64_t needed=0;
    CoopMusic *m=calloc(1,sizeof(*m));
    if(!m)return NULL;
    if(map>=c->count || c->event_music_count>64 || ssa_audio_init(&m->mixer,s->rom,s->rom_size,rate)!=1)goto fail;
    /* Preview owns the immutable bank until after every mixer has been freed.
     * Original sources use it; authored PCM/event assets keep their own bank. */
    if(s->preview.sound_replacements.storage)ssa_audio_set_sound_bank(&m->mixer,&s->preview.sound_replacements);
    if(s->music && ssa_audio_set_volume(&m->mixer,s->music->mixer.music_volume,s->music->mixer.sound_volume)!=1)goto fail;
    m->initial_gain=c->music_gain[map];
    if(c->music_sizes[map]){
        if(!c->xm_music || m->initial_gain>262144 || c->music_repeat[map]>1)goto fail;
        m->initial=ssa_xm_load(c->music[map],c->music_sizes[map],rate,c->music_repeat[map]);
        if(!m->initial)goto fail;
    }
    for(unsigned i=0;i<64;++i){unsigned slot=c->music_events[map][i];
        if(!slot || slot==65535)continue;
        if(slot>c->event_music_count)goto fail;
        needed|=UINT64_C(1)<<(slot-1);
    }
    for(unsigned i=0;i<64;++i)if(needed&(UINT64_C(1)<<i)){
        if(c->event_gains[i]>262144 || c->event_repeat[i]>1)goto fail;
        m->tracks[i]=ssa_xm_load(c->event_tracks[i],c->event_sizes[i],rate,c->event_repeat[i]);
        if(!m->tracks[i])goto fail;
        m->gains[i]=c->event_gains[i];
    }
    if(selection && selection!=65535 && (selection>64 || !m->tracks[selection-1]))goto fail;
    m->gameplay=gameplay;
    if(gameplay && !selection && !m->initial){
        if(!original_prepare(m,s,map,command))goto fail;
    }else music_select(m,selection);
    return m;
fail:music_free(m);return NULL;
}
static void music_commit(SsaCoopSession *s,CoopMusic *m){
    music_free(s->music);s->music=m;s->music_seen=0;s->music_selection=0;s->music_tick=0;s->original_command=2;
    s->sounds_seen=0;s->sounds_error=0;s->emitters_started=s->emitters_stopped=0;
    s->footsteps_error=0;s->footsteps_emitted=0;
    s->player_sounds_error=0;s->player_sounds_emitted=0;memset(s->player_sound_loops,0,sizeof s->player_sound_loops);
    s->enemy_sounds_error=0;s->enemy_sounds_emitted=0;s->enemy_sounds_resume=0;memset(s->enemy_sound_loops,0,sizeof s->enemy_sound_loops);
    memcpy(s->enemy_sound_generations,s->game->coop_original_actor_generation,sizeof s->enemy_sound_generations);
    s->mover_sounds_error=0;s->mover_sounds_emitted=0;s->mover_sound_active=0;
    s->damage_sounds_error=0;s->damage_sounds_emitted=0;s->damage_sound_counter=0;memset(s->damage_sound_flash,0,sizeof s->damage_sound_flash);
    s->effect_sounds_error=0;s->effect_sounds_emitted=0;memset(&s->effect_impact,0,sizeof s->effect_impact);
}
static void music_events(SsaCoopSession *s,unsigned command){
    const SsaCampaignPreview *c=&s->preview.campaign;
    uint64_t fired=s->game->custom.events_fired,fresh=fired&~s->music_seen;unsigned chosen=0;
    s->music_seen=fired;
    /* Same highest-newly-fired-index rule as ordinary campaign music. Keep it
     * in the committed team tick, independent of polling/render observer. */
    for(unsigned i=0;c->event_music && i<64;++i)if((fresh&(UINT64_C(1)<<i)) && c->music_events[s->map][i])
        chosen=c->music_events[s->map][i];
    if(chosen){s->music_selection=chosen;s->music_tick=s->game->frame_game.counter;music_select(s->music,chosen);}
    else if(command && !s->music_selection && !c->music_sizes[s->map]){
        s->original_command=command;
        if(s->music && s->music->gameplay)(void)ssa_audio_music(&s->music->mixer,command,s->map);
    }
}
int ssa_coop_session_music_info(const SsaCoopSession *s,SsaCoopMusicInfo *out){
    SsaCoopMusicInfo info={0};
    if(!out || !idle(s))return -1;
    info.generation=s->generation;info.tick=s->game->frame_game.counter;
    info.selection=s->music_selection;info.changed_tick=s->music_tick;info.enabled=s->music!=NULL;
    info.suspended=s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || (s->game->frame_game.flags&1)!=0;
    if(s->music){
        const SsaAudio *a=&s->music->mixer;
        info.sample_rate=a->sample_rate;info.frames=a->frames;info.gameplay_music=s->music->gameplay;
        info.original_command=a->music_command;info.using_replacement=a->original_xm!=NULL;
        if(a->players[0].active)info.original_song=a->players[0].song;
    }
    *out=info;return 1;
}
static int music_start(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned rate,const SsaLoadControl *control,unsigned gameplay){
    CoopMusic *next=NULL;
    if(!idle(s) || s->music || generation!=s->generation || tick!=s->game->frame_game.counter ||
       s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line)return -1;
    s->busy=1;
    if(!ssa_load_continue(control) || !(next=music_prepare(s,s->map,rate,s->music_selection,gameplay,s->original_command)) || !ssa_load_continue(control)){
        music_free(next);s->busy=0;return -1;
    }
    s->music=next;s->busy=0;return 1;
}
int ssa_coop_session_music_start(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned rate,const SsaLoadControl *control){
    return music_start(s,generation,tick,rate,control,0);
}
int ssa_coop_session_gameplay_music_start(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned rate,const SsaLoadControl *control){
    return music_start(s,generation,tick,rate,control,1);
}
int ssa_coop_session_levels(SsaCoopSession *s,unsigned music,unsigned sounds){
    if(!idle(s) || !s->music || s->music->mixer.frames || music>100 || sounds>100)return -1;
    return ssa_audio_set_volume(&s->music->mixer,music,sounds);
}
int ssa_coop_session_music_stop(SsaCoopSession *s,uint32_t generation,uint32_t tick){
    if(!idle(s) || generation!=s->generation || tick!=s->game->frame_game.counter)return -1;
    music_free(s->music);s->music=NULL;s->sounds_enabled=s->footsteps_enabled=s->player_sounds_enabled=s->enemy_sounds_enabled=s->mover_sounds_enabled=s->damage_sounds_enabled=s->effect_sounds_enabled=0;
    memset(s->player_sound_loops,0,sizeof s->player_sound_loops);return 1;
}
int ssa_coop_session_music_render(SsaCoopSession *s,uint32_t generation,uint32_t tick,int16_t *out,size_t frames){
    int result;
    if(!idle(s) || !s->music || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (!out && frames) || frames>SIZE_MAX/(2*sizeof(*out)))return -1;
    if(s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || (s->game->frame_game.flags&1)){
        if(frames)memset(out,0,frames*2*sizeof(*out));
        return 1;
    }
    s->busy=1;result=ssa_audio_render(&s->music->mixer,out,frames);
    /* A completed post-boss cue must not replay on a subsequent reattach. */
    if(s->music->mixer.music_command==2)s->original_command=2;
    s->busy=0;return result;
}
