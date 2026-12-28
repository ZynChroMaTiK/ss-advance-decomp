static int mp_invalid_actor(const SsaMapAssets *m,const uint8_t *line,unsigned side,MpPoint p){
    MpPoint a=mp_vertex(m,u16(line+2*side)),b=mp_vertex(m,u16(line+2*(side^1)));
    return m->sector_tree?mp_between(a,b,p):mp_cross(a,b,p)>=0;
}
static int gameplay_text(char *out,const uint8_t *p,unsigned size){
    unsigned i,end=size;
    for(i=0;i<size;++i)if(!p[i]){end=i;break;}
    if(end==size)return 0;
    for(i=0;i<end;++i)if(p[i]!='\n' && (p[i]<32 || p[i]>126))return 0;
    for(i=end;i<size;++i)if(p[i])return 0;
    memcpy(out,p,size);return 1;
}
static int gameplay_type(unsigned t){return (t>=5 && t<=16) || (t>=26 && t<=44 && t!=30) || (t>=46 && t<=48) || (t>=54 && t<=62);}
static int preview_gameplay(SsaRoomPreview *r,const uint8_t *p,size_t size,size_t *at){
    SsaCustomLevel *g=&r->gameplay;unsigned i,j,flags,switch_used=0;int bound=r->map.wide_coordinates?32000:8192;size_t start=*at;
    if(!span(size,start,4204) || memcmp(p+start,"SSAGAME1",8))return 0;
    p+=start;g->count=u16(p+8);flags=u16(p+10);
    g->weapons=(uint16_t)u16(p+12);g->selected=(uint16_t)u16(p+14);
    g->health=(uint16_t)u16(p+16);g->armor=(uint16_t)u16(p+18);
    if(g->count>64 || flags>255 || !(g->weapons&1) || g->weapons>1023 || g->selected<1 || g->selected>10 ||
       !(g->weapons&(1u<<(g->selected-1))) || !g->health || g->health>200 || g->armor>100 || u32(p+20))return 0;
    for(i=0;i<10;++i){static const unsigned caps[10]={1,1,100,300,300,25,10,3,10,10};
        g->ammo[i]=(uint16_t)u16(p+24+i*2);if(g->ammo[i]>caps[i] || (i<2 && g->ammo[i]!=1))return 0;}
    if(!g->ammo[g->selected-1] || !gameplay_text(g->title,p+44,64) || strchr(g->title,'\n') ||
       !gameplay_text(g->tactical,p+108,2048) || !gameplay_text(g->strategic,p+2156,2048))return 0;
    g->sky=flags&1;g->loadout=(flags>>1)&1;g->exit_ankh=(flags>>2)&1;
    *at=start+4204;if(!span(size,*at,g->count*16u+(g->sky?SSA_CUSTOM_SKY:0)))return 0;
    j=0;
    for(i=0;i<g->count;++i){const uint8_t *q=p+4204+16*i;SsaCustomActor *a=&g->actors[i];int sector;
        a->x=(int16_t)s16(q);a->y=(int16_t)s16(q+2);a->type=(uint16_t)u16(q+4);a->heading=(uint16_t)u16(q+6);
        a->sector=(uint16_t)u16(q+8);a->kills=(uint16_t)u16(q+10);a->delay=(uint16_t)u16(q+12);a->reserved=(uint16_t)u16(q+14);
        if(!gameplay_type(a->type) || a->x< -bound || a->x>bound || a->y< -bound || a->y>bound ||
           (a->sector!=65535 && a->sector>=r->map.sector_count) || a->kills>64 || a->delay>36000 || a->reserved)return 0;
        sector=ssa_map_sector(&r->map,(int32_t)a->x*65536,(int32_t)a->y*65536);if(sector<0)return 0;
        {unsigned line,side;MpPoint point={a->x,a->y};
         for(line=0;line<r->map.line_count;++line){const uint8_t *l=r->map.data+r->map.lines+40*line;
             for(side=0;side<2;++side)if(u16(l+12+2*side)==(unsigned)sector &&
                 mp_invalid_actor(&r->map,l,side,point))return 0;}}
        {static const unsigned heights[12]={140,66,138,152,120,210,140,180,170,186,186,138};
         const uint8_t *s=r->map.data+r->map.sectors+20*sector;
         if(s16(s+2)-s16(s)<(int)(a->type<=16?heights[a->type-5]:64))return 0;}
        j+=a->type==48;
    }
    if(g->exit_ankh && j!=1)return 0;
    *at+=g->count*16;
    if(g->sky){memcpy(g->sky_pixels,p+(*at-start),SSA_CUSTOM_SKY);*at+=SSA_CUSTOM_SKY;}
    if(flags&8){const uint8_t *q=p+(*at-start);unsigned k;
        if(!span(size,*at,12) || !u16(q+8) || u16(q+10))return 0;
        if(u16(q+8)>16){if(!r->map.wide_coordinates || u16(q+8)>SSA_CUSTOM_MOVERS || memcmp(q,"SSAMOVE2",8))return 0;}
        else if(memcmp(q,"SSAMOVE1",8) || u16(q+8)>(r->map.sector_tree?16u:8u))return 0;
        g->mover_count=u16(q+8);*at+=12;
        if(!span(size,*at,g->mover_count*20))return 0;
        for(i=0;i<g->mover_count;++i){SsaCustomMover *v=&g->movers[i];const uint8_t *s;
            q=p+(*at-start);*at+=20;
            v->sector=(uint16_t)u16(q);v->kind=(uint16_t)u16(q+2);v->speed=(uint16_t)u16(q+4);v->wait=(uint16_t)u16(q+6);v->radius=(uint16_t)u16(q+8);
            v->lower=(int16_t)s16(q+10);v->upper=(int16_t)s16(q+12);v->x=(int16_t)s16(q+14);v->y=(int16_t)s16(q+16);
            if(v->sector>=r->map.sector_count || v->kind>1 || !v->speed || v->speed>4 || v->wait<30 || v->wait>1800 ||
               v->radius<128 || v->radius>2048 || v->lower< -1024 || v->lower>1024 || v->upper<=v->lower || v->upper>2048 || u16(q+18))return 0;
            s=r->map.data+r->map.sectors+20*v->sector;
            if(s16(s)!=v->lower || (v->kind?s16(s+2)-v->upper<192:((r->map.wide_coordinates?v->upper<v->lower+224:v->upper!=v->lower+224) || s16(s+2)<v->upper)) ||
               ssa_map_sector(&r->map,v->x*65536,v->y*65536)!=v->sector)return 0;
            if(ssa_map_sector(&r->map,r->start.x*65536,r->start.y*65536)==v->sector)return 0;
            for(k=0;k<i;++k)if(g->movers[k].sector==v->sector)return 0;
            for(k=0;k<g->count;++k)if(ssa_map_sector(&r->map,g->actors[k].x*65536,g->actors[k].y*65536)==v->sector)return 0;
            for(k=0;k<r->object_count;++k)if(ssa_map_sector(&r->map,r->objects[k].entity.body.x,r->objects[k].entity.body.y)==v->sector){
                const SsaSpawnObject *o=&r->objects[k];int top=o->entity.body.z/65536+2*r->images[k].height;
                if(!r->map.sector_tree || !v->kind || top+v->upper-v->lower>s16(s+2))return 0;
            }
        }
    }
    if(flags&16){const uint8_t *q=p+(*at-start);unsigned used=0,extended=g->mover_count>16,stride=extended?12:8;
        if(!span(size,*at,12) || memcmp(q,extended?"SSASWCH2":"SSASWCH1",8) || !u16(q+8) || u16(q+8)>(r->map.wide_coordinates?16u:8u) || u16(q+10))return 0;
        g->switch_count=u16(q+8);*at+=12;
        if(!span(size,*at,stride*g->switch_count+128))return 0;
        for(i=0;i<g->switch_count;++i){SsaCustomSwitch *v=&g->switches[i];const uint8_t *l,*sd;unsigned k;
            q=p+(*at-start);*at+=stride;v->line=(uint16_t)u16(q);v->off_texture=(uint16_t)u16(q+2);v->on_texture=(uint16_t)u16(q+4);v->movers=extended?u32(q+8):u16(q+6);
            if(extended && u16(q+6))return 0;
            if(v->line>=r->map.line_count || v->off_texture>=r->map.texture_count || v->on_texture>=r->map.texture_count ||
               v->off_texture==v->on_texture || (v->movers>>g->mover_count))return 0;
            l=r->map.data+r->map.lines+40*v->line;sd=r->map.data+r->map.sides+12*u16(l+8);
            if(u16(l+26)==1){if(u16(sd+6)!=v->off_texture)return 0;}
            else {
                const uint8_t *front,*back;
                if(!r->map.wide_coordinates || u16(l+26)!=4 || u16(l+14)>=r->map.sector_count ||
                   u16(sd+4)!=65535 || u16(sd+6)!=65535 || u16(sd+8)!=v->off_texture)return 0;
                front=r->map.data+r->map.sectors+20*u16(l+12);back=r->map.data+r->map.sectors+20*u16(l+14);
                if((int16_t)u16(back)-(int16_t)u16(front)<64 || u16(front+2)!=u16(back+2))return 0;
                for(k=0;k<g->mover_count;++k)if(g->movers[k].sector==u16(l+14))return 0;
            }
            for(k=0;k<i;++k)if(g->switches[k].line==v->line)return 0;
            for(k=0;k<g->mover_count;++k)if(g->movers[k].sector==u16(l+12))return 0;
            /* State textures are opaque, same-sized panels, never fence art. */
            {const uint8_t *a=r->map.data+r->map.textures+16*v->off_texture,*b=r->map.data+r->map.textures+16*v->on_texture;
             if(u16(a+8)!=u16(b+8) || u16(a+10)!=u16(b+10))return 0;}
            for(k=0;k<r->map.line_count;++k){const uint8_t *other=r->map.data+r->map.lines+40*k;
                if(u16(other+26)&4){const uint8_t *middle=r->map.data+r->map.sides+12*u16(other+8);
                    if(u16(middle+6)==v->off_texture || u16(middle+6)==v->on_texture)return 0;}}
            if(v->movers)used|=1u<<i;
        }
        for(i=0;i<64;++i){unsigned index=u16(p+(*at-start)+2*i);
            if(index>g->switch_count || (i>=g->count && index))return 0;
            g->actor_switch[i]=(uint16_t)index;if(index)used|=1u<<(index-1);
        }
        *at+=128;switch_used=used;
    }
    if(flags&32){const uint8_t *q=p+(*at-start);
        if(!span(size,*at,12) || memcmp(q,"SSATELE1",8) || !u16(q+8) || u16(q+8)>16 || u16(q+10))return 0;
        g->teleport_count=u16(q+8);*at+=12;
        if(!span(size,*at,8*g->teleport_count))return 0;
        for(i=0;i<g->teleport_count;++i){SsaCustomTeleport *t=&g->teleports[i];int dest;const uint8_t *s;unsigned k;
            q=p+(*at-start);*at+=8;t->sector=(uint16_t)u16(q);t->x=(int16_t)s16(q+2);t->y=(int16_t)s16(q+4);t->heading=(uint16_t)u16(q+6);
            if(t->sector>=r->map.sector_count || t->x< -bound || t->x>bound || t->y< -bound || t->y>bound)return 0;
            dest=ssa_map_sector(&r->map,t->x*65536,t->y*65536);if(dest<0 || dest==t->sector)return 0;
            s=r->map.data+r->map.sectors+20*dest;if(s16(s+2)-s16(s)<192)return 0;
            for(k=0;k<i;++k)if(g->teleports[k].sector==t->sector)return 0;
            for(k=0;k<g->mover_count;++k)if(g->movers[k].sector==dest)return 0;
            for(k=0;k<r->map.line_count;++k){const uint8_t *l=r->map.data+r->map.lines+40*k;unsigned side;MpPoint point={t->x,t->y};
                for(side=0;side<2;++side)if(u16(l+12+2*side)==(unsigned)dest && mp_invalid_actor(&r->map,l,side,point))return 0;}
        }
    }
    if(flags&64){const uint8_t *q=p+(*at-start);uint64_t allowed,reached=0;unsigned pass,extended=g->mover_count>16,stride=extended?36:32,dependency=extended?20:16;
        if(!span(size,*at,12) || memcmp(q,extended?"SSAEVNT2":"SSAEVNT1",8) || !u16(q+8) || u16(q+8)>64 || u16(q+10))return 0;
        g->event_count=u16(q+8);*at+=12;
        if(!span(size,*at,stride*g->event_count+128))return 0;
        allowed=g->event_count==64?UINT64_MAX:(UINT64_C(1)<<g->event_count)-1;
        for(i=0;i<g->event_count;++i){SsaCustomEvent *v=&g->events[i];
            q=p+(*at-start);*at+=stride;
            v->min_x=(int16_t)s16(q);v->min_y=(int16_t)s16(q+2);v->max_x=(int16_t)s16(q+4);v->max_y=(int16_t)s16(q+6);
            v->region=(uint16_t)u16(q+8);v->switches=(uint16_t)u16(q+10);v->movers=extended?u32(q+12):u16(q+12);v->delay=(uint16_t)u16(q+(extended?16:14));
            if(extended && u16(q+18))return 0;
            v->all_events=(uint64_t)u32(q+dependency)|((uint64_t)u32(q+dependency+4)<<32);
            v->any_events=(uint64_t)u32(q+dependency+8)|((uint64_t)u32(q+dependency+12)<<32);
            if(v->region>1 || v->delay>36000 || (v->switches>>g->switch_count) || (v->movers>>g->mover_count) ||
               ((v->all_events|v->any_events)&~allowed) || v->min_x< -bound || v->min_y< -bound || v->max_x>bound || v->max_y>bound ||
               (v->region?(v->min_x>=v->max_x || v->min_y>=v->max_y):(v->min_x || v->min_y || v->max_x || v->max_y)))return 0;
            switch_used|=v->switches;
        }
        for(pass=0;pass<g->event_count;++pass)for(i=0;i<g->event_count;++i){const SsaCustomEvent *v=&g->events[i];
            if((v->all_events&reached)==v->all_events && (!v->any_events || (v->any_events&reached)))reached|=UINT64_C(1)<<i;
        }
        if(reached!=allowed)return 0;
        for(i=0;i<64;++i){unsigned id=u16(p+(*at-start)+i*2);
            if(id>g->event_count || (i>=g->count && id))return 0;g->actor_event[i]=(uint16_t)id;
        }
        *at+=128;
    }
    if(flags&128){const uint8_t *q=p+(*at-start);unsigned bosses=0;
        if(!span(size,*at,28) || memcmp(q,"SSABOSS1",8) || u16(q+10))return 0;
        g->boss_actor=u16(q+8);
        if(!g->boss_actor || g->boss_actor>g->count)return 0;
        for(i=0;i<2;++i)g->boss_members[i]=(uint64_t)u32(q+12+8*i)|((uint64_t)u32(q+16+8*i)<<32);
        uint64_t members=g->boss_members[0]|g->boss_members[1];
        if(!g->boss_members[0] || !g->boss_members[1] || (g->boss_members[0]&g->boss_members[1]) ||
           (g->count<64 && (members>>g->count)))return 0;
        for(i=0;i<g->count;++i){unsigned type=g->actors[i].type;
            if(type==14 || type==15){++bosses;if(g->boss_actor!=i+1)return 0;}
            if((members&(UINT64_C(1)<<i)) && (type<5 || type>16 || type==14 || type==15))return 0;
        }
        if(bosses!=1)return 0;
        *at+=28;
    }
    if(switch_used!=(1u<<g->switch_count)-1)return 0;
    g->enabled=1;return 1;
}
