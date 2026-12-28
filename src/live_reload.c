#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/campaign_preview.h"
#include <stdlib.h>
#include <string.h>

/* Compare metadata before any writes. Addresses stay stable for renderer/world
 * borrows; Vulkan's per-frame byte comparison uploads changed image content. */
static int texture(const SsaTextureImage *a,const SsaTextureImage *b,int copy)
{
    if(a->width!=b->width || a->height!=b->height || a->rom_offset!=b->rom_offset ||
       memcmp(a->name,b->name,8) || !a->pixels || !b->pixels)return 0;
    if(copy)memcpy(a->pixels,b->pixels,(size_t)a->width*a->height);return 1;
}
static int textures(SsaTextureAssets *a,const SsaTextureAssets *b,int copy)
{
    unsigned f,m,i;
    if(a->loaded!=b->loaded)return 0;
    for(f=0;f<2;++f){
        const SsaTextureFamily *x=&a->families[f],*y=&b->families[f];
        if((x->mip_indices!=NULL)!=(y->mip_indices!=NULL))return 0;
        for(m=0;m<3;++m){const SsaTextureArchive *p=&x->archives[m],*q=&y->archives[m];
            if(p->count!=q->count || p->rom_offset!=q->rom_offset)return 0;
            for(i=0;i<p->count;++i)if(!texture(&p->images[i],&q->images[i],copy))return 0;
        }
        if(x->mip_indices && memcmp(x->mip_indices,y->mip_indices,
            x->archives[0].count*sizeof(*x->mip_indices)))return 0;
    }
    return 1;
}
static int image(const SsaActorImage *a,const SsaActorImage *b,int copy)
{
    if(a->width!=b->width || a->height!=b->height || a->origin_x!=b->origin_x || a->origin_y!=b->origin_y ||
       a->rom_offset!=b->rom_offset || !a->pixels || !b->pixels)return 0;
    if(copy)memcpy(a->pixels,b->pixels,(size_t)a->width*a->height);return 1;
}
static int resource(SsaActorResource *a,const SsaActorResource *b,int copy)
{
    SsaActorResource x=*a,y=*b;unsigned i;x.images=y.images=NULL;
    if(memcmp(&x,&y,sizeof x))return 0;
    for(i=0;i<a->count;++i)if(!image(&a->images[i],&b->images[i],copy))return 0;return 1;
}
static int room_equal(SsaRoomPreview *a,const SsaRoomPreview *b)
{
    unsigned i;
    if(a->map.size!=b->map.size || memcmp(a->map.data,b->map.data,a->map.size) ||
       a->map.sector_tree!=b->map.sector_tree || a->map.wide_coordinates!=b->map.wide_coordinates ||
       a->map.masked_portals!=b->map.masked_portals ||
       memcmp(&a->start,&b->start,sizeof a->start) || a->heading!=b->heading ||
       memcmp(a->palette,b->palette,sizeof a->palette) ||
       a->object_count!=b->object_count || a->decoration_count!=b->decoration_count ||
       memcmp(a->objects,b->objects,sizeof a->objects) || !textures(&a->textures,&b->textures,0))return 0;
    /* Only sky pixels may change inside the declarative gameplay block. All
     * parsed structs are zero-initialized by the same bounded native reader. */
    memcpy(a->gameplay.sky_pixels,b->gameplay.sky_pixels,sizeof a->gameplay.sky_pixels);
    if(memcmp(&a->gameplay,&b->gameplay,sizeof a->gameplay))return 0;
    if(a->decoration_count){for(i=0;i<a->decoration_count;++i)
        if(!resource(&a->decorations[i],&b->decorations[i],0))return 0;
    }else for(i=0;i<a->object_count;++i)if(!image(&a->images[i],&b->images[i],0))return 0;
    return 1;
}
int ssa_native_game_reload_art(SsaNativeGame *g,const void *zip,size_t size)
{
    SsaRoomPreview *old=NULL,*next=NULL;uint8_t *baseline=NULL;int result=-1;unsigned i,k,x,y;
    if(!g || !g->rom || !g->room_preview || g->coop_entry || g->game.updating || !g->reload_map)return -1;
    old=calloc(1,sizeof(*old));next=calloc(1,sizeof(*next));if(!old || !next)goto done;
    if(ssa_room_preview_load(old,g->reload_map,g->reload_map_size)!=1 || ssa_room_preview_load(next,zip,size)!=1)goto done;
    result=0;
    if(!room_equal(old,next) || !textures(&g->textures,&next->textures,0))goto done;
    for(i=0;i<(next->decoration_count?next->decoration_count:next->object_count);++i){SsaActorResource *r=&g->actor_assets.resources[SSA_ACTOR_STATIC_FIRST+i];
        if(next->decoration_count){if(!resource(r,&next->decorations[i],0))goto done;}
        else if(r->count!=1 || !image(&r->images[0],&next->images[i],0))goto done;
    }
    baseline=malloc(size);if(!baseline){result=-1;goto done;}memcpy(baseline,zip,size);
    /* Commit: no allocation, validation, callbacks or possible failure below. */
    textures(&g->textures,&next->textures,1);
    for(i=0;i<(next->decoration_count?next->decoration_count:next->object_count);++i){SsaActorResource *r=&g->actor_assets.resources[SSA_ACTOR_STATIC_FIRST+i];
        if(next->decoration_count)resource(r,&next->decorations[i],1);else image(&r->images[0],&next->images[i],1);}
    if(g->custom.sky){memcpy(g->custom.sky_pixels,next->gameplay.sky_pixels,sizeof g->custom.sky_pixels);
        for(k=0;k<2;++k)for(y=0;y<120;++y)for(x=0;x<768;++x)
            g->sky.pixels[k][y*768+x]=g->custom.sky_pixels[y*640+x%640];}
    free(g->reload_map);g->reload_map=baseline;g->reload_map_size=size;baseline=NULL;result=1;
done:
    if(old){ssa_room_preview_free(old);free(old);}if(next){ssa_room_preview_free(next);free(next);}free(baseline);return result;
}
static int bytes_equal(const void *a,size_t na,const void *b,size_t nb)
{return na==nb && (!na || (a && b && !memcmp(a,b,na)));}
int ssa_campaign_preview_reload_art(SsaCampaignPreview *c,SsaNativeGame *g,const SsaCampaignPreview *n)
{
    SsaCampaignPreview *a=NULL,*b=NULL;uint8_t *copy=NULL;unsigned i,index;int result=-1;
    if(!c || !n || c->active!=g || !c->storage || !n->storage || c->index>=c->count)return -1;
    index=c->index;result=0;
    if(c->count!=n->count || c->panel_count!=n->panel_count || c->event_music_count!=n->event_music_count ||
       !bytes_equal(c->sounds.storage,c->sounds.size,n->sounds.storage,n->sounds.size))return 0;
    for(i=0;i<c->count;++i){
        if(i!=index && !bytes_equal(c->maps[i],c->map_sizes[i],n->maps[i],n->map_sizes[i]))return 0;
        if(!bytes_equal(c->music[i],c->music_sizes[i],n->music[i],n->music_sizes[i]))return 0;
    }
    for(i=0;i<c->event_music_count;++i)if(!bytes_equal(c->event_tracks[i],c->event_sizes[i],n->event_tracks[i],n->event_sizes[i]))return 0;
    for(i=0;i<c->panel_count;++i){const SsaModPanel *x=&c->panels[i],*y=&n->panels[i];
        if(strcmp(x->title,y->title) || strcmp(x->text,y->text) ||
           !bytes_equal(x->pixels,x->image?32768:0,y->pixels,y->image?32768:0))return 0;}
    a=malloc(sizeof(*a));b=malloc(sizeof(*b));if(!a || !b){result=-1;goto done;}
    *a=*c;*b=*n;
    for(i=0;i<2;++i){SsaCampaignPreview *p=i?b:a;
        p->storage=NULL;p->size=0;memset(p->reload_maps,0,sizeof p->reload_maps);
        for(unsigned j=0;j<SSA_CAMPAIGN_PREVIEW_MAPS;++j)p->maps[j]=p->music[j]=NULL;
        for(unsigned j=0;j<64;++j)p->event_tracks[j]=NULL;
        p->map_sizes[index]=0;
        memset(&p->sounds,0,sizeof p->sounds);memset(p->identity,0,sizeof p->identity);
        p->index=p->complete=p->has_entry=0;memset(&p->entry,0,sizeof p->entry);p->active=NULL;
        for(unsigned j=0;j<p->panel_count;++j){p->panels[j].title=p->panels[j].text=NULL;p->panels[j].pixels=NULL;}
    }
    if(memcmp(a,b,sizeof(*a)))goto done;
    copy=malloc(n->map_sizes[index]);if(!copy){result=-1;goto done;}
    memcpy(copy,n->maps[index],n->map_sizes[index]);
    result=ssa_native_game_reload_art(g,copy,n->map_sizes[index]);
    if(result==1){free(c->reload_maps[index]);c->maps[index]=c->reload_maps[index]=copy;copy=NULL;
        c->map_sizes[index]=n->map_sizes[index];memcpy(c->identity,n->identity,sizeof c->identity);}
done:free(a);free(b);free(copy);return result;
}
