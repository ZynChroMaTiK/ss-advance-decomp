/* Same-process, alternating-order comparison avoids attributing laptop power
 * changes between separate launches to reflection implementation differences. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static double now(void){LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return (double)t.QuadPart/f.QuadPart;}
static uint64_t hash(const SsaPcRenderer *r){
    const uint8_t *p=(const uint8_t *)r->pixels;size_t n=(size_t)r->width*r->height*4;uint64_t h=UINT64_C(14695981039346656037);
    while(n--){h^=*p++;h*=UINT64_C(1099511628211);}return h;
}
static int compare(const void *a,const void *b){double x=*(const double *)a,y=*(const double *)b;return x<y?-1:x>y;}
int main(int argc,char **argv){
    SsaNativeGame *g=calloc(1,sizeof *g);SsaPcRenderer *r=calloc(1,sizeof *r);uint8_t *rom=malloc(0x800000);
    unsigned frames=argc>2?(unsigned)atoi(argv[2]):90;SsaVulkanRenderer *v;SsaPcHardware cpu;FILE *file;
    double *times=malloc((size_t)frames*2*sizeof *times);
    if(argc<2 || frames<2 || frames>10000 || !times || !g || !r || !rom)return 1;
    file=fopen(argv[1],"rb");if(!file || fread(rom,1,0x800000,file)!=0x800000)return 1;fclose(file);
    unsigned compact=argc>3 && !strcmp(argv[3],"compact");
    v=ssa_vulkan_open();if(!v)return 1;cpu=*ssa_vulkan_backend(v);if(compact)cpu.end_compact=NULL;else{cpu.reflection=NULL;cpu.reflection_source=NULL;}
    if(ssa_native_game_init(g,rom,0x800000,3)!=1 || ssa_native_game_step(g)!=1 || ssa_pc_renderer_resize(r,1920,1080)!=1)return 1;
    g->pc_camera.x=-2048*65536;g->pc_camera.y=768*65536;g->pc_camera.z=224*65536;g->pc_camera.sector=9;
    g->render_pitch=-4096;g->surface_decals_enabled=g->water_reflections=1;g->godrays_enabled=g->vulkan_features=0;
    printf("{\"comparison\":\"%s\",\"device\":\"%s\",\"width\":1920,\"height\":1080,\"frames\":%u,\"cases\":[",compact?"full-vs-compact-readback":"cpu-vs-gpu-reflection",ssa_vulkan_device(v),frames);
    for(unsigned shadows=0;shadows<2;++shadows){double sum[2]={0};uint64_t readback[2]={0},upload[2]={0};unsigned passes[2]={0};
        g->sprite_shadows_enabled=shadows;
        for(unsigned i=0;i<6;++i){r->hardware=i&1?&cpu:ssa_vulkan_backend(v);if(ssa_pc_renderer_draw(r,g)!=1)return 1;}
        for(unsigned i=0;i<frames;++i){uint64_t hashes[2];g->pc_camera.heading=(uint16_t)(i*17);g->frame_game.counter=i*6;
            for(unsigned order=0;order<2;++order){unsigned mode=(i+order)&1;SsaVulkanTiming a,b;double t;
                r->hardware=mode?ssa_vulkan_backend(v):&cpu;a=ssa_vulkan_timing(v);t=now();
                if(ssa_pc_renderer_draw(r,g)!=1)return 1;
                times[mode*frames+i]=(now()-t)*1000;sum[mode]+=times[mode*frames+i];b=ssa_vulkan_timing(v);
                readback[mode]+=b.scene_readback_bytes-a.scene_readback_bytes;upload[mode]+=b.scene_upload_bytes-a.scene_upload_bytes;
                passes[mode]+=b.reflection_passes-a.reflection_passes;hashes[mode]=hash(r);
            }
            if(hashes[0]!=hashes[1]){fprintf(stderr,"Reflection mismatch at %u/%u\n",shadows,i);return 1;}
        }
        for(unsigned mode=0;mode<2;++mode)qsort(times+mode*frames,frames,sizeof *times,compare);
        printf("%s{\"shadows\":%u,\"hashes_equal\":true,\"cpu_mean_ms\":%.3f,\"gpu_mean_ms\":%.3f,\"cpu_median_ms\":%.3f,\"gpu_median_ms\":%.3f,\"cpu_readback_mib\":%.3f,\"gpu_readback_mib\":%.3f,\"cpu_upload_mib\":%.3f,\"gpu_upload_mib\":%.3f,\"accelerated_passes\":%u}",
            shadows?",":"",shadows,sum[0]/frames,sum[1]/frames,times[frames/2],times[frames+frames/2],
            (double)readback[0]/frames/1048576,(double)readback[1]/frames/1048576,
            (double)upload[0]/frames/1048576,(double)upload[1]/frames/1048576,passes[1]);fflush(stdout);
    }
    puts("]}");ssa_pc_renderer_free(r);ssa_native_game_free(g);ssa_vulkan_close(v);free(times);free(r);free(g);free(rom);return 0;
}
