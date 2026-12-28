#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include "ssa/settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,draws;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"compose line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(int argc,char **argv)
{
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof(*g));
    CHECK(f && rom && g && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_native_game_init(g,rom,0x800000,0)==1 && ssa_native_game_step(g)==1);
    SsaVulkanRenderer *v=ssa_vulkan_open();CHECK(v);
    SsaPcRenderer reference={0},device={0};reference.hardware=device.hardware=ssa_vulkan_backend(v);device.device_present=1;
    for(unsigned size=0;size<3;++size){unsigned w=size==0?321:size==1?640:1280,h=size==0?217:size==1?359:720;
        CHECK(ssa_pc_renderer_resize(&reference,w,h)==1 && ssa_pc_renderer_resize(&device,w,h)==1);
        for(unsigned style=0;style<2;++style){CHECK(ssa_native_game_hud_style(g,style?SSA_HUD_CLASSIC:SSA_HUD_ORIGINAL)==1);
            for(unsigned flags=0;flags<32;++flags)for(unsigned state=0;state<4;++state){
                g->surface_decals_enabled=flags&1;g->sprite_shadows_enabled=(flags>>1)&1;g->vulkan_features=flags&4?SSA_PC_AF:0;
                if(flags&8)g->vulkan_features|=SSA_PC_AA;
                if(flags&16)g->vulkan_features|=SSA_PC_AO|SSA_PC_MOTION;
                g->water_reflections=g->godrays_enabled=0;g->hud_netricsa_ticks=state==0?0:state==1?285:state==2?240:30;
                g->weapon_bob_x=(int)state*257-258;g->weapon_bob_y=(int)state*129;
                CHECK(ssa_native_game_prepare_view(g)==1);
                if(state==3)g->oam.count=0;
                uint32_t digest=ssa_native_game_arena_checksum(g);
                CHECK(ssa_pc_renderer_draw(&reference,g)==1);
                SsaVulkanTiming before=ssa_vulkan_timing(v);
                CHECK(ssa_pc_renderer_draw(&device,g)==1 && device.device_frame==2);
                SsaPcFrame borrowed;CHECK(ssa_pc_renderer_frame(&device,&borrowed)==1);
                CHECK(borrowed.owner==&device && !borrowed.pixels && borrowed.width==w && borrowed.height==h && !borrowed.device_faded);
                SsaVulkanTiming after=ssa_vulkan_timing(v);
                CHECK(after.scene_readback_bytes==before.scene_readback_bytes && after.resident_frames==before.resident_frames+1);
                CHECK(ssa_pc_renderer_readback(&device)==1 && device.device_frame==3);
                CHECK(ssa_pc_renderer_frame(&device,&borrowed)==1 && borrowed.pixels==device.pixels && borrowed.state==SSA_PC_FRAME_READBACK);
                if(memcmp(reference.pixels,device.pixels,(size_t)w*h*4)){
                    for(size_t p=0;p<(size_t)w*h;++p)if(reference.pixels[p]!=device.pixels[p]){
                        fprintf(stderr,"mismatch %ux%u style%u flags%u state%u at%zu: %08x %08x\n",w,h,style,flags,state,p,reference.pixels[p],device.pixels[p]);break;}
                    CHECK(0);
                }
                CHECK(ssa_pc_renderer_readback(&device)==1 && ssa_native_game_arena_checksum(g)==digest);++draws;
            }
        }
    }
    /* Existing actor artwork as a screen-effect fixture; both mirrored and
     * unmirrored, with fractional origins at odd native resolution. */
    CHECK(ssa_pc_renderer_resize(&reference,321,217)==1 && ssa_pc_renderer_resize(&device,321,217)==1);
    CHECK(ssa_native_game_prepare_view(g)==1);
    unsigned actor=0;while(actor<g->spawn.pool.active_count && (!g->sources[actor].animation || !g->sources[actor].entity))++actor;
    CHECK(actor<g->spawn.pool.active_count);SsaActorSource saved=g->sources[actor];
    g->alternates.enabled=1;g->vulkan_features=SSA_PC_AA|SSA_PC_AO;
    for(unsigned flip=0;flip<2;++flip){g->sources[actor].flags=0x2000|(flip?SSA_ACTOR_SCREEN_MIRROR:0);
        CHECK(ssa_pc_renderer_draw(&reference,g)==1 && ssa_pc_renderer_draw(&device,g)==1 && device.device_frame==2);
        CHECK(ssa_pc_renderer_readback(&device)==1 && !memcmp(reference.pixels,device.pixels,321*217*4));}
    g->sources[actor]=saved;
    /* Moving-device history dispatches blur while retaining pixels on GPU. */
    g->vulkan_features=SSA_PC_AA|SSA_PC_AO|SSA_PC_MOTION;
    CHECK(ssa_pc_renderer_draw(&device,g)==1);
    SsaVulkanTiming motion_before=ssa_vulkan_timing(v);g->pc_camera.heading+=256;++g->frame_game.counter;
    CHECK(ssa_pc_renderer_draw(&device,g)==1 && device.device_frame==2);
    SsaVulkanTiming motion_after=ssa_vulkan_timing(v);
    CHECK(motion_after.post_passes==motion_before.post_passes+3 && motion_after.scene_readback_bytes==motion_before.scene_readback_bytes);
    CHECK(ssa_pc_renderer_readback(&device)==1);
    WNDCLASSW type={0};type.lpfnWndProc=DefWindowProcW;type.hInstance=GetModuleHandleW(NULL);type.lpszClassName=L"SSA device composition";
    CHECK(RegisterClassW(&type));HWND window=CreateWindowW(type.lpszClassName,L"Hidden",WS_OVERLAPPEDWINDOW,0,0,641,379,NULL,NULL,type.hInstance,NULL);CHECK(window);
    g->vulkan_features=SSA_PC_AA|SSA_PC_AO;
    for(unsigned frame=0;frame<12;++frame){unsigned w=frame&1?641:321,h=frame&1?359:217;
        CHECK(SetWindowPos(window,NULL,0,0,frame&1?801:641,frame&1?601:379,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER));
        CHECK(ssa_pc_renderer_resize(&reference,w,h)==1 && ssa_pc_renderer_resize(&device,w,h)==1);
        CHECK(ssa_pc_renderer_draw(&reference,g)==1 && ssa_pc_renderer_draw(&device,g)==1 && device.device_frame==2);
        SsaVulkanTiming before=ssa_vulkan_timing(v);
        for(unsigned repeat=0;repeat<2;++repeat){int ok=0;
            for(unsigned retry=0;retry<4 && !ok;++retry)ok=ssa_vulkan_present_device(v,window,&device,frame&1);
            CHECK(ok==1);}
        SsaVulkanTiming after=ssa_vulkan_timing(v);
        CHECK(after.present_upload_bytes==before.present_upload_bytes && after.materialize_bytes==before.materialize_bytes);
        CHECK(ssa_pc_renderer_readback(&device)==1 && !memcmp(reference.pixels,device.pixels,(size_t)w*h*4));
        CHECK(!ssa_vulkan_present_device(v,window,&device,0));
        ssa_vulkan_present_reset(v);
        device.pixels[0]^=0xffffff;CHECK(ssa_vulkan_present(v,window,device.pixels,w,h,0)==1);
    }
    ssa_vulkan_present_reset(v);CHECK(DestroyWindow(window));CHECK(UnregisterClassW(type.lpszClassName,type.hInstance));
    CHECK(ssa_pc_renderer_draw(&device,g)==1 && device.device_frame==2);
    CHECK(ssa_pc_renderer_draw(&reference,g)==1 && ssa_pc_renderer_readback(&device)==-1);
    CHECK(ssa_pc_renderer_draw(&device,g)==1 && ssa_pc_renderer_readback(&device)==1);
    device.device_fade_scale=128;device.device_fade_gain=64;
    CHECK(ssa_pc_renderer_draw(&device,g)==1);SsaPcFrame faded;
    device.device_fade_scale=0;
    CHECK(ssa_pc_renderer_frame(&device,&faded)==1 && faded.device_faded && !faded.pixels);
    CHECK(ssa_pc_renderer_readback(&device)==1);
    CHECK(ssa_pc_renderer_frame(&device,&faded)==1 && faded.device_faded && faded.pixels==device.pixels);
    /* An older/unsupported backend retains valid CPU effect captures. */
    SsaPcHardware fallback=*device.hardware;fallback.effects_supported=NULL;device.hardware=&fallback;
    for(unsigned feature=0;feature<2;++feature){g->vulkan_features=0;g->godrays_enabled=feature==0;g->water_reflections=feature==1;
        CHECK(ssa_pc_renderer_draw(&reference,g)==1 && ssa_pc_renderer_draw(&device,g)==1 && !device.device_frame);
        CHECK(!memcmp(reference.pixels,device.pixels,(size_t)device.width*device.height*4));}
    CHECK(!ssa_vulkan_validation_errors(v));
    printf("{\"result\":\"pass\",\"checks\":%u,\"resident_draws\":%u,\"validation_errors\":%u}\n",checks,draws,ssa_vulkan_validation_errors(v));
    ssa_pc_renderer_free(&reference);ssa_pc_renderer_free(&device);ssa_vulkan_close(v);ssa_native_game_free(g);free(g);free(rom);return 0;
}
