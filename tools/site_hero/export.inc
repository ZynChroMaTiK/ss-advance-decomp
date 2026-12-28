/* Offline, read-only snapshot after the authored encounter has been staged.
 * No native scene renderer runs here. Browser geometry is full world geometry,
 * not camera-clipped triangles or a reprojected photograph. */
#include "ssa/sprite_shadows.h"
static const char *export_dir;
static FILE *export_json;
static char exported_images[2048][64];
static unsigned exported_count;
static uint16_t export_palette[256];
static FILE *export_file(const char *name){
    char path[2048];REQUIRE(snprintf(path,sizeof path,"%s/%s",export_dir,name)>0);
    FILE *f=fopen(path,"wb");REQUIRE(f);return f;
}
static void rgba555(uint8_t *p,unsigned rgb,unsigned alpha){
    for(unsigned k=0;k<3;++k){unsigned c=(rgb>>(5*k))&31;p[k]=(uint8_t)((c<<3)|(c>>2));}p[3]=(uint8_t)alpha;
}
static void export_image(const char *id,unsigned w,unsigned h,const uint8_t *pixels){
    for(unsigned i=0;i<exported_count;++i)if(!strcmp(id,exported_images[i]))return;
    REQUIRE(exported_count<2048);strcpy(exported_images[exported_count++],id);
    char name[100];snprintf(name,sizeof name,"%s.rgba",id);FILE *f=export_file(name);
    REQUIRE(fwrite(pixels,4,(size_t)w*h,f)==(size_t)w*h);fclose(f);
    fprintf(export_json,"%s\"%s\":[%u,%u]",exported_count>1?",":"",id,w,h);
}
static const SsaActorImage *export_actor_image(SsaNativeGame *g,unsigned animation,unsigned image,char id[64]){
    const SsaActorImage *im=ssa_actor_assets_image(&g->actor_assets,animation,image);REQUIRE(im);
    snprintf(id,64,"a%u-%u",animation,image);
    uint8_t *rgba=malloc((size_t)im->width*im->height*4);REQUIRE(rgba);
    for(unsigned y=0;y<im->height;++y)for(unsigned x=0;x<im->width;++x){unsigned c=im->pixels[x*im->height+y];
        rgba555(rgba+4*(y*im->width+x),export_palette[c],c?255:0);}
    export_image(id,im->width,im->height,rgba);free(rgba);return im;
}
static void export_scene(SsaNativeGame *g,const Scene *s,const char *directory,const char *bounds,unsigned pickups){
    export_dir=directory;export_json=export_file("images.json");fprintf(export_json,"{");
    FILE *json=export_file("state.json"),*map=export_file("map.bin");
    REQUIRE(fwrite(g->map.data,1,g->map.size,map)==g->map.size);fclose(map);
    unsigned digest=ssa_native_game_arena_checksum(g),tick=g->frame_game.counter;
    /* A fraction-of-a-second hurt flash must not tint a ten-second freeze.
     * Use the original level palette for every world asset, matching the wall
     * archive; retain the game's separate, untouched view-weapon palette. */
    SsaPaletteEffect palette;REQUIRE(ssa_palette_effect_init(&palette,g->palette_effect.rom,g->palette_effect.size,s->level)==1);
    memcpy(export_palette,palette.colors,sizeof export_palette);
    fprintf(json,"{\"schema\":1,\"level\":%u,\"tick\":%u,\"checksum\":%u,\"pickups\":%u,\"weapon\":%u,\"firstPerson\":%s,",
        s->level,tick,digest,pickups,s->weapon,s->first_person?"true":"false");
    double floor=g->players[0].entity.body.z/65536.0;
    fprintf(json,"\"player\":[%.6f,%.6f,%.6f],\"viewOrigin\":[%.6f,%.6f,%.6f],\"heading\":%.6f,\"eyeHeight\":%.6f,\"actors\":[",
        g->players[0].entity.body.x/65536.0,g->players[0].entity.body.y/65536.0,floor,
        g->pc_camera.x/65536.0,g->pc_camera.y/65536.0,g->pc_camera.z/65536.0,s->heading,s->eye_height);
    unsigned n=g->spawn.pool.active_count+g->static_prop_count+g->corpse_count+g->coop_visuals.count,actors=0;
    for(unsigned i=0;i<n;++i){const SsaActorSource *a=&g->sources[i];
        if(!a->entity || !a->animation || a->animation>=SSA_ACTOR_RESOURCE_COUNT || a->frame>=65534 ||
           (a->flags&128) || ((a->flags&64)&&(g->frame_game.flags&1)))continue;
        const SsaBody *b=&a->entity->body;const SsaActorResource *r=&g->actor_assets.resources[a->animation];
        if(!r->directions || !r->mip_flags)continue;
        unsigned bit=0;while(!(r->mip_flags&(1u<<bit)))++bit;
        double unit=bit==0?4.0/3:bit==1?2:bit==2?8.0/3:bit==3?4:8;
        unit*=a->double_size?2:1;unit/=a->half_size?2:1;
        fprintf(json,"%s{\"source\":%u,\"type\":%u,\"animation\":%u,\"flags\":%u,\"facing\":%u,\"unit\":%.9f,\"position\":[%.6f,%.6f,%.6f],\"floor\":%d,\"directions\":%u,\"decorative\":%u,\"frames\":[",
            actors++?",":"",i,a->entity->type,a->animation,a->flags,a->facing,unit,b->x/65536.0,b->y/65536.0,
            (b->z+(double)g->source_z_offsets[i])/65536.0,b->floor,r->directions,r->decorative);
        for(unsigned d=0;d<((a->flags&0x2000)?1:r->directions);++d){char id[64];
            const SsaActorImage *im=export_actor_image(g,a->animation,a->frame+1+d*r->frames,id);
            fprintf(json,"%s{\"image\":\"%s\",\"origin\":[%d,%d],\"size\":[%u,%u]}",d?",":"",id,im->origin_x,im->origin_y,im->width,im->height);}
        fprintf(json,"]");
        if(a->flags&16){unsigned animation=a->animation+5*(a->owner+1);const SsaActorResource *shirt=&g->actor_assets.resources[animation];
            fprintf(json,",\"shirt\":[");
            for(unsigned d=0;d<shirt->directions;++d){char id[64];const SsaActorImage *im=export_actor_image(g,animation,a->frame+1+d*shirt->frames,id);
                fprintf(json,"%s{\"image\":\"%s\",\"origin\":[%d,%d],\"size\":[%u,%u]}",d?",":"",id,im->origin_x,im->origin_y,im->width,im->height);}
            fprintf(json,"]");}
        fprintf(json,"}");
    }
    fprintf(json,"],\"shadows\":[");SsaSpriteShadows shadows;
    REQUIRE(ssa_sprite_shadows_prepare(&shadows,&g->map,&g->actor_assets,g->sources,g->spawn.pool.active_count,
        &g->players[0].entity,&g->surface_decals,g->shadow_colors[0])==1);
    for(unsigned i=0;i<shadows.count;++i){const SsaSpriteShadow *v=&shadows.sprites[i];char id[64];uint8_t rgba[32*8*4];
        snprintf(id,sizeof id,"shadow%u",i);
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<32;++x){unsigned p=(y*32+x)*4;rgba[p]=rgba[p+1]=rgba[p+2]=0;rgba[p+3]=(uint8_t)(v->pixels[x*8+y]*28);}
        export_image(id,32,8,rgba);
        fprintf(json,"%s{\"image\":\"%s\",\"position\":[%.6f,%.6f,%d],\"radius\":%u}",i?",":"",id,v->x/65536.0,v->y/65536.0,v->floor,v->radius);
    }
    fprintf(json,"],\"surfaces\":[");
    FILE *input=fopen(bounds,"r");REQUIRE(input);unsigned sector,w,h,step,count=0;int xmin,ymin;
    SsaWaterRender water={0};REQUIRE(ssa_water_begin(&water,&g->water_scene,&g->surface_decals,export_palette,s->x,s->y,floor+s->eye_height,tick,1,0,1,1)==1);
    while(fscanf(input,"%u %d %d %u %u %u",&sector,&xmin,&ymin,&w,&h,&step)==6){REQUIRE(sector<g->map.sector_count&&w<=1024&&h<=1024);
        const uint8_t *sec=g->map.data+g->map.sectors+sector*20;
        for(unsigned ceiling=0;ceiling<2;++ceiling){unsigned color=sec[10+ceiling];if(!color)continue;int height=s16(sec+2*ceiling);
            unsigned liquid=!ceiling && ssa_surface_decals_water(&g->surface_decals,color,height);
            uint8_t *rgba=malloc((size_t)w*h*4);REQUIRE(rgba);char id[64];snprintf(id,sizeof id,"s%u-%u",sector,ceiling);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){double wx=xmin+(x+.5)*step,wy=ymin+(y+.5)*step;unsigned rgb;
                if(liquid)rgb=ssa_water_rgb(&water,(uint8_t)color,wx,wy,height,200,0);
                else rgb=export_palette[ssa_surface_decals_sample_plane(&g->surface_decals,ceiling,(uint8_t)color,wx,wy,height,0)];
                rgba555(rgba+4*(y*w+x),rgb,255);}
            export_image(id,w,h,rgba);free(rgba);
            fprintf(json,"%s{\"sector\":%u,\"ceiling\":%u,\"height\":%d,\"water\":%u,\"image\":\"%s\",\"bounds\":[%d,%d,%u,%u]}",count++?",":"",sector,ceiling,height,liquid,id,xmin,ymin,w*step,h*step);
        }
    }
    fclose(input);ssa_water_free(&water);fprintf(json,"]");
    unsigned family=ssa_texture_assets_family(g->level);uint8_t sky[640*120*4];
    for(unsigned y=0;y<120;++y){unsigned row=y<60?(g->sky.upper_enabled[family]?y+120:0):y-60;const uint8_t *pixels=ssa_sky_row_pixels(&g->sky,family,row);
        for(unsigned x=0;x<640;++x)rgba555(sky+4*(y*640+x),export_palette[pixels[x]],255);}
    export_image("sky",640,120,sky);
    if(s->first_person){uint8_t mask[38400],rgba[38400*4],zero[14400]={0};uint16_t black[256]={0},pixels[38400];weapon_only(g,mask);
        REQUIRE(ssa_display_compose_gameplay(&g->registers,zero,sizeof zero,black,g->sprite_assets.palette,&g->oam,g->cache.tiles,sizeof g->cache.tiles,pixels,38400,200,0)>=0);
        for(unsigned i=0;i<38400;++i)rgba555(rgba+i*4,pixels[i],mask[i]?255:0);
        export_image("weapon",240,160,rgba);fprintf(json,",\"weaponImage\":\"weapon\"");}
    fprintf(json,"}\n");fclose(json);fprintf(export_json,"}\n");fclose(export_json);
    REQUIRE(tick==g->frame_game.counter&&digest==ssa_native_game_arena_checksum(g));
    fprintf(stderr,"PASS frozen world export %s: tick %u checksum %u; %u actors, %u images\n",s->name,tick,digest,actors,exported_count);
}
