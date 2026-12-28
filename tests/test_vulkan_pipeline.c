/* Pending render/presentation reuse, detached preparation and capture parity. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "godray_fixture.h"
static unsigned checks,draws,compares;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"pipeline line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "test_vulkan_sprite_fade.inc"
int main(int argc,char **argv)
{
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof(*g));
    CHECK(f && rom && g && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    SsaVulkanRenderer *v=ssa_vulkan_open(),*reference=ssa_vulkan_open();CHECK(v && reference);
    sprite_fade_gpu(v);
    SsaPcRenderer cpu={0},gpu={0};cpu.hardware=ssa_vulkan_backend(reference);gpu.hardware=ssa_vulkan_backend(v);gpu.device_present=1;
    WNDCLASSW type={0};type.lpfnWndProc=DefWindowProcW;type.hInstance=GetModuleHandleW(NULL);type.lpszClassName=L"SSA pending pipeline";
    CHECK(RegisterClassW(&type));HWND windows[2];
    for(unsigned i=0;i<2;++i){windows[i]=CreateWindowW(type.lpszClassName,L"Hidden",WS_OVERLAPPEDWINDOW,0,0,641,379,NULL,NULL,type.hInstance,NULL);CHECK(windows[i]);}
    for(unsigned batch=0;batch<12;++batch){
        if(g->loaded)ssa_native_game_free(g);
        CHECK(ssa_native_game_init(g,rom,0x800000,batch%3?3:0)==1 && ssa_native_game_step(g)==1 && ssa_native_game_prepare_view(g)==1);
        if(batch%3==1){g->pc_camera.x=-2048*65536;g->pc_camera.y=768*65536;g->pc_camera.z=224*65536;g->pc_camera.sector=9;g->pc_camera.heading=0;g->render_pitch=-4096;}
        if(batch%3==2){CHECK(godray_fixture_camera(g));g->render_pitch=0;}
        g->water_reflections=batch%3==1;g->godrays_enabled=batch%3==2;g->surface_decals_enabled=g->sprite_shadows_enabled=1;
        g->vulkan_features=batch&1?SSA_PC_AA|SSA_PC_AF|SSA_PC_AO:0;
        uint16_t palette[256];memcpy(palette,g->palette_effect.colors,sizeof palette);
        for(unsigned frame=0;frame<8;++frame){
            unsigned width=frame&1?641:321,height=frame&1?359:217;
            CHECK(ssa_pc_renderer_resize(&cpu,width,height)==1 && ssa_pc_renderer_resize(&gpu,width,height)==1);
            g->pc_camera.heading+=37;g->render_pitch+=11;
            for(unsigned i=0;i<256;++i)g->palette_effect.colors[i]=(uint16_t)(palette[i]^(frame&1?0x0421:0));
            uint32_t digest=ssa_native_game_arena_checksum(g);
            if(frame==7)CHECK(ssa_pc_renderer_draw(&cpu,g)==1);
            SsaVulkanTiming before=ssa_vulkan_timing(v);
            CHECK(ssa_pc_renderer_draw(&gpu,g)==1 && gpu.device_frame==2);++draws;
            SsaVulkanTiming after=ssa_vulkan_timing(v);
            CHECK(after.deferred_submissions>before.deferred_submissions);
            CHECK(after.materialize_bytes==before.materialize_bytes && after.scene_readback_bytes-before.scene_readback_bytes==(g->water_reflections?524288u:0u));
            if(frame==3)CHECK(SetWindowPos(windows[batch&1],NULL,0,0,801,601,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER));
            if(frame!=2){int ok=0;for(unsigned retry=0;retry<4 && !ok;++retry)ok=ssa_vulkan_present_device(v,windows[batch&1],&gpu,batch&1);CHECK(ok==1);}
            if(frame==4){/* Repeat a present without reusing its pending command pool or acquire semaphore. */
                CHECK(ssa_vulkan_present_device(v,windows[batch&1],&gpu,batch&1)==1);}
            CHECK(ssa_native_game_arena_checksum(g)==digest);
            if(frame==7){CHECK(ssa_pc_renderer_readback(&gpu)==1 && !memcmp(cpu.pixels,gpu.pixels,(size_t)width*height*4));++compares;}
        }
        if(batch%4==0){ssa_vulkan_present_reset(v);CHECK(ssa_vulkan_present(v,windows[batch&1],gpu.pixels,gpu.width,gpu.height,batch&1)==1);}
    }
    CHECK(ssa_vulkan_flush(v));SsaVulkanTiming timing=ssa_vulkan_timing(v);
    CHECK(timing.overlapping_prepares>20 && timing.deferred_presents>50 && timing.device_reflections>0 && timing.device_godray_spans>0);
    CHECK(timing.present_upload_bytes==3u*641*359*4);
    CHECK(!ssa_vulkan_validation_errors(v) && !ssa_vulkan_validation_errors(reference));
    ssa_vulkan_present_reset(v);
    for(unsigned i=0;i<2;++i)CHECK(DestroyWindow(windows[i]));
    CHECK(UnregisterClassW(type.lpszClassName,type.hInstance));
    /* Close must drain GPU work even when a later CPU-only scene was abandoned
     * and the caller has already released the view and gameplay allocations. */
    CHECK(ssa_pc_renderer_draw(&gpu,g)==1);
    uint32_t abandoned_palette[256]={0};
    CHECK(gpu.hardware->begin(gpu.hardware->context,&gpu,abandoned_palette,320,0,gpu.height)==1);
    ssa_pc_renderer_free(&cpu);ssa_pc_renderer_free(&gpu);ssa_native_game_free(g);
    ssa_vulkan_close(reference);ssa_vulkan_close(v);free(g);free(rom);
    printf("{\"result\":\"pass\",\"checks\":%u,\"draws\":%u,\"comparisons\":%u,\"deferred_submissions\":%llu,\"deferred_presents\":%llu,\"overlapping_prepares\":%llu,\"validation_errors\":0}\n",checks,draws,compares,(unsigned long long)timing.deferred_submissions,(unsigned long long)timing.deferred_presents,(unsigned long long)timing.overlapping_prepares);
    return 0;
}
