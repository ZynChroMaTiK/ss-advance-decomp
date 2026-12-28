static int preview_object_place(SsaRoomPreview *r,unsigned i,int x,int y,int z,unsigned h,unsigned radius,unsigned height){
    const SsaMapAssets *m=&r->map;unsigned j,sd;size_t k;int sector=-1;
        if(m->sector_tree){
            sector=ssa_map_sector(m,x*65536,y*65536);
            if(sector>=0){
                const uint8_t *leaf=m->data+m->leaves+8*sector;
                MpPoint pos={x,y};
                for(k=0;k<u16(leaf);k++){
                    const uint8_t *edge=m->data+m->segments+16*(u16(leaf+2)+k);
                    if(mp_between(mp_vertex(m,u16(edge)),mp_vertex(m,u16(edge+2)),pos))return 0;
                }
            }
        }else for(j=0;j<m->sector_count;++j){unsigned inside=1;MpPoint pos={x,y};
            for(k=0;k<m->line_count;++k){const uint8_t *line=m->data+m->lines+40*k;
                for(sd=0;sd<2;++sd)if(u16(line+12+2*sd)==j){
                    MpPoint a=mp_vertex(m,u16(line+2*sd)),b=mp_vertex(m,u16(line+2*(sd^1)));
                    double c=mp_cross(a,b,pos),dx=b.x-a.x,dy=b.y-a.y;
                    if(c>=0 || (!m->sector_tree && c*c<(double)radius*radius*(dx*dx+dy*dy)))inside=0;
                }
            }
            if(inside){if(sector>=0)return 0;sector=(int)j;}
        }
        if(sector<0)return 0;
        {const uint8_t *s=m->data+m->sectors+20*sector;
         if(z<s16(s) || z+(int)(height>2*h?height:2*h)>s16(s+2))return 0;}
        if(radius){int64_t dx=x-r->start.x,dy=y-r->start.y;
            if(dx*dx+dy*dy<(int64_t)(radius+32)*(radius+32))return 0;
            for(j=0;!m->sector_tree && j<i;++j){const SsaEntity *b=&r->objects[j].entity;int br=b->radius/65536,bz=b->body.z/65536,bh=b->body.height/65536;
                dx=x-b->body.x/65536;dy=y-b->body.y/65536;
                if(br && z<bz+bh && bz<z+(int)height && dx*dx+dy*dy<(int64_t)(radius+br)*(radius+br))return 0;
            }
        }
    return 1;
}
/* Map-preview/2 extension, admitted only after sector validation.
 * Every placement carries its own bounded image; no ROM pointer/index patching. */
static int preview_objects(SsaRoomPreview *r,const uint8_t *p,size_t size,size_t *at){
    unsigned limit=r->map.wide_coordinates?512:128;
    unsigned i,count;const SsaMapAssets *m=&r->map;
    if(!span(size,*at,4))return 0;
    count=u16(p+*at);if(!count || count>(m->wide_coordinates?(unsigned)SSA_ACTOR_STATIC_LIMIT:m->sector_tree?64u:16u) || u16(p+*at+2))return 0;
    *at+=4;r->object_count=count;
    for(i=0;i<count;++i){SsaSpawnObject *o=&r->objects[i];SsaActorImage *im=&r->images[i];
        int x,y,z;unsigned w,h,radius,height,visible=0;size_t bytes,k;
        if(!span(size,*at,16))return 0;
        x=s16(p+*at);y=s16(p+*at+2);z=s16(p+*at+4);
        w=u16(p+*at+6);h=u16(p+*at+8);radius=u16(p+*at+10);height=u16(p+*at+12);
        bytes=(size_t)w*h;
        if(w<8 || w>limit || (w&1) || h<8 || h>limit || radius>(r->map.wide_coordinates?128u:32u) || height>(r->map.wide_coordinates?1024u:256u) ||
           (!radius)!=(!height) || u16(p+*at+14) || !span(size,*at+16,bytes))return 0;
        if(!preview_object_place(r,i,x,y,z,h,radius,height))return 0;
        for(k=0;k<bytes;++k)visible|=p[*at+16+k];
        if(!visible)return 0;
        im->width=(uint16_t)w;im->height=(uint16_t)h;
        im->origin_x=-(int16_t)(w/2);im->origin_y=-(int16_t)h;
        im->pixels=malloc(bytes);if(!im->pixels)return 0;
        memcpy(im->pixels,p+*at+16,bytes);*at+=16+bytes;
        o->entity.type=SSA_ENTITY_STATIC_SPRITE;o->entity.body.flags=0x820;
        o->entity.body.x=x*65536;o->entity.body.y=y*65536;o->entity.body.z=z*65536;
        o->entity.radius=(int32_t)radius*65536;o->entity.body.height=(int32_t)height*65536;
        o->animation=(uint16_t)(SSA_ACTOR_STATIC_FIRST+i);
    }
    return 1;
}

