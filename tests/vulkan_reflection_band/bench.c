/* Alternating full-copy/band-copy frames on one ordinary GPU command path.
 * No timestamp barriers; completion is inside timing, readback outside it. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void ssa_band_mode(unsigned mode);
static double now(void){LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return (double)t.QuadPart/f.QuadPart;}
static int order(const void *a,const void *b){double x=*(const double *)a,y=*(const double *)b;return x<y?-1:x>y;}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"band bench %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(int argc,char **argv)
{
    CHECK(argc==6);unsigned frames=(unsigned)atoi(argv[2]),w=(unsigned)atoi(argv[3]),h=(unsigned)atoi(argv[4]),mask=(unsigned)atoi(argv[5]);
    CHECK(frames>=2 && frames<=10000 && w && h && mask<8);
    FILE *f=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof *g);
    double *times=malloc((size_t)frames*2*sizeof *times);uint32_t *reference=malloc((size_t)w*h*4);
    CHECK(f && rom && g && times && reference && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    SsaVulkanRenderer *v=ssa_vulkan_open();CHECK(v);SsaPcRenderer r={0};r.hardware=ssa_vulkan_backend(v);r.device_present=1;
    CHECK(ssa_pc_renderer_resize(&r,w,h)==1 && ssa_native_game_init(g,rom,0x800000,3)==1 && ssa_native_game_step(g)==1);
    g->pc_camera.x=-2048*65536;g->pc_camera.y=768*65536;g->pc_camera.z=224*65536;g->pc_camera.sector=9;
    g->render_pitch=-4096;g->surface_decals_enabled=g->water_reflections=1;g->godrays_enabled=0;g->vulkan_features=mask;
    printf("{\"result\":\"pass\",\"width\":%u,\"height\":%u,\"mask\":%u,\"frames\":%u,\"cases\":[",w,h,mask,frames);
    for(unsigned shadows=0;shadows<2;++shadows){double sum[2]={0};g->sprite_shadows_enabled=shadows;
        for(unsigned i=0;i<6;++i){ssa_band_mode(i&1);CHECK(ssa_pc_renderer_draw(&r,g)==1 && ssa_vulkan_flush(v));}
        for(unsigned frame=0;frame<frames;++frame){g->pc_camera.heading=(uint16_t)(frame*17);uint32_t digest=ssa_native_game_arena_checksum(g);
            for(unsigned pass=0;pass<2;++pass){unsigned mode=(frame+pass)&1;ssa_band_mode(mode);double start=now();
                CHECK(ssa_pc_renderer_draw(&r,g)==1 && ssa_vulkan_flush(v));double elapsed=(now()-start)*1000;
                times[mode*frames+frame]=elapsed;sum[mode]+=elapsed;
                CHECK(ssa_pc_renderer_readback(&r)==1);
                if(!pass)memcpy(reference,r.pixels,(size_t)w*h*4);else CHECK(!memcmp(reference,r.pixels,(size_t)w*h*4));
                CHECK(ssa_native_game_arena_checksum(g)==digest);
            }
        }
        for(unsigned mode=0;mode<2;++mode)qsort(times+mode*frames,frames,sizeof *times,order);
        printf("%s{\"shadows\":%u,\"full_mean_ms\":%.6f,\"band_mean_ms\":%.6f,\"full_median_ms\":%.6f,\"band_median_ms\":%.6f,\"matched_frames\":%u}",shadows?",":"",shadows,sum[1]/frames,sum[0]/frames,times[frames+frames/2],times[frames/2],frames);
    }
    CHECK(!ssa_vulkan_validation_errors(v));puts("]}");ssa_pc_renderer_free(&r);ssa_native_game_free(g);ssa_vulkan_close(v);free(times);free(reference);free(g);free(rom);return 0;
}
