/* Player-owned ROM effects use a separate namespace from footsteps/authored PCM. */
static const uint64_t player_sounds_token=UINT64_C(0xF353420000000000);
static int player_sound_send(SsaCoopSession *s,unsigned slot,unsigned song,SsaAudioSourceCommand command,const SsaAudioPoint *p){
    if(slot==s->observer && command==SSA_AUDIO_SOURCE_MOVE)return 0;
    if(slot==s->observer){p=NULL;}
    else if(command==SSA_AUDIO_SOURCE_PLAY)command=SSA_AUDIO_SOURCE_ENEMY_PLAY;
    else if(command==SSA_AUDIO_SOURCE_LOOP)command=SSA_AUDIO_SOURCE_ENEMY_LOOP;
    return ssa_audio_source(&s->music->mixer,command,song,player_sounds_token+slot,p);
}
static void player_sounds_stop(SsaCoopSession *s){
    if(s->music)for(unsigned i=0;i<s->game->player_count;++i)
        player_sound_send(s,i,SSA_AUDIO_SONGS,SSA_AUDIO_SOURCE_STOP,NULL);
    memset(s->player_sound_loops,0,sizeof s->player_sound_loops);
}
static void player_sounds_tick(SsaCoopSession *s,const SsaCoopPlayerSounds *batch){
    if(!s->music || !s->player_sounds_enabled || s->player_sounds_error)return;
    if(batch->error || batch->count>SSA_COOP_PLAYER_SOUND_CAPACITY || sounds_listen(s)!=1)goto fail;
    for(unsigned n=0;n<batch->count;++n){const SsaCoopPlayerSound *cue=&batch->cues[n];
        unsigned i=cue->player,song=cue->song;
        if(i>=s->game->player_count || song>=SSA_AUDIO_SONGS || cue->stop>1)goto fail;
        if(cue->stop){
            if(player_sound_send(s,i,song,SSA_AUDIO_SOURCE_STOP,NULL)<0)goto fail;
            if(s->player_sound_loops[i]==song)s->player_sound_loops[i]=0;
        }else{
            /* Preserve native PC wind-down and one sustained loop per player. */
            unsigned ending=song==0x1a?0x19:song==0x13?0x12:0;
            if(ending && player_sound_send(s,i,ending,SSA_AUDIO_SOURCE_STOP,NULL)<0)goto fail;
            if(ending==s->player_sound_loops[i])s->player_sound_loops[i]=0;
            unsigned looping=song==0x12 || song==0x16 || song==0x19;
            if(looping){
                if(s->player_sound_loops[i] && s->player_sound_loops[i]!=song &&
                   player_sound_send(s,i,s->player_sound_loops[i],SSA_AUDIO_SOURCE_STOP,NULL)<0)goto fail;
                s->player_sound_loops[i]=song;
            }
            if(player_sound_send(s,i,song,looping?SSA_AUDIO_SOURCE_LOOP:SSA_AUDIO_SOURCE_PLAY,&cue->point)<0)goto fail;
            ++s->player_sounds_emitted;
        }
    }
    /* Same native PC held-weapon loop lifetime, without frontend focus/input.
     * Agreed command gates have already been applied by the weapon runtime. */
    for(unsigned i=0;i<s->game->player_count;++i){
        SsaNativeGame *g=s->game;const SsaPlayerSpawn *p=&g->players[i];
        const SsaWeaponRuntime *w=ssa_native_player_weapon_const(g,i);
        unsigned current=w->player->weapon.current,id=0;
        if(p->inventory.health>0 && !(p->motion.movement.flags&8) && current==w->player->weapon.requested &&
           (w->player->weapon.flags&0x400) && (w->controller.held&1) &&
           (current==1 || current==4 || current==5) && p->inventory.ammo[current-1])
            id=current==1?0x12:current==4?0x16:0x19;
        if(s->player_sound_loops[i] && s->player_sound_loops[i]!=id &&
           player_sound_send(s,i,s->player_sound_loops[i],SSA_AUDIO_SOURCE_STOP,NULL)<0)goto fail;
        s->player_sound_loops[i]=id;
        SsaAudioPoint point={p->entity.body.x,p->entity.body.y,p->entity.body.z};
        if(player_sound_send(s,i,0,SSA_AUDIO_SOURCE_MOVE,&point)<0 ||
           (id && player_sound_send(s,i,id,SSA_AUDIO_SOURCE_LOOP,&point)<0))goto fail;
    }
    return;
fail:player_sounds_stop(s);s->player_sounds_error=1;
}
int ssa_coop_session_player_sounds_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->player_sounds_error)))return -1;
    if(!enabled)player_sounds_stop(s);
    s->player_sounds_enabled=enabled;return 1;
}
