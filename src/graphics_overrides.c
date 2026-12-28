#include "ssa/graphics_overrides.h"
#include "ssa/native_game.h"
#include "ssa/menu.h"
#include "ssa/netricsa.h"
#include "ssa/campaign_screen.h"
#include "preview_digest.h"
#include <stdlib.h>
#include <string.h>
static unsigned rd16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t rd32(const uint8_t *p){return rd16(p)|(uint32_t)rd16(p+2)<<16;}
static int within(size_t n,size_t at,size_t bytes){return at<=n && bytes<=n-at;}
static int menu_size(unsigned id,unsigned *w,unsigned *h,size_t *bytes){
    static const unsigned widths[]={256,192,8,72,240,240,256,128};
    static const unsigned heights[]={128,64,8,48,160,160,128,64};
    if(id<8){*w=widths[id];*h=heights[id];*bytes=id==6?16128:id==7?4032:(size_t)(*w)*(*h);}
    else if(id<39){*w=*h=id<31?64:128;*bytes=(size_t)(*w)*(*h);}
    else return 0;
    return 1;
}
void ssa_graphics_overrides_free(SsaGraphicsOverrides *p){if(p){free(p->storage);free(p->records);memset(p,0,sizeof *p);}}
int ssa_graphics_overrides_load(SsaGraphicsOverrides *out,const void *data,size_t n,const uint8_t *rom,size_t rn){
    static const uint8_t expected[32]={0xf3,0xea,0xfb,0x3c,0xb3,0xa7,0xe1,0x9d,0x4a,0x0d,0xaa,0xd8,0x7a,0x6d,0x60,0xe9,0x25,0x0b,0x2a,0x4e,0x10,0x75,0x77,0x9a,0xca,0x8a,0xf1,0xb1,0xe3,0x98,0x12,0x58};
    const uint8_t *p=data;SsaGraphicsOverrides next={0};SsaActorAssets *actors=NULL;SsaSpriteAssets *sprites=NULL;SsaTextureAssets textures={0};
    size_t at=48;uint8_t hash[32];unsigned i;uint64_t previous=0;
    if(!out || out->storage || out->records || !p || !rom || rn!=8388608 || n<48 || n>64u*1024u*1024u ||
       (memcmp(p,"SSAGFX01",8) && memcmp(p,"SSAGFX02",8) && memcmp(p,"SSAGFX03",8)) || rd32(p+12) || memcmp(p+16,expected,32))return -1;
    next.count=rd32(p+8);if(!next.count || next.count>4096)return -1;
    ssa_preview_sha256(rom,rn,hash);if(memcmp(hash,expected,32))return -1;
    next.records=calloc(next.count,sizeof *next.records);if(!next.records)return -1;
    for(i=0;i<next.count;++i){SsaGraphicsRecord *r=&next.records[i];unsigned w=0,h=0;size_t bytes=0;uint64_t key;
        if(!within(n,at,16))goto fail;
        r->kind=rd16(p+at);r->a=rd16(p+at+2);r->b=rd16(p+at+4);r->width=rd16(p+at+6);r->height=rd16(p+at+8);r->size=rd32(p+at+12);
        key=((uint64_t)r->kind<<32)|((uint64_t)r->a<<16)|r->b;
        if(rd16(p+at+10) || (i && key<=previous))goto fail;previous=key;at+=16;
        if(r->kind==0){const SsaTextureImage *im;
            if(!textures.loaded && ssa_texture_assets_load(&textures,rom,rn)!=1)goto fail;
            im=ssa_texture_assets_image(&textures,r->a,r->b/3,r->b%3);if(!im)goto fail;w=im->width;h=im->height;bytes=(size_t)w*h;
        }else if(r->kind==1){const SsaActorImage *im;unsigned a,b;
            if(!actors){actors=calloc(1,sizeof *actors);if(!actors || ssa_actor_assets_load(actors,rom,rn)!=1)goto fail;}
            if(r->a>=142 || !(im=ssa_actor_assets_image(actors,r->a,r->b)))goto fail;
            /* Only the first original reference is a target; aliases follow it. */
            for(a=0;a<=r->a;++a)for(b=0;b<actors->resources[a].count;++b){
                if(a==r->a && b+1>=r->b)break;
                if(actors->resources[a].images[b].rom_offset==im->rom_offset)goto fail;}
            w=im->width;h=im->height;bytes=(size_t)w*h;
        }else if(r->kind==2){const SsaSpriteImage *im;
            if(!sprites){sprites=calloc(1,sizeof *sprites);if(!sprites || ssa_sprite_assets_load(sprites,rom,rn)!=1)goto fail;}
            if(r->a>=311 || r->b)goto fail;im=&sprites->images[r->a];w=im->width;h=im->height;bytes=(size_t)im->tile_count*64;
        }else if(r->kind==3){if(r->a>1 || r->b>1)goto fail;w=640;h=r->b?60:120;bytes=(size_t)w*h;
        }else if(r->kind==4){if(r->b || !menu_size(r->a,&w,&h,&bytes))goto fail;
        }else if(r->kind==5){unsigned ink;
            if(p[7]=='1' || r->b || ssa_decal_image_size(r->a,&w,&h,&ink)!=1)goto fail;
            if(p[7]=='3' && r->a>=4 && r->a<8)goto fail;
            /* Earlier decal mods used49 cells. Admit those exact sheets and
             * select only their broad pieces when copying into game storage. */
            if(p[7]=='2' && r->a<8 && r->width==896 && r->height==896)w=h=896;
            if((r->a==8 || r->a==9) && r->width==256 && r->height==128)h=128;
            bytes=(size_t)w*h;next.decals=1;
        }else goto fail;
        if(r->width!=w || r->height!=h || r->size!=bytes || !within(n,at,bytes))goto fail;
        r->pixels=p+at;at+=bytes;
        if(r->kind==5){size_t j;unsigned ink=r->a<10?1:3;
            for(j=0;j<bytes;++j)if(r->pixels[j]>ink || (r->a<8 && j/w<128 && j%w<128 && r->pixels[j]))goto fail;
            if(r->a<8 && w==512)for(j=0;j<bytes;++j)
                if(j/w>=384 && j%w>=384 && r->pixels[j])goto fail;
        }
    }
    if(at!=n || next.decals!=(unsigned)(p[7]!='1'))goto fail;
    next.storage=malloc(n);if(!next.storage)goto fail;memcpy(next.storage,p,n);next.size=n;
    for(i=0;i<next.count;++i)next.records[i].pixels=next.storage+(next.records[i].pixels-p);
    ssa_texture_assets_free(&textures);if(actors){ssa_actor_assets_free(actors);free(actors);}if(sprites){ssa_sprite_assets_free(sprites);free(sprites);}*out=next;return 1;
fail:ssa_graphics_overrides_free(&next);ssa_texture_assets_free(&textures);if(actors){ssa_actor_assets_free(actors);free(actors);}if(sprites){ssa_sprite_assets_free(sprites);free(sprites);}return -1;
}
static uint64_t record_key(const SsaGraphicsRecord *r){return ((uint64_t)r->kind<<32)|((uint64_t)r->a<<16)|r->b;}
static int record_compare(const void *a,const void *b){uint64_t x=record_key(a),y=record_key(b);return x<y?-1:x>y;}
int ssa_graphics_overrides_merge(SsaGraphicsOverrides *out,const SsaGraphicsOverrides *layer){
    SsaGraphicsOverrides next={0};unsigned i,j,index[8192]={0};size_t at=0;
    if(!out || !layer || !layer->storage || !layer->records || layer->count>4096 || out->count>4096)return -1;
    next.records=calloc(4096,sizeof *next.records);if(!next.records)return -1;
    for(unsigned pass=0;pass<2;++pass){const SsaGraphicsOverrides *p=pass?layer:out;
        unsigned shared=0,stain=8;
        for(i=0;i<p->count;++i)if(p->records[i].kind==5 && (p->records[i].a<4 || p->records[i].a==8))shared|=1u<<p->records[i].a;
        for(i=0;i<p->count;++i)if(p->records[i].kind==5 && p->records[i].a<stain)stain=p->records[i].a;
        for(i=0;i<p->count;++i){SsaGraphicsRecord r=p->records[i];unsigned bucket;uint64_t key;
            /* Retain one stain sheet: lowest old ID wins within this layer.
             * A later layer can replace it through any legacy alias. */
            if(r.kind==5 && r.a<8){if(r.a!=stain)continue;r.a=0;}
            if(r.kind==5 && r.a==9){if(shared&(1u<<8))continue;r.a=8;}
            key=record_key(&r);bucket=(unsigned)((key*UINT64_C(11400714819323198485))>>51);
            while(index[bucket] && record_key(&next.records[index[bucket]-1])!=key)bucket=(bucket+1)&8191;
            j=index[bucket]?index[bucket]-1:next.count;
            if(j==4096)goto fail;
            if(j==next.count)++next.count;next.records[j]=r;index[bucket]=j+1;
        }
    }
    qsort(next.records,next.count,sizeof *next.records,record_compare);
    for(i=0;i<next.count;++i){size_t n=next.records[i].size;
        if(n>64u*1024u*1024u-next.size)goto fail;next.size+=n;next.decals|=next.records[i].kind==5;}
    next.storage=malloc(next.size?next.size:1);if(!next.storage)goto fail;
    for(i=0;i<next.count;++i){SsaGraphicsRecord *r=&next.records[i];memcpy(next.storage+at,r->pixels,r->size);r->pixels=next.storage+at;at+=r->size;}
    ssa_graphics_overrides_free(out);*out=next;return 1;
fail:ssa_graphics_overrides_free(&next);return -1;
}
static void copy_menu(const SsaGraphicsOverrides *p,unsigned id,void *out,size_t bytes){unsigned i;if(!p || !p->storage || !out)return;
    for(i=0;i<p->count;++i){const SsaGraphicsRecord *r=&p->records[i];if(r->kind==4 && r->a==id && r->size==bytes){memcpy(out,r->pixels,bytes);return;}}}
