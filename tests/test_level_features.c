/* Admission and point-location checks for the level feature review. */
#include "ssa/runtime_mod.h"
#include "ssa/room_preview.h"
#include "ssa/geometry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) {fprintf(stderr,"%s line %d: %s\n",path,__LINE__,#x);exit(1);} } while(0)

static void *read_file(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");
    long n;
    void *p;
    CHECK(f && !fseek(f,0,SEEK_END));
    n=ftell(f);CHECK(n>0);rewind(f);
    *size=(size_t)n;p=malloc(*size);
    CHECK(p && fread(p,1,*size,f)==*size && !fclose(f));
    return p;
}
int main(int argc,char **argv){
    const char *path="arguments";
    size_t rn,n;
    CHECK(argc>=4 && !(argc%2));
    void *rom=read_file(argv[1],&rn);
    for(int i=2;i<argc;i+=2){
        const char *mode=argv[i];
        path=argv[i+1];
        void *data=read_file(path,&n);
        if(!strcmp(mode,"campaign") || !strcmp(mode,"reject-mod")){
            SsaRuntimeMod *m=calloc(1,sizeof(*m));CHECK(m);
            int result=ssa_runtime_mod_load(m,data,n,rom,rn);
            if(!strcmp(mode,"campaign")){CHECK(result==1 && m->campaign.count);}
            else CHECK(result<0);
            ssa_runtime_mod_free(m);free(m);
        }else{
            SsaRoomPreview *r=calloc(1,sizeof(*r));CHECK(r);
            if(!strcmp(mode,"arena")){CHECK(ssa_arena_preview_load(r,data,n)==1);}
            else{
                int result=ssa_room_preview_load(r,data,n);
                if(!strcmp(mode,"reject")){CHECK(result<0 && !r->loaded);}
                else{
                    CHECK(result==1);
                    if(!strcmp(mode,"concave")){
                        CHECK(r->map.sector_tree && r->map.sector_count==2 && r->map.node_count==1);
                        CHECK(ssa_map_sector(&r->map,128*65536,384*65536)==0);
                        CHECK(ssa_map_sector(&r->map,384*65536,128*65536)==0);
                        CHECK(ssa_map_sector(&r->map,384*65536,384*65536)==-1);
                        CHECK(ssa_map_sector(&r->map,512*65536,128*65536)==0);
                        CHECK(ssa_map_sector(&r->map,512*65536+1,128*65536)==1);
                    }else CHECK(!strcmp(mode,"fence") && r->map.masked_portals==1 && !r->map.sector_tree);
                }
            }
            ssa_room_preview_free(r);free(r);
        }
        printf("PASS %s %s\n",mode,path);
        free(data);
    }
    free(rom);return 0;
}
