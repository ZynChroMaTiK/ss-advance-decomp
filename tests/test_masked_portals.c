#include "ssa/native_game.h"
#include "ssa/pc_scene.h"
#include "ssa/room_preview.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"masked portals line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static unsigned color_count(const SsaPcRenderer *r,unsigned color){size_t i;unsigned n=0;
    for(i=0;i<(size_t)r->width*r->height;++i)n+=r->pixels[i]==color;
    return n;}
static void middles(SsaNativeGame *g,int restore,uint16_t saved[192]){unsigned i;
    for(i=0;i<g->map.line_count;++i){uint8_t *l=g->map.data+g->map.lines+40*i;unsigned side;
        if(!(l[26]&4))continue;
        for(side=0;side<2;++side){unsigned si=l[8+side*2]|(unsigned)l[9+side*2]<<8;uint8_t *s=g->map.data+g->map.sides+12*si+6;
            if(restore){s[0]=(uint8_t)saved[si];s[1]=(uint8_t)(saved[si]>>8);}else{saved[si]=s[0]|(uint16_t)s[1]<<8;s[0]=s[1]=255;}}}}
static void render_check(SsaNativeGame *g,SsaPcRenderer *r){uint16_t saved[192]={0};unsigned covered,open;int pitch,side;SsaRenderCamera saved_camera=g->pc_camera;
    for(side=0;side<2;++side){
    g->pc_camera=saved_camera;if(side){g->pc_camera.x=640*65536;g->pc_camera.heading=49152;g->pc_camera.sector=2;}
    for(pitch=0;pitch<2;++pitch){g->render_pitch=pitch?2048:0;
        CHECK(ssa_pc_scene_draw(r,g)==1);CHECK(color_count(r,0xe7e7e7)>100);covered=color_count(r,0xc6c6c6);
        middles(g,0,saved);CHECK(ssa_pc_scene_draw(r,g)==1);open=color_count(r,0xc6c6c6);middles(g,1,saved);
        CHECK(covered>0 && covered<open); /* Actor visible through holes, hidden by bars. */
    }
    }g->render_pitch=0;g->pc_camera=saved_camera;
}
int main(int argc,char **argv){size_t size,rom_size,i;uint8_t *zip,*rom;SsaRoomPreview room={0};SsaPcRenderer r={0};
    SsaNativeGame *g=calloc(1,sizeof(*g));
#ifdef _WIN32
    SsaVulkanRenderer *vk=NULL;
#endif
    CHECK(argc>=4 && g);CHECK(!strcmp(argv[3],"solid"));zip=read_file(argv[2],&size);rom=read_file(argv[1],&rom_size);
    for(i=4;i<(size_t)argc;++i){size_t n;uint8_t *bad=read_file(argv[i],&n);CHECK(ssa_room_preview_load(&room,bad,n)==-1);
        CHECK(!room.loaded && !room.map.data);free(bad);}
    CHECK(ssa_native_game_init_room(g,rom,rom_size,zip,size)==1 && g->map.masked_portals && g->plan.object_count==1);
    CHECK(ssa_native_game_draw(g)==1 && g->masked_reference_renderer);
    {const uint8_t *pixels=ssa_world_scene_pixels(&g->world_scene);unsigned bars=0;for(i=0;i<14400;++i)bars+=pixels[i]==28;CHECK(bars>100);}
    CHECK(ssa_pc_renderer_resize(&r,480,320)==1);render_check(g,&r);
#ifdef _WIN32
    vk=ssa_vulkan_open();CHECK(vk);r.hardware=ssa_vulkan_backend(vk);render_check(g,&r);
    CHECK(ssa_vulkan_validation_errors(vk)==0);r.hardware=NULL;
#endif
    /* Art in front of the fence must stay visible too. */
    CHECK(ssa_world_remove(&g->world,&g->spawn.actors[0].entity)==1);
    g->spawn.actors[0].entity.body.x=224*65536;
    CHECK(ssa_world_insert(&g->world,&g->spawn.actors[0].entity)==1);
    CHECK(ssa_native_game_prepare_view(g)==1);
    {uint16_t saved[192]={0};unsigned covered,open;CHECK(ssa_pc_scene_draw(&r,g)==1);covered=color_count(&r,0xc6c6c6);
        middles(g,0,saved);CHECK(ssa_pc_scene_draw(&r,g)==1);open=color_count(&r,0xc6c6c6);middles(g,1,saved);if(covered!=open || open<=100)fprintf(stderr,"front actor covered=%u open=%u camera=%d,%d,%d heading=%u actor=%d,%d,%d\n",covered,open,g->pc_camera.x/65536,g->pc_camera.y/65536,g->pc_camera.z/65536,g->pc_camera.heading,g->spawn.actors[0].entity.body.x/65536,g->spawn.actors[0].entity.body.y/65536,g->spawn.actors[0].entity.body.z/65536);CHECK(covered==open && open>100);}
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'W',1,0)==1);
    for(i=0;i<180;++i)CHECK(ssa_native_game_tick(g)==1);
    CHECK(g->players[0].entity.body.x<256*65536);
    printf("PASS: %s masked portals, three renderers, pitch, actor occlusion/holes, 180 movement frames and %d malformed maps\n",argv[3],argc-4);
    ssa_pc_renderer_free(&r);ssa_native_game_free(g);free(g);free(zip);free(rom);
#ifdef _WIN32
    ssa_vulkan_close(vk);
#endif
    return 0;
}
