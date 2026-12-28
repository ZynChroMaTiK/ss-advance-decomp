#include "ssa/runtime_mod.h"
#include "ssa/pc_renderer.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"roof probe line%d\n",__LINE__);exit(1);}}while(0)
static unsigned char *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;unsigned char *p;CHECK(f);fseek(f,0,SEEK_END);n=ftell(f);rewind(f);p=malloc(n);CHECK(p);CHECK(fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static unsigned u16(const unsigned char *p){return p[0]|(unsigned)p[1]<<8;}
static unsigned rgb(unsigned n){unsigned r=n&31,g=(n>>5)&31,b=(n>>10)&31;return (((r<<3)|(r>>2))<<16)|(((g<<3)|(g>>2))<<8)|((b<<3)|(b>>2));}
static void entrance(SsaNativeGame *,SsaPcRenderer *);
static void audit(SsaRuntimeMod *mod,const unsigned char *rom,size_t rn){unsigned map,total=0,failures=0;
 for(map=0;map<mod->campaign.count;++map){SsaNativeGame *g=calloc(1,sizeof *g);SsaPcRenderer r={0};unsigned i,j,sample,active,props,count=0;
  CHECK(ssa_native_game_init_room(g,rom,rn,mod->campaign.maps[map],mod->campaign.map_sizes[map])==1);
  CHECK(ssa_native_game_draw(g)==1);active=g->spawn.pool.active_count;props=g->static_prop_count;g->spawn.pool.active_count=0;g->static_prop_count=0;
  CHECK(ssa_pc_renderer_resize(&r,65,65)==1);g->render_pitch=16384;g->pc_camera.heading=0;
  for(i=0;i<g->map.leaf_count;++i){const unsigned char *leaf=g->map.data+g->map.leaves+8*i,*sector=g->map.data+g->map.sectors+20*u16(leaf+4);unsigned n=u16(leaf),first=u16(leaf+2);int64_t x=0,y=0;
   int floor=(int16_t)u16(sector),ceiling=(int16_t)u16(sector+2);if(!sector[11] || ceiling-floor<128)continue;
   for(j=0;j<n;++j){const unsigned char *seg=g->map.data+g->map.segments+16*(first+j),*v=g->map.data+g->map.vertices+4*u16(seg);x+=(int16_t)u16(v);y+=(int16_t)u16(v+2);}
   for(sample=0;sample<5;++sample){
   int64_t sx=x*65536/n,sy=y*65536/n;
   if(sample){const unsigned char *seg=g->map.data+g->map.segments+16*(first+(sample-1)%n),*v=g->map.data+g->map.vertices+4*u16(seg);
    sx=(3*sx+(int64_t)(int16_t)u16(v)*65536)/4;sy=(3*sy+(int64_t)(int16_t)u16(v+2)*65536)/4;}
   g->pc_camera.x=(int32_t)sx;g->pc_camera.y=(int32_t)sy;g->pc_camera.z=(floor+64)*65536;g->pc_camera.sector=u16(leaf+4);
   CHECK(ssa_pc_scene_draw(&r,g)==1);
   if(r.pixels[32*65+32]!=rgb(g->palette_effect.colors[sector[11]])){fprintf(stderr,"roof mismatch map%u cell%u actual%d xy%d,%d floor%d ceil%d depth%f color%u expected%x got%x\n",map,i,ssa_map_sector(&g->map,g->pc_camera.x,g->pc_camera.y),g->pc_camera.x/65536,g->pc_camera.y/65536,floor,ceiling,r.depth[32*65+32],sector[11],rgb(g->palette_effect.colors[sector[11]]),r.pixels[32*65+32]);++failures;}
   ++count;}
  }
  if(map==0)entrance(g,&r);
  printf("PASS map%u %u roof samples\n",map,count);fflush(stdout);total+=count;g->spawn.pool.active_count=active;g->static_prop_count=props;ssa_pc_renderer_free(&r);ssa_native_game_free(g);free(g);
 }
 printf("%u roof samples, %u failures\n",total,failures);CHECK(!failures);
}
static void entrance(SsaNativeGame *g,SsaPcRenderer *r){
 /* E1M1 south entrance beside the central outdoor pool. The upper sky band
  * used to contain STARTAN, while the doorway roof must remain solid. */
 g->pc_camera.x=1160*65536;g->pc_camera.y=-88*65536;g->pc_camera.z=-12*65536;
 g->pc_camera.heading=32768;g->pc_camera.sector=ssa_map_sector(&g->map,g->pc_camera.x,g->pc_camera.y);g->render_pitch=2500;
 CHECK(ssa_pc_renderer_resize(r,960,640)==1);CHECK(ssa_pc_scene_draw(r,g)==1);
 CHECK(r->pixels[100*960+480]==0xc6c6bd);CHECK(r->pixels[290*960+480]==0x313110);
#ifdef _WIN32
 {SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);r->hardware=ssa_vulkan_backend(vk);
 CHECK(ssa_pc_scene_draw(r,g)==1);
 CHECK(r->pixels[100*960+480]==0xc6c6bd);CHECK(r->pixels[290*960+480]==0x313110);
 CHECK(!ssa_vulkan_validation_errors(vk));r->hardware=NULL;ssa_vulkan_close(vk);}
#endif
 {SsaPcRenderer *owner=NULL;uint8_t indexed[14400];g->render_view.camera=g->pc_camera;
 CHECK(ssa_pc_scene_reference(&owner,g,indexed)==1);
 CHECK(rgb(g->palette_effect.colors[indexed[60]])==0xc6c6bd);
 CHECK(rgb(g->palette_effect.colors[indexed[25*120+60]])==0x313110);
 ssa_pc_renderer_free(owner);free(owner);}
 printf("PASS pool entrance sky and indoor lintel: software, indexed, Windows Vulkan\n");
}
int main(int argc,char **argv){SsaRuntimeMod mod={0};SsaNativeGame *g=calloc(1,sizeof *g);SsaPcRenderer r={0};size_t rn,zn;unsigned char *rom,*zip;unsigned i;FILE *f;
 CHECK(argc==11 || argc==12 || (argc==4 && !strcmp(argv[3],"--audit")));rom=readfile(argv[1],&rn);zip=readfile(argv[2],&zn);CHECK(ssa_runtime_mod_load(&mod,zip,zn,rom,rn)==1);
 if(argc==4){audit(&mod,rom,rn);ssa_runtime_mod_free(&mod);free(g);free(zip);free(rom);return 0;}
 i=atoi(argv[3]);CHECK(i<mod.campaign.count);CHECK(ssa_native_game_init_room(g,rom,rn,mod.campaign.maps[i],mod.campaign.map_sizes[i])==1);
 CHECK(ssa_native_game_draw(g)==1);g->pc_camera.x=atoi(argv[4])*65536;g->pc_camera.y=atoi(argv[5])*65536;g->pc_camera.z=atoi(argv[6])*65536;
 g->pc_camera.heading=(unsigned)atoi(argv[7]);g->pc_camera.sector=ssa_map_sector(&g->map,g->pc_camera.x,g->pc_camera.y);g->render_pitch=atoi(argv[8]);
 if(atoi(argv[9]))for(i=0;i<g->custom.mover_count;++i){SsaCustomMover *m=&g->custom.movers[i];unsigned char *s=g->map.data+g->map.sectors+20*m->sector;if(!m->kind){s[2]=(unsigned)m->upper;s[3]=(unsigned)m->upper>>8;}}
 if(argc==12){uint8_t indexed[14400];SsaPcRenderer *owner=&r;g->render_view.camera=g->pc_camera;CHECK(ssa_pc_scene_reference(&owner,g,indexed)==1);}
 else {CHECK(ssa_pc_renderer_resize(&r,960,640)==1);CHECK(ssa_pc_renderer_draw(&r,g)==1);}
 f=fopen(argv[10],"wb");CHECK(f);fprintf(f,"P6\n%u %u\n255\n",r.width,r.height);
 for(i=0;i<r.width*r.height;++i){unsigned char p[3]={r.pixels[i]>>16,r.pixels[i]>>8,r.pixels[i]};fwrite(p,1,3,f);}fclose(f);
 printf("sector%d\n",g->pc_camera.sector);ssa_pc_renderer_free(&r);ssa_native_game_free(g);free(g);ssa_runtime_mod_free(&mod);free(zip);free(rom);return 0;
}
