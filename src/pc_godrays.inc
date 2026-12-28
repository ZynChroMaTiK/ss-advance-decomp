/* Native adapters only: the fixed-point geometry/rasterizer and indexed blend
 * table are shared with the GBA path. Existing scene depth supplies occlusion. */
typedef struct GodrayJob {SsaPcRenderer *r;unsigned top,bottom;const SsaMapAssets *map;const Camera *camera;int failed;} GodrayJob;
static unsigned godray_index(SsaPcGeometry *cache,uint32_t color){
    unsigned key=((color>>19)&31)|((color>>6)&992)|((color<<7)&31744),bit=1u<<(key&7),i,best=0,error=UINT_MAX;
    if(!(cache->godray_valid[key>>3]&bit)){
        for(i=0;i<256;++i){unsigned c=cache->godray_palette.colors[i];
            int dr=(int)(key&31)-(int)(c&31),dg=(int)((key>>5)&31)-(int)((c>>5)&31),db=(int)(key>>10)-(int)((c>>10)&31);
            unsigned e=(unsigned)(dr*dr+dg*dg+db*db);if(e<error){best=i;error=e;}}
        cache->godray_nearest[key]=(uint8_t)best;cache->godray_valid[key>>3]|=(uint8_t)bit;
    }
    return cache->godray_nearest[key];
}
static void godray_span(void *context,const SsaGodraySpan *span){
    GodrayJob *job=context;SsaPcRenderer *r=job->r;SsaPcGeometry *cache=r->geometry;unsigned n;
    int64_t q=span->q,vq=span->vq,uq=span->uq;
    const Camera *c=job->camera;const SsaMapAssets *map=job->map;
    const uint8_t *line=map->data+map->lines+40*span->line;
    const uint8_t *a=map->data+map->vertices+4*u16(line),*b=map->data+map->vertices+4*u16(line+2);
    double nx=s16(b+2)-s16(a+2),ny=s16(a)-s16(b);
    double numerator=nx*(s16(a)-c->x)+ny*(s16(a+2)-c->y);
    double lateral=((double)span->x+.5-r->width*.5)/c->focal;
    double forward=c->pc-(r->height*.5-span->y-.5)/(c->focal*c->aspect)*c->ps;
    double step=(nx*c->cosine-ny*c->sine)/c->focal;
    double denominator=(nx*c->cosine-ny*c->sine)*lateral+(nx*c->sine+ny*c->cosine)*forward;
    if(span->y<job->top || span->y>=job->bottom)return;
    const uint8_t (*blend)[256]=span->upward?ssa_godray_lava_table(&cache->godray_palette,span->tint):cache->godray_palette.blend;
    if(r->device_frame==SSA_PC_FRAME_COMPOSING){
        SsaPcGodray ray={span->x,span->y,span->count,span->upward,span->bottom,span->top,
            span->q,span->vq,span->uq,span->dq,span->dvq,span->duq,numerator,denominator,step};
        if(!r->hardware->godray || r->hardware->godray(r->hardware->context,r,&ray,cache->godray_palette.colors,&blend[0][0])<0)job->failed=1;
        return;
    }
    for(n=0;n<span->count;++n,q+=span->dq,vq+=span->dvq,uq+=span->duq,denominator+=step){double depth;unsigned shade;
        if(fabs(denominator)<1e-12 || q/65536<=0)continue;
        depth=numerator/denominator;
        shade=ssa_godray_dither(q/65536,vq/65536,uq/65536,span->bottom,span->top);
        if(span->upward)shade=SSA_GODRAY_STEPS-shade;
        size_t at=(size_t)span->y*r->width+span->x+n;unsigned source,target;
        /* Compare the actual shared wall plane, not quantized inverse depth.
         * Fixed-point coverage/texels stay intact; coplanar masks lose ties. */
        if(!shade || depth<=0 || depth>r->depth[at]+0.001+r->depth[at]*0.000002)continue;
        source=godray_index(cache,r->pixels[at]);target=blend[shade][source];
        /* Preserve an unmodified reflected color when the palette has no
         * brighter match for this step, rather than quantizing a no-op. */
        if(target!=source)r->pixels[at]=rgb(cache->godray_palette.colors[target]);
    }
}
static SsaGodrayCamera godray_camera(const SsaPcRenderer *r,const SsaNativeGame *g,const Camera *c){
    SsaGodrayCamera camera={0};
    camera.materials=&g->godrays.materials;
    camera.x=(int32_t)(c->x*256);camera.y=(int32_t)(c->y*256);camera.z=(int32_t)(c->z*256);
    camera.sine=(int32_t)(c->sine*65536);camera.cosine=(int32_t)(c->cosine*65536);
    camera.pitch_sine=(int32_t)(c->ps*65536);camera.pitch_cosine=(int32_t)(c->pc*65536);
    camera.focal_x=(int32_t)(c->focal*256);
    camera.focal_y=(int32_t)(c->focal*c->aspect*256);camera.width=r->width;camera.height=r->height;
    camera.clip=c->clip;camera.clip_z=(int32_t)c->clip_z;
    return camera;
}
typedef struct GodrayCoverage {unsigned top,bottom,visible;} GodrayCoverage;
static void godray_coverage_span(void *context,const SsaGodraySpan *span){
    GodrayCoverage *coverage=context;
    if(span->count && span->y>=coverage->top && span->y<coverage->bottom)coverage->visible=1;
}
/* Conservative: any projected span keeps the CPU overlay path, even when it
 * could be hidden by scene depth. No stale reflection scratch is inspected. */
static int godrays_visible(const SsaPcRenderer *r,const SsaNativeGame *g,const Camera *c){
    SsaGodrayCamera camera=godray_camera(r,g,c);GodrayCoverage coverage={c->top,c->bottom,0};
    SsaGodrayOps ops={godray_coverage_span,&coverage};
    if(ssa_godrays_draw(&g->map,&camera,&ops)<0)return -1;
    return (int)coverage.visible;
}
static int godrays_draw(SsaPcRenderer *r,const SsaNativeGame *g,const Camera *c){
    SsaGodrayCamera camera=godray_camera(r,g,c);GodrayJob job={r,c->top,c->bottom,&g->map,c,0};SsaGodrayOps ops={godray_span,&job};int count;
    if(!r->geometry)return -1;
    if(!r->geometry->godray_palette.loaded || memcmp(r->geometry->godray_palette.colors,g->palette_effect.colors,512)){
        memset(r->geometry->godray_valid,0,sizeof r->geometry->godray_valid);
        memcpy(r->geometry->godray_palette.colors,g->palette_effect.colors,512);
        r->geometry->godray_palette.loaded=1;}
    if(!g->godrays.palette.loaded)return -1;
    if(memcmp(r->geometry->godray_palette.tint_colors,g->godrays.palette.tint_colors,512)){
        memcpy(r->geometry->godray_palette.tint_colors,g->godrays.palette.tint_colors,512);
        r->geometry->godray_palette.tint_valid=r->geometry->godray_palette.tint_next=0;}
    memcpy(r->geometry->godray_palette.blend,g->godrays.palette.blend,sizeof g->godrays.palette.blend);
    memcpy(r->geometry->godray_palette.lava_blend,g->godrays.palette.lava_blend,sizeof g->godrays.palette.lava_blend);
    count=ssa_godrays_draw(&g->map,&camera,&ops);if(count<0 || job.failed)return -1;
    r->godray_triangles=(uint64_t)count;return 1;
}
