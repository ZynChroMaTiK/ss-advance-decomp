#include "ssa/native_game.h"
#include "ssa/room_preview.h"
#include "ssa/pc_renderer.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"original import line %d: %s\n",__LINE__,#x);exit(1);} } while(0)
static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static int s16(const uint8_t *p){return (int16_t)u16(p);}
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=16*1024*1024);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv){uint8_t *rom;size_t rom_size;int file;unsigned views=0,cells=0;
#ifdef _WIN32
    SsaVulkanRenderer *vk;
#endif
    CHECK(argc>=3);rom=read_file(argv[1],&rom_size);
    if(!strcmp(argv[2],"--reject")){
        for(file=3;file<argc;++file){SsaRoomPreview p={0};size_t n;uint8_t *zip=read_file(argv[file],&n);
            CHECK(ssa_room_preview_load(&p,zip,n)!=1);CHECK(!p.loaded);ssa_room_preview_free(&p);free(zip);}
        free(rom);puts("PASS malformed imported preview rejection");return 0;
    }
#ifdef _WIN32
    vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(file=2;file<argc;++file){SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer r={0},*indexed=NULL;
        uint8_t pixels[14400],*zip;size_t n;unsigned i,j,samples=0;
        CHECK(g);zip=read_file(argv[file],&n);CHECK(ssa_native_game_init_room(g,rom,rom_size,zip,n)==1);free(zip);
        CHECK(g->room_preview && g->map.leaf_count==g->map.sector_count);
        CHECK(g->custom.count<=64 && g->plan.object_count==g->custom.count);
        for(i=0;i<30;++i)CHECK(ssa_native_game_step(g)==1);
        CHECK(g->world.entity_count==g->spawn.pool.active_count+g->spawn.scenery_count);
        CHECK(ssa_pc_renderer_resize(&r,320,200)==1);
        for(i=0;i<g->map.leaf_count;++i){const uint8_t *leaf=g->map.data+g->map.leaves+8*i;
            unsigned count=u16(leaf),first=u16(leaf+2),sector=u16(leaf+4);int64_t x=0,y=0;
            CHECK(count>=3 && sector==i);
            for(j=0;j<count;++j){const uint8_t *seg=g->map.data+g->map.segments+16*(first+j),*v=g->map.data+g->map.vertices+4*u16(seg);
                x+=s16(v);y+=s16(v+2);}
            x=x*65536/count;y=y*65536/count;CHECK(ssa_map_sector(&g->map,(int32_t)x,(int32_t)y)==(int)sector);++cells;
            if(i%(g->map.leaf_count/8+1))continue;
            g->pc_camera.x=(int32_t)x;g->pc_camera.y=(int32_t)y;
            g->pc_camera.z=(s16(g->map.data+g->map.sectors+20*sector)+64)*65536;
            g->pc_camera.sector=(int)sector;g->pc_camera.heading=(uint16_t)(i*719);g->render_pitch=2048;
            r.hardware=NULL;CHECK(ssa_pc_scene_draw(&r,g)==1);
            g->render_view.camera=g->pc_camera;CHECK(ssa_pc_scene_reference(&indexed,g,pixels)==1);
#ifdef _WIN32
            r.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&r,g)==1);r.hardware=NULL;
#endif
            ++samples;++views;
        }
        printf("PASS %s: %u cells, %u actors, %u views in all renderers, 30 simulation ticks\n",argv[file],g->map.leaf_count,g->custom.count,samples);fflush(stdout);
        if(indexed){ssa_pc_renderer_free(indexed);free(indexed);}ssa_pc_renderer_free(&r);ssa_native_game_free(g);free(g);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    free(rom);printf("PASS original import: %u cell queries, %u views\n",cells,views);return 0;
}
