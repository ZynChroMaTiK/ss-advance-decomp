#include "ssa/native_game.h"
#include "ssa/lava_decals.h"
#include "ssa/pc_renderer.h"
#include "ssa/pc_scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include "godray_fixture.h"
static unsigned checks,changed,animated,gpu_cases,indexed_changed,reflection_passes;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"lava decals line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void put16(uint8_t *p,int n){p[0]=(uint8_t)n;p[1]=(uint8_t)((unsigned)n>>8);}
static void snapshot(const char *path,const uint32_t *p,unsigned w,unsigned h){
    uint8_t header[54]={0};FILE *f=fopen(path,"wb");uint32_t values[]={54+w*h*4,54,40,w,0u-h,w*h*4};
    unsigned offsets[]={2,10,14,18,22,34},i,j;CHECK(f);header[0]='B';header[1]='M';header[26]=1;header[28]=32;
    for(i=0;i<6;++i)for(j=0;j<4;++j)header[offsets[i]+j]=(uint8_t)(values[i]>>(j*8));
    CHECK(fwrite(header,1,54,f)==54 && fwrite(p,4,(size_t)w*h,f)==(size_t)w*h && !fclose(f));
}
static void tiles(SsaNativeGame *g){uint8_t *pixels=malloc(131072);unsigned id,x,y,k,inks[4]={0},changes=0;
    SsaSurfaceDecals d=g->surface_decals;CHECK(pixels && d.lava_floor[35] && !d.water_floor[35]);d.edge_scene=NULL;
    for(id=0;id<2;++id){unsigned w=id?512:128,h=id?256:512,tw=id?64:32,th=id?16:32;
        CHECK(ssa_lava_decal_export(id,pixels,(size_t)w*h)==1);
        CHECK(ssa_lava_decal_export(id,pixels,(size_t)w*h-1)==-1);
        for(y=0;y<h;++y)for(x=0;x<w;++x){unsigned c=ssa_lava_decal_texel(id,x/tw,y/th,x%tw,y%th);
            CHECK(c<4 && pixels[y*w+x]==c);++inks[c];}
        for(y=0;y<th;++y)for(x=0;x<tw;++x)changes+=ssa_lava_decal_texel(id,0,0,x,y)!=ssa_lava_decal_texel(id,0,1,x,y);
        /* Variants must preserve their edge ports throughout animation. */
        for(k=0;k<16;++k)for(unsigned v=1;v<(id?8u:4u);++v)for(y=0;y<th;++y){
            CHECK(ssa_lava_decal_texel(id,0,k,0,y)==ssa_lava_decal_texel(id,v,k,0,y));
            CHECK(ssa_lava_decal_texel(id,0,k,tw-1,y)==ssa_lava_decal_texel(id,v,k,tw-1,y));}
    }
    CHECK(changes>5);for(id=0;id<4;++id)CHECK(inks[id]>100);
    for(int ty=-128;ty<128;++ty)for(int tx=-128;tx<128;++tx){uint8_t first,next;
        d.frame=0;first=ssa_lava_sample(&d,35,tx*2+.1,ty*2+.1,-128,100);
        CHECK(first==35 || first==d.lava_inks[0][35] || first==d.lava_inks[1][35] || first==d.lava_inks[2][35]);
        d.frame=11;CHECK(first==ssa_lava_sample(&d,35,tx*2+1.9,ty*2+1.9,-128,100));
        d.frame=12;next=ssa_lava_sample(&d,35,tx*2+.1,ty*2+.1,-128,100);animated+=first!=next;
        d.frame=384;CHECK(first==ssa_lava_sample(&d,35,tx*2+.1,ty*2+.1,-128,100));
        CHECK(ssa_lava_sample(&d,35,tx,ty,-128,1536)==35);
    }CHECK(animated>10);free(pixels);
}
static void edges(SsaNativeGame *g){uint8_t data[88]={0};SsaMapAssets map={0};SsaMapTextureBindings b={0};
    SsaWaterScene scene={0};SsaSurfaceDecals d=g->surface_decals;unsigned count=0,difference=0;
    map.data=data;map.size=88;map.vertex_count=2;map.line_count=1;map.sector_count=2;map.lines=8;map.sectors=48;b.map=&map;
    put16(data+2,128);put16(data+6,-128);put16(data+10,1);put16(data+22,1);put16(data+34,4);
    put16(data+50,64);put16(data+70,64);data[58]=35;data[78]=2;
    CHECK(ssa_water_scene_init(&scene,&b,&g->math,&g->sky,g->palette_effect.colors)==1);d.edge_scene=&scene;
    for(int y=-120;y<120;++y)for(int x=-31;x<0;++x){int a=ssa_lava_edge_decal(&scene,&d,35,x,y,0,100,0);
        CHECK(a==ssa_lava_edge_decal(&scene,&d,35,x,y,0,100,11));
        count+=a!=0;difference+=a!=ssa_lava_edge_decal(&scene,&d,35,x,y,0,100,12);
        CHECK(!ssa_lava_edge_decal(&scene,&d,35,x,y,0,1600,0));}
    CHECK(count>1000 && difference>20);
    CHECK(ssa_lava_edge_decal(&scene,&d,35,-1,0,0,100,0));
    data[78]=35;CHECK(!ssa_lava_edge_decal(&scene,&d,35,-1,0,0,100,0));
    put16(data+68,8);CHECK(ssa_lava_edge_decal(&scene,&d,35,-1,0,0,100,0));
    CHECK(!ssa_lava_edge_decal(&scene,&d,35,-40,0,0,100,0));ssa_water_scene_free(&scene);
}
static void reflection_rules(SsaNativeGame *g){
    SsaSurfaceDecals d=g->surface_decals;SsaWaterRender r={0};unsigned clear=0,opaque=0,i;
    SsaPlanePool pool={0};SsaRenderCamera camera={0};uint8_t fb[14400];
    d.edge_scene=NULL;
    CHECK(ssa_water_begin(&r,&g->water_scene,&d,g->palette_effect.colors,0,0,48,0,1,1,120,120)==1);
    for(int y=-128;y<128;++y)for(int x=-128;x<128;++x){
        unsigned ink=ssa_lava_ink(&d,x*2,y*2,0,100,35,0);
        unsigned color=ssa_water_rgb(&r,35,x*2,y*2,0,100,0);
        if(ink){CHECK(!r.mask[0] && color==g->palette_effect.colors[d.lava_inks[ink-1][35]]);++opaque;}
        else {CHECK(r.mask[0]==0xff230000 && color==g->palette_effect.colors[35]);++clear;}}
    CHECK(clear>opaque && opaque>100);
    r.animated_decals=0;
    ssa_water_rgb(&r,35,0,0,0,100,0);CHECK(r.mask[0]==0xff230000);
    /* Original yellow lava RGB(31,31,8):20% black reflection yields(25,25,6). */
    CHECK(ssa_water_blend(&r,r.mask[0],0)==(25|(25<<5)|(6<<10)));
    CHECK(ssa_water_blend(&r,r.mask[0],0x7fff)==(31|(31<<5)|(13<<10)));
    d.lava_floor[35]=0;CHECK(ssa_water_blend(&r,r.mask[0],0)==(16|(16<<5)|(4<<10)));
    d.lava_floor[35]=1;
    ssa_water_rgb(&r,35,0,0,0,768,0);CHECK(!r.mask[0]);
    r.reflections=0;ssa_water_rgb(&r,35,0,0,0,100,0);CHECK(!r.mask[0]);
    r.reflections=1;camera.z=48*65536;camera.cosine=65536;
    pool.count=1;pool.records[0].color=35;pool.records[0].max_x=119;
    for(i=0;i<120;++i){pool.records[0].top[i+1]=80;pool.records[0].bottom[i+1]=119;}
    memset(fb,35,sizeof fb);CHECK(ssa_water_reference(&r,&pool,&camera,fb,sizeof fb)==1 && r.distance_dither);
    CHECK(r.mask[119*120+60]==0xff230000);ssa_water_free(&r);
}
static void tint_rules(void){SsaGodrayPalette p={0};uint16_t colors[256]={0};unsigned i;
    for(i=0;i<32;++i){colors[i]=(uint16_t)i;colors[64+i]=(uint16_t)(i<<5);colors[128+i]=(uint16_t)(i<<10);}
    colors[35]=31;CHECK(ssa_godray_palette(&p,colors)==1);
    const uint8_t (*red)[256]=ssa_godray_lava_table(&p,35);
    const uint8_t (*green)[256]=ssa_godray_lava_table(&p,95);
    const uint8_t (*blue)[256]=ssa_godray_lava_table(&p,159);
    CHECK((colors[red[16][0]]&31)>0 && !(colors[red[16][0]]&0x7fe0));
    CHECK((colors[green[16][0]]&992)>0 && !(colors[green[16][0]]&0x7c1f));
    CHECK((colors[blue[16][0]]&31744)>0 && !(colors[blue[16][0]]&1023));
    for(i=0;i<256;++i)CHECK(green[0][i]==i && blue[0][i]==i);
    uint8_t saved[17][256];memcpy(saved,green,sizeof saved);
    for(i=1;i<10;++i)(void)ssa_godray_lava_table(&p,i);
    CHECK(!memcmp(saved,ssa_godray_lava_table(&p,95),sizeof saved));
    colors[95]=31;CHECK(ssa_godray_palette(&p,colors)==1);
    CHECK(memcmp(saved,ssa_godray_lava_table(&p,95),sizeof saved));
}
int main(int argc,char **argv){uint8_t *rom=malloc(0x800000),off[14400],on[14400];FILE *f;SsaNativeGame *g=calloc(1,sizeof(*g));
    SsaPcRenderer cpu={0};uint32_t *before=malloc(480*320*4);float *depth=malloc(480*320*sizeof(float));unsigned i,p;
#ifdef _WIN32
    SsaVulkanRenderer *v=ssa_vulkan_open();SsaPcRenderer gpu={0},fallback={0};SsaPcHardware callbacks;
    if(v){callbacks=*ssa_vulkan_backend(v);callbacks.surfaces=NULL;gpu.hardware=ssa_vulkan_backend(v);fallback.hardware=&callbacks;}
    CHECK(ssa_pc_renderer_resize(&gpu,480,320)==1 && ssa_pc_renderer_resize(&fallback,480,320)==1);
#endif
    CHECK(argc>=2 && rom && g && before && depth);f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_native_game_init(g,rom,0x800000,10)==1 && ssa_native_game_tick(g)==1 && ssa_native_game_prepare_view(g)==1);
    tiles(g);edges(g);reflection_rules(g);tint_rules();CHECK(ssa_pc_renderer_resize(&cpu,480,320)==1);
    for(p=0;p<2;++p){CHECK(godray_fixture_original_lava(g,p?75:69));g->render_pitch=-5000;
        g->render_view.camera=g->pc_camera;ssa_sincos(&g->math,g->pc_camera.heading,&g->render_view.camera.sine,&g->render_view.camera.cosine);
        g->render_view.camera.sine=-g->render_view.camera.sine;
        g->surface_decals_enabled=0;CHECK(ssa_pc_scene_draw(&cpu,g)==1);memcpy(before,cpu.pixels,480*320*4);memcpy(depth,cpu.depth,480*320*sizeof(float));
        CHECK(ssa_world_scene_clear(&g->world_scene,0)==1);
        CHECK(ssa_world_scene_draw(&g->world_scene,&g->render_view.camera,0,g->pc_camera.heading)==1);
        memcpy(off,ssa_world_scene_pixels(&g->world_scene),sizeof off);memcpy(on,off,sizeof on);
        g->surface_decals_enabled=1;CHECK(ssa_pc_scene_draw(&cpu,g)==1 && !memcmp(depth,cpu.depth,480*320*sizeof(float)));
        for(i=0;i<480*320;++i)changed+=before[i]!=cpu.pixels[i];
        {SsaWaterRender water={0};
            CHECK(ssa_water_begin(&water,&g->water_scene,&g->surface_decals,g->palette_effect.colors,
                g->pc_camera.x/65536.0,g->pc_camera.y/65536.0,g->pc_camera.z/65536.0,g->frame_game.counter,1,1,120,120)==1);
            CHECK(ssa_water_reference(&water,&g->world_scene.planes,&g->render_view.camera,on,sizeof on)==1);
            ssa_water_free(&water);}
        for(i=0;i<14400;++i)indexed_changed+=off[i]!=on[i];
        if(argc>2){char path[1024];snprintf(path,sizeof path,"%s/lava-%u.bmp",argv[2],p);snapshot(path,cpu.pixels,480,320);}
        memcpy(before,cpu.pixels,480*320*4);g->water_reflections=1;
        CHECK(ssa_pc_scene_draw(&cpu,g)==1);reflection_passes+=cpu.water.passes;
        if(cpu.water.passes)CHECK(memcmp(before,cpu.pixels,480*320*4));
        if(argc>2){char path[1024];snprintf(path,sizeof path,"%s/lava-reflection-%u.bmp",argv[2],p);snapshot(path,cpu.pixels,480,320);}
        g->water_reflections=0;
#ifdef _WIN32
        /* Isolate liquid art parity from unrelated dry decal edge rounding. */
        for(i=0;i<256;++i)g->surface_decals.shades[i]=(uint8_t)i;
        for(unsigned frame=0;v && frame<32;++frame){unsigned diff=0;
            g->surface_decals.frame=g->frame_game.counter=frame*12;
            CHECK(ssa_pc_scene_draw(&gpu,g)==1 && ssa_pc_scene_draw(&fallback,g)==1);
            for(i=0;i<480*320;++i)diff+=gpu.pixels[i]!=fallback.pixels[i];
            if(diff){fprintf(stderr,"lava GPU parity sector%u frame%u differences%u\n",p?75:69,frame,diff);
                if(argc>2){char path[1024];snprintf(path,sizeof path,"%s/lava-gpu.bmp",argv[2]);snapshot(path,gpu.pixels,480,320);
                    snprintf(path,sizeof path,"%s/lava-cpu.bmp",argv[2]);snapshot(path,fallback.pixels,480,320);}}
            CHECK(!diff);CHECK(!memcmp(gpu.depth,fallback.depth,480*320*sizeof(float)));++gpu_cases;
        }
        for(unsigned features=0;v && features<4;++features){
            g->water_reflections=1;g->surface_decals_enabled=features&1;g->godrays_enabled=(features>>1)&1;
            CHECK(ssa_pc_scene_draw(&gpu,g)==1 && ssa_pc_scene_draw(&fallback,g)==1);
            CHECK(!memcmp(gpu.pixels,fallback.pixels,480*320*4));
            CHECK(gpu.water.passes==fallback.water.passes);
        }
        g->water_reflections=g->godrays_enabled=0;g->surface_decals_enabled=1;
#endif
    }
    CHECK(changed>1000 && indexed_changed>0 && reflection_passes>0);
#ifdef _WIN32
    if(v)CHECK(!ssa_vulkan_validation_errors(v));ssa_pc_renderer_free(&gpu);ssa_pc_renderer_free(&fallback);ssa_vulkan_close(v);
#endif
    ssa_pc_renderer_free(&cpu);ssa_native_game_free(g);free(g);free(rom);free(before);free(depth);
    printf("{\"checks\":%u,\"animated_samples\":%u,\"changed_pixels\":%u,\"gpu_parity_cases\":%u}\n",checks,animated,changed,gpu_cases);return 0;
}
