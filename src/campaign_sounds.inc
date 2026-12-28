static int load_sounds(SsaCampaignPreview *c,const Entry *e,const SsaLoadControl *control){
    const uint8_t *p=e->data;unsigned maps,cues,emitters,i,last=0;size_t at;uint64_t used=0;
    if(e->size<16 || memcmp(p,"SSASND01",8) || rd16(p+14))return 0;
    maps=rd16(p+8);cues=rd16(p+10);emitters=rd16(p+12);at=16+8*cues+24*emitters;
    if(maps!=c->count || cues>maps*64 || emitters>maps*16 || (!cues && !emitters) || at>=e->size ||
       ssa_sound_bank_load(&c->sounds,p+at,e->size-at,SSA_SOUND_CUSTOM)!=1)return 0;
    for(i=0;i<cues;++i){const uint8_t *r=p+16+8*i;unsigned map=rd16(r),event=rd16(r+2),sound=rd16(r+4),key=map*64+event;
        if(map>=maps || event>=c->map_event_counts[map] || (i && key<=last) || rd16(r+6) || sound>=64 ||
           !c->sounds.sounds[sound].data || (c->sounds.sounds[sound].flags&2))return 0;
        c->sound_events[map][event]=(uint16_t)(sound+1);used|=UINT64_C(1)<<sound;last=key;
    }
    for(i=0;i<emitters;++i){const uint8_t *r=p+16+8*cues+24*i;unsigned map=rd16(r),sound=rd16(r+2);SsaAmbientEmitter *d;
        if(map>=maps || (i && map<last) || c->emitter_counts[map]>=16 || sound>=64 || !c->sounds.sounds[sound].data ||
           (c->sounds.sounds[sound].flags&5) || rd16(r+20) || rd16(r+18) || rd16(r+22))return 0;
        last=map;d=&c->emitters[map][c->emitter_counts[map]++];
        *d=(SsaAmbientEmitter){(int16_t)rd16(r+4),(int16_t)rd16(r+6),(int16_t)rd16(r+8),(uint16_t)sound,(uint16_t)rd16(r+10),(uint16_t)rd16(r+12),(uint16_t)rd16(r+14),(uint16_t)rd16(r+16)};
        if(!d->radius || d->radius>32000 || d->loop!=((c->sounds.sounds[sound].flags>>1)&1) ||
           (d->start!=65535 && d->start>=c->map_event_counts[map]) || (d->stop!=65535 && d->stop>=c->map_event_counts[map]) ||
           d->x< -32000 || d->x>32000 || d->y< -32000 || d->y>32000 || d->z< -32000 || d->z>32000)return 0;
        used|=UINT64_C(1)<<sound;
    }
    for(i=0;i<64;++i)if((c->sounds.sounds[i].data!=NULL)!=((used>>i)&1))return 0;
    for(i=0;i<maps;++i)if(c->emitter_counts[i]){SsaRoomPreview room={0};unsigned j;int ok=1;
        if(!ssa_load_continue(control) || ssa_room_preview_load(&room,c->maps[i],c->map_sizes[i])!=1)return 0;
        for(j=0;j<c->emitter_counts[i];++j){SsaAmbientEmitter *d=&c->emitters[i][j];int sector=ssa_map_sector(&room.map,(int32_t)d->x*65536,(int32_t)d->y*65536);
            if(sector<0){ok=0;break;}
            for(unsigned line=0;line<room.map.line_count;++line){const uint8_t *l=room.map.data+room.map.lines+40*line;
                for(unsigned side=0;side<2;++side)if(rd16(l+12+2*side)==(unsigned)sector){
                    const uint8_t *a=room.map.data+room.map.vertices+4*rd16(l+2*side),*b=room.map.data+room.map.vertices+4*rd16(l+2*(side^1));
                    int64_t ax=(int16_t)rd16(a),ay=(int16_t)rd16(a+2),bx=(int16_t)rd16(b),by=(int16_t)rd16(b+2);
                    if((bx-ax)*(d->y-ay)-(by-ay)*(d->x-ax)>=0)ok=0;}}
            const uint8_t *s=room.map.data+room.map.sectors+20*sector;
            if(d->z<(int16_t)rd16(s) || d->z>=(int16_t)rd16(s+2)){ok=0;break;}}
        ssa_room_preview_free(&room);if(!ok)return 0;
    }
    c->campaign_sounds=1;c->ambient_emitters=emitters!=0;return ssa_load_continue(control);
}
