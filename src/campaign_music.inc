static int load_event_music(SsaCampaignPreview *c,const Entry *e,const SsaLoadControl *control){
    const uint8_t *p=e->data;unsigned maps,tracks,bindings,i,last=0;size_t at,records;uint64_t used=0;
    if(e->size<16 || memcmp(p,"SSAXM002",8) || rd16(p+14))return 0;
    maps=rd16(p+8);tracks=rd16(p+10);bindings=rd16(p+12);
    if(maps!=c->count || tracks>64 || !bindings || bindings>maps*64)return 0;
    records=16+4*maps+8*bindings;at=records+16*tracks;if(at>e->size)return 0;
    for(i=0;i<maps;++i){unsigned slot=rd16(p+16+4*i);
        if(rd16(p+18+4*i) || (slot!=65535 && slot>=tracks))return 0;
        if(slot!=65535)used|=UINT64_C(1)<<slot;
    }
    for(i=0;i<bindings;++i){const uint8_t *r=p+16+4*maps+8*i;
        unsigned map=rd16(r),event=rd16(r+2),slot=rd16(r+4),key=map*64+event;
        if(map>=maps || event>=c->map_event_counts[map] || (i && key<=last) || rd16(r+6) || (slot!=65535 && slot>=tracks))return 0;
        c->music_events[map][event]=(uint16_t)(slot==65535?65535:slot+1);last=key;
        if(slot!=65535)used|=UINT64_C(1)<<slot;
    }
    if(used!=(tracks==64?UINT64_MAX:(UINT64_C(1)<<tracks)-1))return 0;
    for(i=0;i<tracks;++i){const uint8_t *r=p+records+16*i;unsigned offset=rd32(r),bytes=rd32(r+4),gain=rd32(r+8),repeat=rd32(r+12);
        if(!ssa_load_continue(control) || offset!=at || !bytes || bytes>8u*1024u*1024u || gain>262144 || repeat>1 ||
           !span(e->size,at,bytes) || !ssa_xm_validate(p+at,bytes))return 0;
        c->event_tracks[i]=p+at;c->event_sizes[i]=bytes;c->event_gains[i]=gain;c->event_repeat[i]=repeat;at+=bytes;
    }
    if(at!=e->size)return 0;
    for(i=0;i<maps;++i){unsigned slot=rd16(p+16+4*i);if(slot==65535)continue;
        c->music[i]=c->event_tracks[slot];c->music_sizes[i]=c->event_sizes[slot];c->music_gain[i]=c->event_gains[slot];c->music_repeat[i]=c->event_repeat[slot];}
    c->event_music=c->xm_music=1;c->event_music_count=tracks;return 1;
}
int ssa_campaign_music_event(const SsaCampaignPreview *c,const SsaNativeGame *g,uint64_t *seen,unsigned *selection){
    uint64_t fired,fresh;unsigned i,chosen=0;
    if(!c || !g || !seen || !selection || c->active!=g || c->index>=c->count)return -1;
    if(!c->event_music || !g->custom.enabled || g->finished || (g->frame_game.flags&1u) || g->players[0].inventory.health<=0)return 0;
    fired=g->custom.events_fired;fresh=fired&~*seen;*seen=fired;
    for(i=0;i<64;++i)if((fresh&(UINT64_C(1)<<i)) && c->music_events[c->index][i])chosen=c->music_events[c->index][i];
    if(!chosen)return 0;*selection=chosen==65535?65535:chosen-1;return 1;
}
