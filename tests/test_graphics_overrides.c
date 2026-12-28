#include "ssa/runtime_mod.h"
#include "ssa/menu.h"
#include "ssa/netricsa.h"
#include "ssa/campaign_screen.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"graphics line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *n){FILE *f=fopen(path,"rb");long len;uint8_t *p;CHECK(f && !fseek(f,0,SEEK_END));len=ftell(f);CHECK(len>0);rewind(f);p=malloc((size_t)len);CHECK(p && fread(p,1,(size_t)len,f)==(size_t)len);fclose(f);*n=(size_t)len;return p;}
static void single_stain_checks(const uint8_t *rom,size_t rn){
    enum { SIZE=512*512 };unsigned ids[3]={7,0,3};
    uint8_t *pixels=calloc(3*SIZE,1),*copy=malloc(SIZE);SsaNativeGame *g=calloc(1,sizeof *g);
    SsaGraphicsOverrides layer={0},merged={0};SsaGraphicsRecord records[3]={{0}};
    CHECK(pixels && copy && g);memset(pixels,1,SIZE);memset(pixels+2*SIZE,1,SIZE);
    for(unsigned i=0;i<3;++i){records[i].kind=5;records[i].a=ids[i];records[i].width=records[i].height=512;
        records[i].size=SIZE;records[i].pixels=pixels+i*SIZE;}
    layer.storage=pixels;layer.records=records;layer.count=3;
    CHECK(ssa_graphics_overrides_merge(&merged,&layer)==1 && merged.count==1 && merged.records[0].a==0);
    CHECK(!memcmp(merged.records[0].pixels,pixels+SIZE,SIZE));
    CHECK(ssa_native_game_init(g,rom,rn,0)==1 && ssa_graphics_overrides_apply(&layer,g)==1);
    for(unsigned id=0;id<8;++id){CHECK(g->surface_decals.images[id]==g->surface_decals.images[0]);
        CHECK(ssa_decal_image_export(&g->surface_decals,id,copy,SIZE)==1 && !memcmp(copy,pixels+SIZE,SIZE));}
    /* A later legacy-only layer replaces the sole sheet for every alias. */
    layer.count=1;
    CHECK(ssa_graphics_overrides_merge(&merged,&layer)==1 && merged.count==1 && merged.records[0].a==0);
    CHECK(!memcmp(merged.records[0].pixels,pixels,SIZE));
    CHECK(ssa_graphics_overrides_apply(&layer,g)==1);
    for(unsigned id=0;id<8;++id){CHECK(g->surface_decals.images[id]==g->surface_decals.images[0]);
        CHECK(ssa_decal_image_export(&g->surface_decals,id,copy,SIZE)==1 && !memcmp(copy,pixels,SIZE));}
    ssa_graphics_overrides_free(&merged);ssa_native_game_free(g);free(g);free(copy);free(pixels);
}
static void shared_edge_checks(const uint8_t *rom,size_t rn){
    uint8_t *pixels=calloc(2*256*256,1),*copy=malloc(256*256);SsaNativeGame *g=calloc(1,sizeof *g);
    SsaGraphicsOverrides layer={0},merged={0};SsaGraphicsRecord records[2]={{0}};
    CHECK(pixels && copy && g);memset(pixels+256*32,1,2*256*256-256*32);
    for(unsigned i=0;i<2;++i){records[i].kind=5;records[i].a=8+i;records[i].width=records[i].height=256;
        records[i].size=256*256;records[i].pixels=pixels+i*256*256;}
    layer.storage=pixels;layer.records=records;layer.count=2;
    CHECK(ssa_graphics_overrides_merge(&merged,&layer)==1 && merged.count==1 && merged.records[0].a==8 && !merged.records[0].pixels[0]);
    CHECK(ssa_native_game_init(g,rom,rn,0)==1);
    /* A conflicting old pair picks floor art for both, with owned shared storage. */
    CHECK(ssa_graphics_overrides_apply(&layer,g)==1 && g->surface_decals.images[8]==g->surface_decals.images[9]);
    CHECK(ssa_decal_image_export(&g->surface_decals,9,copy,256*256)==1);
    for(unsigned at=0;at<256*256;++at)CHECK(!copy[at] && !g->surface_decals.images[8][at]);
    /* A later ceiling-only layer still replaces the shared art. */
    layer.records=records+1;layer.count=1;
    CHECK(ssa_graphics_overrides_merge(&merged,&layer)==1 && merged.count==1 && merged.records[0].a==8 && merged.records[0].pixels[0]==1);
    CHECK(ssa_graphics_overrides_apply(&layer,g)==1 && g->surface_decals.images[8]==g->surface_decals.images[9]);
    CHECK(ssa_decal_image_export(&g->surface_decals,8,copy,256*256)==1 && !memcmp(copy,pixels+256*256,256*256));
    ssa_graphics_overrides_free(&merged);ssa_native_game_free(g);free(g);free(copy);free(pixels);
}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom,*data;SsaRuntimeMod mod={0};unsigned level,i,j;
    CHECK(argc>=3);rom=read_file(argv[1],&rn);data=read_file(argv[2],&n);
    single_stain_checks(rom,rn);shared_edge_checks(rom,rn);
    CHECK(ssa_runtime_mod_load(&mod,data,n,rom,rn)==1 && mod.kind==SSA_MOD_GRAPHICS && mod.graphics.count>=8);
    {SsaGraphicsOverrides combined={0},later={0};SsaGraphicsRecord changed=mod.graphics.records[0];uint8_t *pixels=malloc(changed.size);
        CHECK(pixels);memcpy(pixels,changed.pixels,changed.size);pixels[0]^=1;changed.pixels=pixels;
        later.storage=pixels;later.records=&changed;later.count=1;
        CHECK(ssa_graphics_overrides_merge(&combined,&mod.graphics)==1);
        CHECK(ssa_graphics_overrides_merge(&combined,&later)==1);
        CHECK(combined.count<=mod.graphics.count && combined.records[0].pixels[0]==pixels[0]);
        free(pixels);CHECK(combined.records[0].pixels[0]==(uint8_t)(mod.graphics.records[0].pixels[0]^1));
        for(i=1;i<combined.count;++i){const SsaGraphicsRecord *r=&combined.records[i];unsigned found=0;
            for(j=0;j<mod.graphics.count;++j){const SsaGraphicsRecord *o=&mod.graphics.records[j];
                unsigned a=o->a;if(o->kind==5 && a<8)a=0;
                if(o->kind==5 && a==9)a=8;
                if(o->kind==r->kind && a==r->a && o->b==r->b){CHECK(!memcmp(o->pixels,r->pixels,r->size));found=1;break;}}
            CHECK(found);}
        CHECK(ssa_graphics_overrides_merge(&combined,&mod.graphics)==1);
        CHECK(!memcmp(combined.records[0].pixels,mod.graphics.records[0].pixels,changed.size));ssa_graphics_overrides_free(&combined);
    }
    for(i=3;i<(unsigned)argc;++i){SsaRuntimeMod bad={0};size_t size;uint8_t *b=read_file(argv[i],&size);CHECK(ssa_runtime_mod_load(&bad,b,size,rom,rn)==-1 && !bad.graphics.storage);free(b);}
    for(level=0;level<=6;level+=3){SsaNativeGame *g=calloc(1,sizeof *g);SsaPcRenderer r={0};CHECK(g);
        CHECK(ssa_native_game_init(g,rom,rn,level)==1);CHECK(ssa_graphics_overrides_apply(&mod.graphics,g)==1);
        g->arena_mode=1;CHECK(ssa_graphics_overrides_apply(&mod.graphics,g)==-1);g->arena_mode=0;
        for(i=0;i<mod.graphics.count;++i){const SsaGraphicsRecord *p=&mod.graphics.records[i];
            if(p->kind==0){const SsaTextureImage *im=ssa_texture_assets_image(&g->textures,p->a,p->b/3,p->b%3);CHECK(im && !memcmp(im->pixels,p->pixels,p->size));}
            if(p->kind==1){const SsaActorImage *im=ssa_actor_assets_image(&g->actor_assets,p->a,p->b);CHECK(im && !memcmp(im->pixels,p->pixels,p->size));
                for(j=0;j<142;++j)for(unsigned k=0;k<g->actor_assets.resources[j].count;++k){const SsaActorImage *alias=&g->actor_assets.resources[j].images[k];if(alias->rom_offset==im->rom_offset)CHECK(!memcmp(alias->pixels,p->pixels,p->size));}}
            if(p->kind==2)CHECK(!memcmp(g->sprite_assets.images[p->a].tiles,p->pixels,p->size));
            if(p->kind==5){unsigned w,h,ink;uint8_t *copy;
                if(p->a<8)for(unsigned k=0;k<mod.graphics.count;++k)
                    if(mod.graphics.records[k].kind==5 && mod.graphics.records[k].a<p->a)p=&mod.graphics.records[k];
                if(p->a<8)for(unsigned k=1;k<8;++k)CHECK(g->surface_decals.images[0]==g->surface_decals.images[k]);
                if(p->a==9)for(unsigned k=0;k<mod.graphics.count;++k)
                    if(mod.graphics.records[k].kind==5 && mod.graphics.records[k].a==8){p=&mod.graphics.records[k];break;}
                if(p->a==8 || p->a==9)CHECK(g->surface_decals.images[8]==g->surface_decals.images[9]);
                CHECK(ssa_decal_image_size(p->a,&w,&h,&ink)==1);copy=malloc((size_t)w*h);
                CHECK(copy && g->decal_storage && g->surface_decals.images[p->a]!=p->pixels);
                CHECK(ssa_decal_image_export(&g->surface_decals,p->a,copy,(size_t)w*h)==1);
                if(p->a<8 && p->width==896){
                    for(j=0;j<w*h;++j){unsigned tile=j/w/128*4+j%w/128,old=ssa_surface_stain_legacy_tile(tile);
                        CHECK(copy[j]==(tile==15?0:p->pixels[(old/7*128+j/w%128)*896+old%7*128+j%128]));}
                }else if((p->a==8 || p->a==9) && p->height==128){
                    for(j=0;j<w*h;++j)CHECK(copy[j]==p->pixels[(j/w%32/2)*w+j%w]);
                }else if(p->a==8 || p->a==9){
                    for(j=0;j<w*h;++j)CHECK(copy[j]==p->pixels[(j/w%32)*w+j%w]);
                }else CHECK(!memcmp(copy,p->pixels,p->size));free(copy);}
            if(p->kind==4 && p->a==7)CHECK(!memcmp(g->hud_text.pixels,p->pixels,p->size));
            if(p->kind==3){const uint8_t *dest=p->b?g->sky.upper[p->a]:g->sky.pixels[p->a];
                for(j=0;j<768*p->height;++j)CHECK(dest[j]==p->pixels[j/768*640+j%768%640]);}
        }
        CHECK(ssa_native_game_tick(g)==1);CHECK(ssa_graphics_overrides_apply(&mod.graphics,g)==-1);
        g->surface_decals_enabled=1;g->gba_view=1;CHECK(ssa_native_game_draw(g)==1);g->gba_view=0;
        CHECK(ssa_pc_renderer_resize(&r,480,320)==1 && ssa_pc_renderer_draw(&r,g)==1);ssa_pc_renderer_free(&r);
        ssa_native_game_free(g);free(g);
    }
    {SsaMenu *m=calloc(1,sizeof *m);SsaMapView *map=calloc(1,sizeof *map);SsaNetricsa *net=calloc(1,sizeof *net);SsaCampaignScreen *story=calloc(1,sizeof *story);uint16_t *pixels=calloc(38400,2);SsaNetricsaData view={0};
        CHECK(m && map && net && story && pixels);view.show_all=1;view.weapon_entries=0x3ff;
        CHECK(ssa_menu_init(m,rom,rn,0)==1);ssa_graphics_overrides_menu(&mod.graphics,m);CHECK(ssa_menu_draw(m,pixels,38400)==1);
        CHECK(ssa_map_view_init(map,rom,rn,0,0,0)==1);ssa_graphics_overrides_map(&mod.graphics,map);CHECK(ssa_map_view_draw(map,pixels,38400)==1);
        CHECK(ssa_netricsa_init(net,rom,rn,0,&view)==1);ssa_graphics_overrides_netricsa(&mod.graphics,net);CHECK(ssa_netricsa_draw(net,pixels,38400)==1);
        CHECK(ssa_campaign_screen_init(story,rom,rn,0,0,0)==1);ssa_graphics_overrides_story(&mod.graphics,story);CHECK(ssa_campaign_screen_draw(story,pixels,38400)==1);
        for(i=0;i<mod.graphics.count;++i){const SsaGraphicsRecord *p=&mod.graphics.records[i];if(p->kind!=4)continue;
            const void *dest=p->a==0?(void*)m->tiles:p->a==1?(void*)m->logo:p->a==2?(void*)m->grid:p->a==3?(void*)net->frame_tiles:p->a==4?(void*)map->background:p->a==6?(void*)m->canvas.fonts:p->a==7?(void*)(m->canvas.fonts+16128):p->a>=8 && p->a<31?(void*)net->images[p->a-8]:p->a>=31?(void*)story->panels[p->a-31]:NULL;
            if(dest)CHECK(!memcmp(dest,p->pixels,p->size));}
        free(m);free(map);free(net);free(story);free(pixels);
    }
    ssa_runtime_mod_free(&mod);free(data);free(rom);printf("PASS original graphics: %u checks, both families, aliases, sprites, skies, menus, NETRICSA, story and native rendering\n",checks);return 0;
}