unsigned ssa_graphics_overrides_family_mask(const SsaGraphicsOverrides *p){
    unsigned i,mask=0;if(!p || !p->storage)return 0;
    for(i=0;i<p->count;++i){const SsaGraphicsRecord *r=&p->records[i];
        if(r->kind==0 || r->kind==3)mask|=1u<<r->a;else mask|=3;
    }return mask;
}
static int apply(const SsaGraphicsOverrides *p,SsaNativeGame *g,unsigned arena){unsigned i,a,b,stain=8;size_t decal_bytes=0,decal_offset=0;uint8_t *decal_storage=NULL;
    if(!p || !p->storage || !g || !g->loaded || g->frame_game.counter || g->arena_mode!=arena || g->game.updating)return -1;
    for(i=0;i<p->count;++i)if(p->records[i].kind==5 && p->records[i].a<stain)stain=p->records[i].a;
    for(i=0;i<p->count;++i)if(p->records[i].kind==5){unsigned w,h,ink;size_t size;
        if(p->records[i].a<8 && p->records[i].a!=stain)continue;
        if(ssa_decal_image_size(p->records[i].a,&w,&h,&ink)!=1)return -1;
        size=(size_t)w*h;decal_bytes+=size>p->records[i].size?size:p->records[i].size;}
    if(decal_bytes && !(decal_storage=malloc(decal_bytes)))return -1;
    free(g->decal_storage);g->decal_storage=decal_storage;for(i=0;i<13;++i)g->surface_decals.images[i]=NULL;
    for(i=0;i<p->count;++i){const SsaGraphicsRecord *r=&p->records[i];
        /* Custom maps own their walls, skies and world palette. Shared ROM
         * actors/weapons/UI and semantic-ink decals can still be layered. */
        if(g->room_preview && (r->kind==0 || r->kind==3))continue;
        if(r->kind==0){const SsaTextureImage *im=ssa_texture_assets_image(&g->textures,r->a,r->b/3,r->b%3);if(!im)return -1;memcpy(im->pixels,r->pixels,r->size);
        }else if(r->kind==1){const SsaActorImage *im=ssa_actor_assets_image(&g->actor_assets,r->a,r->b);uint32_t offset;if(!im)return -1;offset=im->rom_offset;
            for(a=0;a<142;++a)for(b=0;b<g->actor_assets.resources[a].count;++b){SsaActorImage *dest=&g->actor_assets.resources[a].images[b];if(dest->rom_offset==offset){size_t k;
                if(g->map.sector_tree)for(k=0;k<r->size;++k)dest->pixels[k]=g->custom_actor_palette[r->pixels[k]];
                else memcpy(dest->pixels,r->pixels,r->size);}}
        }else if(r->kind==2)memcpy(g->sprite_assets.images[r->a].tiles,r->pixels,r->size);
        else if(r->kind==3){uint8_t *dest=r->b?g->sky.upper[r->a]:g->sky.pixels[r->a];
            for(a=0;a<r->height;++a)for(b=0;b<768;++b)dest[a*768+b]=r->pixels[a*640+b%640];
            /* Old lower-only skies retain their old top-edge fill. A separate
             * upper target in this merged layer enables the new artwork. */
            g->sky.upper_enabled[r->a]=r->b;}
        else if(r->kind==5){uint8_t *dest=decal_storage+decal_offset;unsigned id=r->a;size_t size=r->size;
            if(id<8){if(id!=stain)continue;id=0;}
            if(id==9){id=8;if(g->surface_decals.images[id])continue;}
            if(r->a<8 && r->width==896){
                memset(dest,0,512*512);
                for(a=0;a<SSA_SURFACE_DECAL_TILES;++a){unsigned old=ssa_surface_stain_legacy_tile(a);
                    for(b=0;b<128;++b)memcpy(dest+(a/4*128+b)*512+a%4*128,
                        r->pixels+(old/7*128+b)*896+old%7*128,128);}
            }else if((id==8 || id==9) && r->height==128){
                size=256*256;
                for(a=0;a<256;++a)memcpy(dest+a*256,r->pixels+(a/2)*256,256);
            }else memcpy(dest,r->pixels,r->size);
            g->surface_decals.images[id]=dest;
            if(id==0)for(a=1;a<8;++a)g->surface_decals.images[a]=dest;
            if(id==8){
                /* Old rows remain addressable aliases, never alternate art. */
                for(a=32;a<256;++a)memcpy(dest+a*256,dest+(a%32)*256,256);
                g->surface_decals.images[9]=dest;}
            decal_offset+=size;}
    }
    copy_menu(p,7,g->hud_text.pixels,sizeof g->hud_text.pixels);
    return ssa_sprite_cache_reset(&g->cache,&g->sprites);
}
int ssa_graphics_overrides_apply(const SsaGraphicsOverrides *p,SsaNativeGame *g){return apply(p,g,0);}
int ssa_graphics_overrides_apply_arena(const SsaGraphicsOverrides *p,SsaNativeGame *g){
    if(apply(p,g,1)!=1)return -1;
    /* Extra shirt colors derive from the freshly replaced white source bank. */
    return ssa_actor_assets_player_colors(&g->actor_assets,g->palette_effect.colors);
}
void ssa_graphics_overrides_map(const SsaGraphicsOverrides *p,SsaMapView *v){if(!v)return;
    copy_menu(p,v->level<6?4:5,v->background,sizeof v->background);copy_menu(p,6,v->fonts,16128);copy_menu(p,7,v->fonts+16128,4032);}
void ssa_graphics_overrides_menu(const SsaGraphicsOverrides *p,SsaMenu *m){if(!m)return;
    copy_menu(p,0,m->tiles,sizeof m->tiles);copy_menu(p,1,m->logo,sizeof m->logo);copy_menu(p,2,m->grid,sizeof m->grid);ssa_graphics_overrides_map(p,&m->canvas);}
void ssa_graphics_overrides_netricsa(const SsaGraphicsOverrides *p,SsaNetricsa *s){unsigned i;if(!s)return;
    copy_menu(p,0,s->tiles,sizeof s->tiles);copy_menu(p,3,s->frame_tiles,sizeof s->frame_tiles);copy_menu(p,7,s->fonts,sizeof s->fonts);
    for(i=0;i<23;++i)copy_menu(p,8+i,s->images[i],4096);}
void ssa_graphics_overrides_story(const SsaGraphicsOverrides *p,SsaCampaignScreen *s){unsigned i;if(!s || s->custom_count)return;
    copy_menu(p,0,s->tiles,sizeof s->tiles);copy_menu(p,7,s->fonts,sizeof s->fonts);for(i=0;i<8;++i)copy_menu(p,31+i,s->panels[i],16384);}
