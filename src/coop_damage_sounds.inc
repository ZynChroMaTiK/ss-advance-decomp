static const uint64_t damage_sounds_token=UINT64_C(0xF353450000000000);
static int damage_sound_send(SsaCoopSession *s,unsigned player,unsigned song,SsaAudioSourceCommand command,const SsaAudioPoint *point){
    if(player==s->observer){if(command==SSA_AUDIO_SOURCE_MOVE)return 0;point=NULL;}
    else if(command==SSA_AUDIO_SOURCE_PLAY)command=SSA_AUDIO_SOURCE_ENEMY_PLAY;
    return ssa_audio_source(&s->music->mixer,command,song,damage_sounds_token+player,point);
}
static void damage_sounds_stop(SsaCoopSession *s){
    if(s->music)for(unsigned i=0;i<s->game->player_count;++i)
        damage_sound_send(s,i,SSA_AUDIO_SONGS,SSA_AUDIO_SOURCE_STOP,NULL);
}
static void damage_sounds_tick(SsaCoopSession *s,const SsaCoopDamageSounds *b){
    unsigned audible=s->music && s->damage_sounds_enabled;
    if(s->damage_sounds_error)return;
    if(b->error || b->players!=s->game->player_count || b->players<1 || b->players>SSA_MAX_PLAYERS ||
       b->count>SSA_COOP_DAMAGE_SOUND_CAPACITY)goto fail;
    for(unsigned n=0;n<b->count;++n){const SsaCoopDamageCue *c=&b->cues[n];
        if(c->player>=b->players || (c->value!=15 && c->value!=16 && c->value!=0x80000009u && c->value!=0x40000009u))goto fail;}
    if(audible && sounds_listen(s)!=1)goto fail;
    for(unsigned n=0;n<b->count;++n){const SsaCoopDamageCue *c=&b->cues[n];uint32_t *flash=&s->damage_sound_flash[c->player];
        if(c->value>16){*flash=c->value;continue;}
        if(*flash)continue;
        *flash=9;
        if(audible){
            if(damage_sound_send(s,c->player,c->value,SSA_AUDIO_SOURCE_PLAY,&c->point)<0)goto fail;
            ++s->damage_sounds_emitted;
        }
    }
    /* Run the original request clock on presentation-only palette copies.
     * Weapon flashes, flag8, parity, byte wrap and final-count1 stay native. */
    for(unsigned i=0;i<b->players;++i){SsaPaletteEffect palette=s->game->palette_effect;
        palette.counter=s->damage_sound_counter;
        if(ssa_palette_effect_step(&palette,&s->damage_sound_flash[i],s->game->players[i].motion.movement.flags)<0)goto fail;
        if(audible){const SsaBody *body=&s->game->players[i].entity.body;SsaAudioPoint p={body->x,body->y,body->z};
            if(damage_sound_send(s,i,0,SSA_AUDIO_SOURCE_MOVE,&p)<0)goto fail;}
    }
    ++s->damage_sound_counter;return;
fail:damage_sounds_stop(s);s->damage_sounds_error=1;
}
int ssa_coop_session_damage_sounds_set(SsaCoopSession *s,uint32_t generation,uint32_t tick,unsigned enabled){
    if(!idle(s) || !s->music || enabled>1 || generation!=s->generation || tick!=s->game->frame_game.counter ||
       (enabled && (s->status!=SSA_COOP_SESSION_ACTIVE || s->game->error_line || s->damage_sounds_error)))return -1;
    if(!enabled)damage_sounds_stop(s);
    s->damage_sounds_enabled=enabled;return 1;
}
