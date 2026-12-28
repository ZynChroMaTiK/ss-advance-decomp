#include "ssa/runtime_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"custom sky line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
 CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p);
 CHECK(fread(p,1,n,f)==(size_t)n && !fclose(f));*size=n;return p;}
int main(int argc,char **argv){size_t rn;uint8_t *rom;unsigned a,default_count=0,authored_count=0;
 SsaSkyAssets *original=calloc(1,sizeof(*original));CHECK(argc>=4 && original);rom=readfile(argv[1],&rn);
 CHECK(ssa_sky_assets_load(original,rom,rn)==1);
 for(a=2;a<(unsigned)argc;++a){size_t n;uint8_t *zip=readfile(argv[a],&n);SsaRuntimeMod mod={0};unsigned i;
  CHECK(ssa_runtime_mod_load(&mod,zip,n,rom,rn)==1 && mod.campaign.count);
  for(i=0;i<mod.campaign.count;++i){SsaNativeGame *g=calloc(1,sizeof(*g));unsigned family,k;CHECK(g);
   CHECK(ssa_native_game_init_room(g,rom,rn,mod.campaign.maps[i],mod.campaign.map_sizes[i])==1);
   if(g->custom.sky){
    CHECK(!g->sky.upper_enabled[0] && !g->sky.upper_enabled[1]);
    for(family=0;family<2;++family)for(k=0;k<120*768;++k)
     CHECK(g->sky.pixels[family][k]==g->custom.sky_pixels[k/768*640+k%768%640]);
    ++authored_count;
   }else{
    CHECK(g->sky.upper_enabled[0] && g->sky.upper_enabled[1]);
    for(family=0;family<2;++family){
     for(k=0;k<sizeof g->sky.pixels[family];++k)CHECK(g->sky.pixels[family][k]==g->custom_actor_palette[original->pixels[family][k]]);
     for(k=0;k<sizeof g->sky.upper[family];++k)CHECK(g->sky.upper[family][k]==g->custom_actor_palette[original->upper[family][k]]);
    }
    ++default_count;
   }
   ssa_native_game_free(g);free(g);
  }
  ssa_runtime_mod_free(&mod);free(zip);
 }
 CHECK(default_count && authored_count);printf("PASS %u default extended original skies and %u intact authored panoramas\n",default_count,authored_count);
 free(original);free(rom);return 0;
}
