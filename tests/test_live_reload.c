#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/runtime_mod.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"reload line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=SSA_MOD_MAX_BYTES);rewind(f);p=malloc(n);CHECK(p);CHECK(fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static uint32_t hash(const void *bytes,size_t n){const uint8_t *p=bytes;uint32_t h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;}
static void art(SsaNativeGame *g,SsaRoomPreview *r){unsigned m,i,j;
    for(m=0;m<3;++m)for(i=0;i<r->textures.families[0].archives[m].count;++i){SsaTextureImage *a=&g->textures.families[0].archives[m].images[i],*b=&r->textures.families[0].archives[m].images[i];CHECK(!memcmp(a->pixels,b->pixels,(size_t)a->width*a->height));}
    for(i=0;i<(r->decoration_count?r->decoration_count:r->object_count);++i){SsaActorResource *a=&g->actor_assets.resources[SSA_ACTOR_STATIC_FIRST+i];
        for(j=0;j<a->count;++j){SsaActorImage *b=r->decoration_count?&r->decorations[i].images[j]:&r->images[i];CHECK(!memcmp(a->images[j].pixels,b->pixels,(size_t)b->width*b->height));}}
    CHECK(!memcmp(g->custom.sky_pixels,r->gameplay.sky_pixels,sizeof g->custom.sky_pixels));
}
static void preserved(SsaNativeGame *before,SsaNativeGame *after){
    before->reload_map=after->reload_map;before->reload_map_size=after->reload_map_size;
    memcpy(before->custom.sky_pixels,after->custom.sky_pixels,sizeof before->custom.sky_pixels);before->sky=after->sky;
    CHECK(!memcmp(before,after,sizeof(*before)));
}
int main(int argc,char **argv){size_t rs,os,ns,ps,qs;uint8_t *rom,*old,*next,*p,*q;
    SsaNativeGame *g=calloc(1,sizeof(*g)),*before=malloc(sizeof(*before));SsaRoomPreview *r=calloc(1,sizeof(*r));
    SsaRuntimeMod *c=calloc(1,sizeof(*c)),*d=calloc(1,sizeof(*d));SsaPcRenderer renderer={0};unsigned i;uint32_t wod;
#ifdef _WIN32
    SsaVulkanRenderer *vk=NULL;
#endif
    CHECK(argc>=7 && g && before && r && c && d);rom=readfile(argv[1],&rs);old=readfile(argv[2],&os);next=readfile(argv[3],&ns);p=readfile(argv[4],&ps);q=readfile(argv[5],&qs);
    CHECK(ssa_room_preview_load(r,next,ns)==1);CHECK(ssa_native_game_init_room(g,rom,rs,old,os)==1);
    for(i=0;i<10;++i)CHECK(ssa_native_game_tick(g)==1);
    /* Include mutated runtime state: admission compares immutable source, never
     * an open mover/switch WOD or transient event state. */
    g->custom.events_fired=1;g->custom.switches_on=1;g->custom.mover_wait[0]=7;g->decoration_ticks=73;
    g->map.data[g->map.sectors+2]+=8; /* A mover has changed the physical ceiling. */
    wod=hash(g->map.data,g->map.size);*before=*g;
    for(i=6;i<(unsigned)argc;++i){size_t n;uint8_t *bad=readfile(argv[i],&n);int expected=strstr(argv[i],"invalid")?-1:0;
        CHECK(ssa_native_game_reload_art(g,bad,n)==expected);CHECK(!memcmp(g,before,sizeof(*g)));CHECK(wod==hash(g->map.data,g->map.size));free(bad);}
    CHECK(ssa_native_game_reload_art(g,next,ns)==1);preserved(before,g);art(g,r);CHECK(wod==hash(g->map.data,g->map.size));
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1);
    for(i=0;i<3;++i){uint32_t h1,h2;
#ifdef _WIN32
        if(i==2){vk=ssa_vulkan_open();CHECK(vk);renderer.hardware=ssa_vulkan_backend(vk);}
#endif
        CHECK(ssa_native_game_reload_art(g,old,os)==1);
        if(i==0){CHECK(ssa_native_game_draw(g)==1);h1=hash(ssa_world_scene_pixels(&g->world_scene),14400);}
        else{CHECK(ssa_pc_scene_draw(&renderer,g)==1);h1=hash(renderer.pixels,(size_t)renderer.width*renderer.height*4);}
        *before=*g;CHECK(ssa_native_game_reload_art(g,next,ns)==1);preserved(before,g);
        if(i==0){CHECK(ssa_native_game_draw(g)==1);h2=hash(ssa_world_scene_pixels(&g->world_scene),14400);}
        else{CHECK(ssa_pc_scene_draw(&renderer,g)==1);h2=hash(renderer.pixels,(size_t)renderer.width*renderer.height*4);}
        CHECK(h1!=h2);art(g,r);
    }
#ifdef _WIN32
    CHECK(ssa_vulkan_validation_errors(vk)==0);renderer.hardware=NULL;ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);
    CHECK(ssa_runtime_mod_load(c,p,ps,rom,rs)==1);CHECK(ssa_runtime_mod_load(d,q,qs,rom,rs)==1);
    CHECK(ssa_campaign_preview_begin(&c->campaign,g,rom,rs)==1);CHECK(ssa_campaign_preview_checkpoint(&c->campaign,g)==1);
    for(i=0;i<8;++i)CHECK(ssa_native_game_tick(g)==1);*before=*g;
    {SsaCampaignPreview *snapshot=malloc(sizeof(*snapshot));CHECK(snapshot);*snapshot=c->campaign;
        ++d->campaign.music_gain[0];CHECK(ssa_campaign_preview_reload_art(&c->campaign,g,&d->campaign)==0);--d->campaign.music_gain[0];
        ++d->campaign.sound_events[0][0];CHECK(ssa_campaign_preview_reload_art(&c->campaign,g,&d->campaign)==0);--d->campaign.sound_events[0][0];
        ++d->campaign.panel_count;CHECK(ssa_campaign_preview_reload_art(&c->campaign,g,&d->campaign)==0);--d->campaign.panel_count;
        CHECK(!memcmp(snapshot,&c->campaign,sizeof(*snapshot)) && !memcmp(before,g,sizeof(*g)));free(snapshot);}
    {const uint8_t *storage=c->campaign.storage,*music=c->campaign.music[0];SsaNativeCarry entry=c->campaign.entry;
        CHECK(ssa_campaign_preview_reload_art(&c->campaign,g,&d->campaign)==1);preserved(before,g);art(g,r);
        CHECK(c->campaign.storage==storage && c->campaign.music[0]==music && !memcmp(&entry,&c->campaign.entry,sizeof entry));}
    ssa_runtime_mod_free(d);ssa_native_game_free(g);c->campaign.active=NULL;
    CHECK(ssa_campaign_preview_begin(&c->campaign,g,rom,rs)==1);art(g,r);CHECK(ssa_native_game_tick(g)==1);
    ssa_native_game_free(g);ssa_runtime_mod_free(c);ssa_room_preview_free(r);
    free(c);free(d);free(g);free(before);free(r);free(rom);free(old);free(next);free(p);free(q);
    puts("PASS atomic rejection; full runtime state and pointers; walls/fences/mips/scenery/sky; animation clocks; three renderers; campaign ownership and retry");return 0;
}
