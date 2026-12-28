#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "godray_fixture.h"
static unsigned checks,draws,max_planes;static uint64_t pixels,reflections,rays;static HWND window;
static const SsaPcHardware *backend;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"effects line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int fail_after_store(void *context,SsaPcRenderer *r,const SsaWaterRender *water,const double camera[4],const SsaPcReflectionPlane **planes,unsigned *count)
{
    CHECK(backend->water_store(context,r,water,camera,planes,count)==1);return -1;
}
static void compare(SsaVulkanRenderer *v,SsaNativeGame *g,SsaPcRenderer *a,SsaPcRenderer *b,unsigned scene,unsigned flags)
{
    uint32_t digest=ssa_native_game_arena_checksum(g);
    CHECK(ssa_pc_renderer_draw(a,g)==1);SsaVulkanTiming before=ssa_vulkan_timing(v);
    CHECK(ssa_pc_renderer_draw(b,g)==1 && b->device_frame==2);SsaVulkanTiming after=ssa_vulkan_timing(v);
    CHECK(after.scene_readback_bytes-before.scene_readback_bytes==after.effects_metadata_bytes-before.effects_metadata_bytes);
    CHECK(after.effects_metadata_bytes-before.effects_metadata_bytes==(g->water_reflections?524288u:0u));
    if(flags==0 || flags==15){
        CHECK(SetWindowPos(window,NULL,0,0,(int)b->width+37,(int)b->height+61,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER));
        int shown=0;for(unsigned retry=0;retry<4 && !shown;++retry)shown=ssa_vulkan_present_device(v,window,b,flags&1);
        CHECK(shown==1);SsaVulkanTiming presented=ssa_vulkan_timing(v);
        CHECK(presented.present_upload_bytes==after.present_upload_bytes && presented.materialize_bytes==after.materialize_bytes);
    }
    CHECK(ssa_pc_renderer_readback(b)==1 && b->device_frame==3);
    size_t n=(size_t)a->width*a->height,different=0,first=0;
    for(size_t i=0;i<n;++i)if(a->pixels[i]!=b->pixels[i]){if(!different)first=i;++different;}
    if(different)fprintf(stderr,"scene%u flags%u %ux%u: %zu different, first %zu (%u,%u) %08x/%08x\n",scene,flags,a->width,a->height,different,first,(unsigned)(first%a->width),(unsigned)(first/a->width),a->pixels[first],b->pixels[first]);
    CHECK(!different);CHECK(a->water.passes==b->water.passes && a->godray_triangles==b->godray_triangles);
    if(b->water.passes>max_planes)max_planes=b->water.passes;
    CHECK(ssa_native_game_arena_checksum(g)==digest);
    ++draws;pixels+=n;reflections+=after.device_reflections-before.device_reflections;rays+=after.device_godray_spans-before.device_godray_spans;
}
int main(int argc,char **argv)
{
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof(*g));
    CHECK(f && rom && g && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    SsaVulkanRenderer *v=ssa_vulkan_open();CHECK(v);
    backend=ssa_vulkan_backend(v);
    WNDCLASSW type={0};type.lpfnWndProc=DefWindowProcW;type.hInstance=GetModuleHandleW(NULL);type.lpszClassName=L"SSA device effects";
    CHECK(RegisterClassW(&type));window=CreateWindowW(type.lpszClassName,L"Hidden",WS_OVERLAPPEDWINDOW,0,0,641,379,NULL,NULL,type.hInstance,NULL);CHECK(window);
    SsaPcRenderer cpu={0},gpu={0};cpu.hardware=gpu.hardware=ssa_vulkan_backend(v);gpu.device_present=1;
    CHECK(ssa_pc_renderer_resize(&gpu,321,217)==1 && gpu.hardware->effects_supported(gpu.hardware->context,&gpu));
    for(unsigned scene=0;scene<7;++scene){
        if(g->loaded)ssa_native_game_free(g);
        CHECK(ssa_native_game_init(g,rom,0x800000,scene==4 || scene==5?10:scene?3:0)==1 && ssa_native_game_step(g)==1);
        CHECK(ssa_native_game_prepare_view(g)==1);uint8_t *tags=NULL,*map_copy=NULL,*map_original=g->map.data;
        if(scene==1 || scene==6){g->pc_camera.x=-2048*65536;g->pc_camera.y=768*65536;g->pc_camera.z=224*65536;g->pc_camera.sector=9;g->pc_camera.heading=0;g->render_pitch=-4096;}
        if(scene==2 || scene==3){CHECK(godray_fixture_camera(g));g->render_pitch=0;if(scene==3){tags=godray_fixture_lava(g);CHECK(tags);}}
        if(scene==4 || scene==5){CHECK(godray_fixture_original_lava(g,scene==4?69:75));g->render_pitch=0;}
        if(scene==6){map_copy=malloc(g->map.size);CHECK(map_copy);memcpy(map_copy,map_original,g->map.size);g->map.data=map_copy;
            g->surface_decals.water_floor[120]=1; /* Original special-case water is restricted to height 96. */
            /* Render-only two-tier water fixture; retain the original XY map. */
            for(unsigned i=0;i<g->map.sector_count;++i){uint8_t *sector=map_copy+g->map.sectors+i*20;
                sector[0]=(uint8_t)(i&1?96:128);sector[1]=0;sector[2]=0;sector[3]=4;sector[10]=120;sector[11]=0;}
            g->pc_camera.z=384*65536;g->render_pitch=-8192;}
        uint16_t heading=g->pc_camera.heading,palette[256];memcpy(palette,g->palette_effect.colors,sizeof palette);int pitch=g->render_pitch;
        for(unsigned size=0;size<3;++size){unsigned w=size==0?321:size==1?641:1280,h=size==0?217:size==1?359:720;
            CHECK(ssa_pc_renderer_resize(&cpu,w,h)==1 && ssa_pc_renderer_resize(&gpu,w,h)==1);
            for(unsigned flags=0;flags<16;++flags){
                g->godrays_enabled=1;g->water_reflections=(flags>>2)&1;g->sprite_shadows_enabled=flags&1;g->surface_decals_enabled=(flags>>1)&1;
                g->vulkan_features=flags&8?SSA_PC_AA|SSA_PC_AF|SSA_PC_AO:0;
                g->pc_camera.heading=(uint16_t)(heading+(int)(flags%3)*73-73);g->render_pitch=pitch+(int)(flags%3)*257-257;
                for(unsigned i=0;i<256;++i)g->palette_effect.colors[i]=(uint16_t)(palette[i]^(flags&8?0x0421:0));
                compare(v,g,&cpu,&gpu,scene,flags);
            }
        }
        free(tags);g->godrays.materials.surfaces=NULL;
        g->map.data=map_original;free(map_copy);
    }
    fprintf(stderr,"Maximum simultaneous reflection planes: %u\n",max_planes);
    CHECK(reflections>0 && rays>0 && max_planes>1 && ssa_vulkan_timing(v).device_reflection_rays>0 && !ssa_vulkan_validation_errors(v));
    /* Caller-side failure after main capture must not publish it on retry. */
    SsaPcHardware failing=*backend;failing.water_store=fail_after_store;gpu.hardware=&failing;g->water_reflections=1;
    CHECK(ssa_pc_renderer_draw(&gpu,g)==-1 && ssa_pc_renderer_readback(&gpu)==-1);
    gpu.hardware=backend;g->water_reflections=0;g->pc_camera.heading+=4096;
    compare(v,g,&cpu,&gpu,7,0);
    printf("{\"result\":\"pass\",\"checks\":%u,\"draws\":%u,\"pixels\":%llu,\"device_reflections\":%llu,\"godray_spans\":%llu,\"reflected_godray_spans\":%llu,\"validation_errors\":%u}\n",checks,draws,(unsigned long long)pixels,(unsigned long long)reflections,(unsigned long long)rays,(unsigned long long)ssa_vulkan_timing(v).device_reflection_rays,ssa_vulkan_validation_errors(v));
    ssa_vulkan_present_reset(v);CHECK(DestroyWindow(window));CHECK(UnregisterClassW(type.lpszClassName,type.hInstance));
    ssa_pc_renderer_free(&cpu);ssa_pc_renderer_free(&gpu);ssa_vulkan_close(v);ssa_native_game_free(g);free(g);free(rom);return 0;
}