/* Shared direction-major image banks. Timing is active 60 Hz game ticks, never
 * the render rate; these objects have no controllers or script callbacks. */
static int preview_decorations(SsaRoomPreview *r,const uint8_t *p,size_t size,size_t *at){
    unsigned i,j,k,count,banks,any=0,used[SSA_ACTOR_STATIC_LIMIT]={0};size_t total=0;
    unsigned limit=r->map.wide_coordinates?512:128;
    if(!span(size,*at,12) || memcmp(p+*at,"SSADECO1",8))return 0;
    count=u16(p+*at+8);banks=u16(p+*at+10);*at+=12;
    if(!count || count>(r->map.wide_coordinates?SSA_ACTOR_STATIC_LIMIT:64u) || !banks || banks>count)return 0;
    r->object_count=count;r->decoration_count=banks;
    for(i=0;i<banks;++i){SsaActorResource *a=&r->decorations[i];unsigned w,h,dirs,frames,steps,loop;size_t bytes;
        if(!span(size,*at,12))return 0;
        w=u16(p+*at);h=u16(p+*at+2);dirs=u16(p+*at+4);frames=u16(p+*at+6);steps=u16(p+*at+8);loop=u16(p+*at+10);*at+=12;
        if(w<8 || w>limit || (w&1) || h<8 || h>limit || (dirs!=1 && dirs!=8) || !frames || frames>32 || !steps || steps>64 || loop>1)return 0;
        bytes=(size_t)w*h;total+=bytes*dirs*frames;
        if(total>6u*1024u*1024u || !span(size,*at,4u*steps+bytes*dirs*frames))return 0;
        a->directions=(uint16_t)dirs;a->frames=(uint8_t)frames;a->count=(uint16_t)(dirs*frames);a->mip_flags=2;
        a->decorative=1;a->sequence_count=(uint8_t)steps;a->sequence_loop=(uint8_t)loop;
        for(j=0;j<steps;++j){unsigned f=u16(p+*at),ticks=u16(p+*at+2);*at+=4;
            if(f>=frames || !ticks || ticks>3600)return 0;
            a->sequence_frames[j]=(uint16_t)f;a->sequence_ticks[j]=(uint16_t)ticks;a->sequence_duration+=ticks;}
        a->images=calloc(a->count,sizeof(*a->images));if(!a->images)return 0;
        for(j=0;j<a->count;++j){SsaActorImage *im=&a->images[j];unsigned visible=0;
            for(k=0;k<bytes;++k)visible|=p[*at+k];if(!visible)return 0;
            im->width=(uint16_t)w;im->height=(uint16_t)h;im->origin_x=-(int16_t)(w/2);im->origin_y=-(int16_t)h;
            im->pixels=malloc(bytes);if(!im->pixels)return 0;memcpy(im->pixels,p+*at,bytes);*at+=bytes;
        }
        if(dirs>1 || frames>1 || steps>1)any=1;
    }
    if(!any || !span(size,*at,16u*count))return 0;
    for(i=0;i<count;++i){SsaSpawnObject *o=&r->objects[i];SsaActorResource *a;
        int x=s16(p+*at),y=s16(p+*at+2),z=s16(p+*at+4);
        unsigned radius=u16(p+*at+6),height=u16(p+*at+8),bank=u16(p+*at+10),facing=p[*at+14];
        if(bank>=banks || u16(p+*at+12) || p[*at+15] || radius>(r->map.wide_coordinates?128u:32u) || height>(r->map.wide_coordinates?1024u:256u) || (!radius)!=(!height))return 0;
        a=&r->decorations[bank];used[bank]=1;
        if(!preview_object_place(r,i,x,y,z,a->images[0].height,radius,height))return 0;
        o->entity.type=SSA_ENTITY_STATIC_SPRITE;o->entity.body.flags=0x820;
        o->entity.body.x=x*65536;o->entity.body.y=y*65536;o->entity.body.z=z*65536;
        o->entity.radius=(int32_t)radius*65536;o->entity.body.height=(int32_t)height*65536;
        o->animation=(uint16_t)(SSA_ACTOR_STATIC_FIRST+bank);o->facing=(uint8_t)facing;*at+=16;
    }
    for(i=0;i<banks;++i)if(!used[i])return 0;
    return 1;
}
