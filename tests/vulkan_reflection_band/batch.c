/* Same helpers and setup as the per-frame diagnostic; timing retains overlap. */
#define main per_frame_benchmark
#include "bench.c"
#undef main
int main(int argc,char **argv)
{
    CHECK(argc==6);unsigned frames=(unsigned)atoi(argv[2]),w=(unsigned)atoi(argv[3]),h=(unsigned)atoi(argv[4]),mask=(unsigned)atoi(argv[5]);
    CHECK(frames>=2 && frames<=10000 && w && h && mask<8);
    FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof *g);
    uint32_t *reference=malloc((size_t)w*h*4);CHECK(f && rom && g && reference && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    SsaVulkanRenderer *v=ssa_vulkan_open();CHECK(v);SsaPcRenderer r={0};r.hardware=ssa_vulkan_backend(v);r.device_present=1;
    CHECK(ssa_pc_renderer_resize(&r,w,h)==1 && ssa_native_game_init(g,rom,0x800000,3)==1 && ssa_native_game_step(g)==1);
    g->pc_camera.x=-2048*65536;g->pc_camera.y=768*65536;g->pc_camera.z=224*65536;g->pc_camera.sector=9;
    g->render_pitch=-4096;g->surface_decals_enabled=g->water_reflections=1;g->godrays_enabled=0;g->vulkan_features=mask;
    printf("{\"result\":\"pass\",\"width\":%u,\"height\":%u,\"mask\":%u,\"frames\":%u,\"cases\":[",w,h,mask,frames);
    for(unsigned shadows=0;shadows<2;++shadows){double times[2][6],sum[2]={0};g->sprite_shadows_enabled=shadows;
        printf("%s{\"shadows\":%u,\"pairs\":[",shadows?",":"",shadows);
        for(unsigned pair=0;pair<6;++pair){double ms[2];
            for(unsigned pass=0;pass<2;++pass){unsigned mode=(pair+pass)&1;ssa_band_mode(mode);
                for(unsigned warm=0;warm<3;++warm)CHECK(ssa_pc_renderer_draw(&r,g)==1);
                CHECK(ssa_vulkan_flush(v));uint32_t digest=ssa_native_game_arena_checksum(g);double start=now();
                for(unsigned frame=0;frame<frames;++frame){g->pc_camera.heading=(uint16_t)(frame*17);CHECK(ssa_pc_renderer_draw(&r,g)==1);}
                CHECK(ssa_vulkan_flush(v));ms[mode]=(now()-start)*1000/frames;times[mode][pair]=ms[mode];sum[mode]+=ms[mode];
                CHECK(ssa_pc_renderer_readback(&r)==1);
                if(!pass)memcpy(reference,r.pixels,(size_t)w*h*4);else CHECK(!memcmp(reference,r.pixels,(size_t)w*h*4));
                CHECK(ssa_native_game_arena_checksum(g)==digest);
            }
            printf("%s{\"full_ms\":%.6f,\"band_ms\":%.6f}",pair?",":"",ms[1],ms[0]);fflush(stdout);
        }
        for(unsigned mode=0;mode<2;++mode)qsort(times[mode],6,sizeof(double),order);
        printf("],\"full_mean_ms\":%.6f,\"band_mean_ms\":%.6f,\"full_median_ms\":%.6f,\"band_median_ms\":%.6f}",sum[1]/6,sum[0]/6,(times[1][2]+times[1][3])/2,(times[0][2]+times[0][3])/2);
    }
    CHECK(!ssa_vulkan_validation_errors(v));puts("]}");ssa_pc_renderer_free(&r);ssa_native_game_free(g);ssa_vulkan_close(v);free(reference);free(g);free(rom);return 0;
}
