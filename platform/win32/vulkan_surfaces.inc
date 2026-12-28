/* Surface art uses the existing content-checked texture cache, including mods.
 * Only small material/grid metadata and live boundary sectors change per pass. */
#include "ssa/lava_decals.h"
enum { SURFACE_WORDS=18720 };
static int surfaces(void *context,const SsaSurfaceDecals *decals,const SsaWaterRender *water){
    SsaVulkanRenderer *v=context;const SsaSurfaceDecals *d=decals?decals:water?water->decals:NULL;
    const uint32_t *edges=NULL;size_t edge_words=0;uint32_t *p;unsigned lava=0;
    if(!grow((void **)&v->cpu_surfaces,&v->surface_capacity,4,sizeof(uint32_t)))return -1;
    v->surface_words=4;memset(v->cpu_surfaces,0,16);
    if(!d || !d->loaded || !d->atlas || (water && water->distance_dither))return 1;
    /* Ambiguous authored lava colors need the CPU sector lookup. Keep its
     * validated fallback rather than shading an unrelated dry sector. */
    for(unsigned i=0;i<256;++i){if(d->lava_floor[i]==2)return 1;lava|=d->lava_floor[i];}
    const SsaWaterScene *scene=water?water->scene:d->edge_scene;
    if(scene && scene->edges){edges=ssa_water_edges_gpu(scene,&edge_words);if(!edges)return 1;}
    if((SURFACE_WORDS+edge_words)*4>v->properties.limits.maxStorageBufferRange)return 1;
    if(!grow((void **)&v->cpu_surfaces,&v->surface_capacity,SURFACE_WORDS+edge_words,sizeof(uint32_t)))return -1;
    p=v->cpu_surfaces;memset(p,0,32*4);v->surface_words=SURFACE_WORDS+edge_words;
    p[0]=(decals?1:0)|(water?2:0);p[1]=d->seed;p[2]=d->level;p[3]=water?water->frame:d->frame;
    p[5]=edges?SURFACE_WORDS:0;
    if(!texture_offset(v,(const uint8_t *)d->atlas->thresholds,sizeof(d->atlas->thresholds),1,&p[4]))return -1;
    for(unsigned id=0;id<13;++id){unsigned w,h,ink;const uint8_t *pixels;
        if((id>0 && id<8) || id==9)continue;
        if(ssa_decal_image_size(id,&w,&h,&ink)!=1)return -1;
        pixels=id==8 && !d->images[8]?d->images[9]:d->images[id];
        if(!pixels){if(!v->default_decals[id]){SsaSurfaceDecals base=*d;for(unsigned j=0;j<13;++j)base.images[j]=NULL;
                v->default_decals[id]=malloc((size_t)w*h);if(!v->default_decals[id] || ssa_decal_image_export(&base,id,v->default_decals[id],(size_t)w*h)!=1)return -1;}
            pixels=v->default_decals[id];}
        if(!texture_offset(v,pixels,w*h,1,&p[8+id]))return -1;
    }
    for(unsigned id=1;id<8;++id)p[8+id]=p[8];
    p[17]=p[16]; /* Legacy sheet IDs share the same GPU texture. */
    for(unsigned i=0;i<256;++i){p[32+i]=d->shades[i];p[288+i]=d->water_floor[i];
        p[544+i]=scene?scene->glints[i]:i;p[800+i]=scene?scene->ripples[i]:i;p[1056+i]=scene?scene->foam[i]:i;
        p[17696+i]=d->lava_floor[i];for(unsigned k=0;k<3;++k)p[17952+k*256+i]=d->lava_inks[k][i];}
    for(unsigned i=0;lava && i<2;++i){unsigned n=i?131072:65536,id=13+i;
        if(!v->default_decals[id]){v->default_decals[id]=malloc(n);
            if(!v->default_decals[id] || ssa_lava_decal_export(i,v->default_decals[id],n)!=1)return -1;}
        if(!texture_offset(v,v->default_decals[id],n,1,&p[8+id]))return -1;}
    for(unsigned i=0;i<8192;++i){p[1312+i]=((const uint8_t *)d->tiles)[i];p[9504+i]=((const uint8_t *)d->variations)[i];}
    if(edges)memcpy(p+SURFACE_WORDS,edges,edge_words*4);
    v->capture_reflection=water && water->reflections && v->target->hardware->reflection &&
        v->first_row==0 && v->end_row==v->target->height &&
        (((size_t)v->target->width*v->target->height+3)&~(size_t)3)<=(v->properties.limits.maxStorageBufferRange-1024)/20;
    return 1;
}
