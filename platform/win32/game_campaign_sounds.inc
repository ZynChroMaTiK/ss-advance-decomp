static int custom_sounds_tick(App *a){
    SsaCampaignPreview *c=&a->custom_campaign;SsaNativeGame *g=a->game;unsigned i;uint64_t fired,fresh;
    const uint64_t token=UINT64_C(0xF353410000000000);
    if(!a->custom_campaign_enabled || !c->campaign_sounds)return 1;
    if(c->active!=g || c->index>=c->count)return 0;
    if(g->finished || g->players[0].inventory.health<=0){
        for(i=0;i<16;++i)ssa_win32_audio_stop_custom_sound(&a->audio,token+i);
        return 1;}
    if(g->frame_game.flags&1u)return 1;
    fired=g->custom.events_fired;fresh=fired&~a->sound_events_seen;a->sound_events_seen=fired;
    for(i=0;i<64;++i)if((fresh&(UINT64_C(1)<<i)) && c->sound_events[c->index][i]){
        unsigned sound=c->sound_events[c->index][i]-1;
        SsaAudioPoint position={g->players[0].entity.body.x,g->players[0].entity.body.y,g->players[0].entity.body.z};
        if(!ssa_win32_audio_custom_sound(&a->audio,sound,token+16+i,(c->sounds.sounds[sound].flags&4)?NULL:&position,0))return 0;
    }
    for(i=0;i<c->emitter_counts[c->index];++i){const SsaAmbientEmitter *e=&c->emitters[c->index][i];unsigned bit=1u<<i;
        if(e->stop!=65535 && (fired&(UINT64_C(1)<<e->stop))){a->emitter_stopped|=bit;ssa_win32_audio_stop_custom_sound(&a->audio,token+i);continue;}
        if((a->emitter_stopped&bit) || (e->start!=65535 && !(fired&(UINT64_C(1)<<e->start))))continue;
        {int64_t dx=(int64_t)g->players[0].entity.body.x-(int32_t)e->x*65536;
            int64_t dy=(int64_t)g->players[0].entity.body.y-(int32_t)e->y*65536;
            int64_t dz=(int64_t)g->player.camera.eye_z-(int32_t)e->z*65536;
            /* Reduce before squaring: the full wide-map diagonal exceeds i64. */
            dx/=256;dy/=256;dz/=256;
            if(dx*dx+dy*dy+dz*dz>=(int64_t)e->radius*e->radius*65536){
                ssa_win32_audio_stop_custom_sound(&a->audio,token+i);
                if(!e->loop)a->emitter_started|=bit;
                continue;}}
        if(e->loop || !(a->emitter_started&bit)){SsaAudioPoint position={(int32_t)e->x*65536,(int32_t)e->y*65536,(int32_t)e->z*65536};
            if(!ssa_win32_audio_custom_sound(&a->audio,e->sound,token+i,&position,e->radius))return 0;
            a->emitter_started|=bit;}
    }
    return 1;
}
