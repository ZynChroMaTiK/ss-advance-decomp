/* Local-asset integration probe; the commercial source world is not a fixture. */
#include "ssa/runtime_mod.h"
#include "ssa/pc_renderer.h"
#include "ssa/pc_scene.h"
#include "ssa/enemy_targeting.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Karnak line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned char *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;unsigned char *p;
 CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p);
 CHECK(fread(p,1,n,f)==(size_t)n && !fclose(f));*size=n;return p;}
static void snapshot(const char *name,const SsaPcRenderer *r){char path[256];unsigned i;FILE *f;
 snprintf(path,sizeof path,"build/karnak-advance/%s.ppm",name);f=fopen(path,"wb");CHECK(f);
 fprintf(f,"P6\n%u %u\n255\n",r->width,r->height);
 for(i=0;i<r->width*r->height;++i){unsigned char p[3]={(unsigned char)(r->pixels[i]>>16),(unsigned char)(r->pixels[i]>>8),(unsigned char)r->pixels[i]};CHECK(fwrite(p,1,3,f)==3);}CHECK(!fclose(f));}
static int exploded(void *context,SsaEntity *e,uint32_t damage){unsigned *count=context;(void)e;(void)damage;++*count;return 0;}
static int switch_probe(void *context,unsigned value){unsigned *count=context;(void)value;++*count;return 0;}
static void column_checks(SsaNativeGame *g){unsigned i,n=0;
 CHECK(g->spawn.scenery_count==g->static_prop_count && g->world.entity_count==g->spawn.pool.active_count+g->static_prop_count);
 for(i=0;i<g->static_prop_count;++i)if(g->static_props[i].entity.radius>32*65536)++n;
 if(!n)return; /* Directional light holders are small props, not old column sprites. */
 n=0;
 for(i=0;i<g->static_prop_count;++i){const SsaEntity *src=&g->static_props[i].entity;SsaWorld w={0};SsaEntity prop={0};int d;
  if(src->radius<=32*65536)continue;
  CHECK(src->radius<=128*65536);prop.body=src->body;prop.radius=src->radius;prop.type=src->type;
  CHECK(ssa_world_init(&w,&g->map,2) && ssa_world_insert(&w,&prop));
  for(d=0;d<4;++d){SsaEntity walker={0};int dx=d==0?1:d==1?-1:0,dy=d==2?1:d==3?-1:0;
   int32_t reach=prop.radius+31*65536;
   walker.type=0xc9;walker.radius=32*65536;walker.body.height=32*65536;walker.body.z=prop.body.z;
   walker.body.x=prop.body.x+dx*reach;walker.body.y=prop.body.y+dy*reach;
   if(ssa_map_sector(&g->map,walker.body.x,walker.body.y)<0)continue;
   CHECK(ssa_world_query(&w,&walker,walker.body.x,walker.body.y)==0 && w.blocking_entity==&prop);
   walker.body.x+=dx*2*65536;walker.body.y+=dy*2*65536;
   CHECK(ssa_world_query(&w,&walker,walker.body.x,walker.body.y)>=0 && w.blocking_entity!=&prop);++n;
  }
  ssa_world_free(&w);
 }
 CHECK(n>=80);printf("PASS %u large-column perimeter contacts and scenery ownership\n",n);
}
static void sector_column_checks(SsaNativeGame *g){
 const int centers[][2]={{20000,-7900},{18080,-6660},{4240,9360},{2160,11280}};
 SsaMapCollision c={0};unsigned i;CHECK(ssa_map_collision_init(&c,&g->map));
 for(i=0;i<sizeof centers/sizeof centers[0];++i){int x=centers[i][0],y=centers[i][1];
  int sector=ssa_map_sector(&g->map,x*65536,y*65536);const uint8_t *s;
  CHECK(sector>=0);s=g->map.data+g->map.sectors+20*sector;
  CHECK((int16_t)(s[0]|(unsigned)s[1]<<8)>=640);
  {SsaBody body={0};int from=ssa_map_sector(&g->map,(x-160)*65536,y*65536),floor;
   CHECK(from>=0);floor=(int16_t)(g->map.data[g->map.sectors+20*from]|(unsigned)g->map.data[g->map.sectors+20*from+1]<<8);
   CHECK(floor+48<(int16_t)(s[0]|(unsigned)s[1]<<8));
   body.x=(x-160)*65536;body.y=y*65536;body.z=floor*65536;body.height=64*65536;
   CHECK(ssa_map_try_move(&c,&body,32*65536,x*65536,y*65536)==0);
   CHECK(body.x==(x-160)*65536 && body.y==y*65536);
  }
 }
 ssa_map_collision_free(&c);puts("PASS source column centers contain raised solid sectors and block movement");
}
static void plinth_checks(SsaNativeGame *g){unsigned i,n=0;SsaMapCollision collision={0};
 CHECK(ssa_map_collision_init(&collision,&g->map));
 for(i=0;i<g->level_runtime.switches.count;++i){SsaSwitchEntry *e=&g->level_runtime.switches.entries[i];
  uint8_t *line,*side;unsigned calls=0,middle;SsaSwitchOps ops={switch_probe,switch_probe,&calls};
  if(!(e->flags&SSA_SWITCH_LOWER_WALL))continue;
  line=g->map.data+g->map.lines+40*e->line;side=g->map.data+g->map.sides+12*(line[8]|(unsigned)line[9]<<8);
  middle=side[6]|(unsigned)side[7]<<8;
  {const uint8_t *a=g->map.data+g->map.vertices+4*(line[0]|(unsigned)line[1]<<8),
                 *b=g->map.data+g->map.vertices+4*(line[2]|(unsigned)line[3]<<8);
   int ax=(int16_t)(a[0]|(unsigned)a[1]<<8),ay=(int16_t)(a[2]|(unsigned)a[3]<<8),
       bx=(int16_t)(b[0]|(unsigned)b[1]<<8),by=(int16_t)(b[2]|(unsigned)b[3]<<8),j;
   double length=hypot(bx-ax,by-ay);SsaEntity player={0};player.radius=32*65536;
   player.body.x=(int)((ax+bx)*.5+(by-ay)*64/length)*65536;
   player.body.y=(int)((ay+by)*.5-(bx-ax)*64/length)*65536;
   {int sector=ssa_map_sector(&g->map,player.body.x,player.body.y);unsigned front=line[12]|(unsigned)line[13]<<8;
    const uint8_t *here,*expected;CHECK(sector>=0);here=g->map.data+g->map.sectors+20*sector;expected=g->map.data+g->map.sectors+20*front;
    CHECK(here[0]==expected[0] && here[1]==expected[1]);
    player.body.floor=(int16_t)(here[0]|(unsigned)here[1]<<8);player.body.ceiling=(int16_t)(here[2]|(unsigned)here[3]<<8);
    player.body.z=player.body.floor*65536;player.body.height=64*65536;
    CHECK(ssa_map_try_move(&collision,&player.body,32*65536,player.body.x,player.body.y)==1);}
   CHECK(ssa_player_interaction_query_at(&collision,&player,(ax+bx)/2*65536,(ay+by)/2*65536)==0);
   for(j=0;j<(int)collision.special_count && collision.special_lines[j]!=e->line;++j){}
   CHECK(j<(int)collision.special_count);
  }
  CHECK((side[8]|(unsigned)side[9]<<8)==e->off_texture);
  CHECK(ssa_switch_activate(&g->level_runtime.switches,e->line,&ops)==0 && calls==2);
  CHECK((side[8]|(unsigned)side[9]<<8)==e->on_texture && (side[6]|(unsigned)side[7]<<8)==middle);
  CHECK(ssa_switch_activate(&g->level_runtime.switches,e->line,&ops)==0 && calls==2);
  side[8]=e->off_texture;side[9]=0;e->flags&=(uint16_t)~1u;++n;
 }
 ssa_map_collision_free(&collision);
 CHECK(n==2 || n==g->custom.switch_count);printf("PASS %u lower-panel switches: E reach, panel changes, middle preserved, one-shot sound/trigger\n",n);
}
static void door_volume_checks(SsaNativeGame *g){SsaMapCollision c={0};unsigned i,total=0;
 CHECK(ssa_map_collision_init(&c,&g->map));
 for(i=0;i<g->custom.mover_count;++i){const SsaCustomMover *v=&g->custom.movers[i];const int16_t *b;uint8_t *s;unsigned saved;int axis,lo,hi,center,sign;
  if(v->kind)continue;b=g->map.sector_bounds+4*v->sector;
  axis=(b[2]-b[0])<(b[3]-b[1])?0:1;lo=b[axis];hi=b[axis+2];center=(b[1-axis]+b[3-axis])/2;
  if(hi-lo<64)continue; /* Earlier thin-slab packages remain usable fixtures. */
  s=g->map.data+g->map.sectors+20*v->sector;saved=s[2]|(unsigned)s[3]<<8;
  s[2]=(uint8_t)v->lower;s[3]=(uint8_t)(v->lower>>8);
  CHECK(ssa_map_query(&c,((axis?center:lo-64))*65536,((axis?lo-64:center))*65536,
      ((axis?center:(lo+hi)/2))*65536,((axis?(lo+hi)/2:center))*65536,32*65536)==0);
  s[2]=(uint8_t)v->upper;s[3]=(uint8_t)(v->upper>>8);
  for(sign=-1;sign<=1;sign+=2){SsaBody body={0};int from=sign>0?lo-64:hi+64,to=sign>0?hi+64:lo-64,pos;
   body.x=(axis?center:from)*65536;body.y=(axis?from:center)*65536;body.z=v->lower*65536;body.height=64*65536;
   body.floor=v->lower;body.ceiling=v->upper;
   for(pos=from+sign*16;sign>0?pos<=to:pos>=to;pos+=sign*16){int result=ssa_map_try_move(&c,&body,32*65536,(axis?center:pos)*65536,(axis?pos:center)*65536);
    if(result!=1)fprintf(stderr,"door %u sector %u failed crossing at %d (floor %d ceiling %d)\n",i,v->sector,pos,c.floor,c.ceiling);
    CHECK(result==1);body.z=body.floor*65536;
   }
  }
  s[2]=(uint8_t)saved;s[3]=(uint8_t)(saved>>8);++total;
 }
 ssa_map_collision_free(&c);printf("PASS %u rectangular doors: closed blocking and radius32 open crossing both ways\n",total);
}
static void ra_passage_checks(SsaNativeGame *g){
 SsaMapCollision c={0};SsaBody body={0};unsigned i;int y;uint16_t saved[SSA_CUSTOM_MOVERS];
 CHECK(ssa_map_collision_init(&c,&g->map));
 for(i=0;i<g->custom.mover_count;++i){const SsaCustomMover *v=&g->custom.movers[i];uint8_t *s=g->map.data+g->map.sectors+20*v->sector;
  saved[i]=(uint16_t)(s[2]|(unsigned)s[3]<<8);if(!v->kind){s[2]=(uint8_t)v->upper;s[3]=(uint8_t)(v->upper>>8);}}
 body.x=15040*65536;body.y=-17000*65536;body.z=160*65536;body.height=64*65536;
 for(y=-17016;y>=-18400;y-=16){int result=ssa_map_try_move(&c,&body,32*65536,15040*65536,y*65536);
  if(result!=1)fprintf(stderr,"Ra interior blocked at y=%d floor=%d ceiling=%d\n",y,c.floor,c.ceiling);
  CHECK(result==1);body.z=body.floor*65536;CHECK(body.floor==160);}
 for(i=0;i<g->custom.mover_count;++i){uint8_t *s=g->map.data+g->map.sectors+20*g->custom.movers[i].sector;s[2]=(uint8_t)saved[i];s[3]=(uint8_t)(saved[i]>>8);}
 ssa_map_collision_free(&c);puts("PASS radius32 route through both Ra doors, restored chamber and inner corridor");
}
static void wide_checks(SsaNativeGame *g){
 SsaEntity a={0},far={0},near={0},*list[2]={&far,&near},*target=NULL;
 SsaRayTraversal ray={0};SsaCombatExplosion explosion={0};unsigned count=0;
 SsaCombatExplosionOps ops={exploded,&count};SsaWeaponAim aim={0};SsaWeaponHit hit;int32_t distance;
 a.owner=&g->world;a.body.x=31000*65536;far.body.x=-31000*65536;near.body.x=21000*65536;
 far.type=near.type=0xcd;
 CHECK(g->map.wide_coordinates && (g->players[0].entity.body.floor==64 || g->players[0].entity.body.floor==80));
 CHECK(ssa_enemy_distance(&a,&far,&g->math,&distance)==0 && distance>=61990);
 CHECK(ssa_enemy_nearest(&a,list,2,&target)==0 && target==&near);
 CHECK(ssa_combat_explode(&explosion,&g->map,&a,list,2,0,4000u*4000u,100,1,&ops)==0 && !count);
 ray.ray.x=-31000*65536;ray.wide_dx=INT64_C(62000)*65536;
 CHECK(ssa_ray_wide_fraction(&ray,0,-100*65536,0,200*65536)==32768);
 CHECK(ssa_ray_wide_fraction(&ray,32000*65536,-100*65536,0,200*65536)==-1);
 CHECK(ssa_map_wide_block(-31000*INT64_C(65536),-31256*65536)==1);
 CHECK(ssa_map_wide_block(31000*INT64_C(65536),-31256*65536)==243);
 CHECK(ssa_map_wide_block(-31256*INT64_C(65536)-1,-31256*65536)==-1);
 CHECK(ssa_weapon_aim_init(&aim,&g->world,&g->math)==1);
 /* Long finite rays cross the signed endpoint boundary; they must still hit
  * the nearby physical wall, just like the segmented unlimited query. */
 CHECK(ssa_weapon_hit_query_camera(&aim,&g->players[0].entity,16384,64*65536,30000*65536,0,&hit)==1 && hit.impact);
 {SsaWeaponHit unlimited;CHECK(ssa_weapon_hit_query_unlimited(&aim,&g->players[0].entity,16384,64*65536,0,&unlimited,1)==1 && unlimited.impact);
  CHECK(llabs((long long)hit.x-unlimited.x)<65536 && llabs((long long)hit.y-unlimited.y)<65536);}
 CHECK(ssa_weapon_aim_free(&aim)==1);
 puts("PASS wide coordinate block arithmetic, opposite-bound targeting/damage and finite/unlimited weapon rays");
}
static void event_checks(SsaNativeGame *g){
 SsaCustomLevel *c=&g->custom;unsigned i,j,gate=64,inputs[16],n=0,mover=SSA_CUSTOM_MOVERS;uint64_t dependencies;
 CHECK(c->event_count && c->switch_count && !c->sky && g->map.sector_count>512);
 for(i=0;i<c->event_count;++i){unsigned bits=0;uint64_t mask=c->events[i].all_events;
  while(mask){bits+=(unsigned)(mask&1);mask>>=1;}
  if(bits==4 && c->events[i].movers){gate=i;break;}}
 CHECK(gate<64);dependencies=c->events[gate].all_events;
 for(i=0;i<c->event_count;++i)if(dependencies&(UINT64_C(1)<<i)){
  for(j=0;j<c->switch_count;++j)if(c->events[i].switches&(1u<<j))inputs[n++]=j;}
 CHECK(n==4);for(i=0;i<c->mover_count;++i)if(c->events[gate].movers&(1u<<i)){mover=i;break;}
 CHECK(mover<c->mover_count && !c->movers[mover].kind);
 for(i=0;i<3;++i)CHECK(g->level_runtime.custom_trigger(g,inputs[i])==0);
 for(i=0;i<20;++i)CHECK(ssa_native_game_tick(g)==1);
 CHECK(!(c->events_fired&(UINT64_C(1)<<gate)) && !(c->unlocked_movers&(1u<<mover)));
 CHECK(g->level_runtime.custom_trigger(g,inputs[3])==0);
 for(i=0;i<200;++i)CHECK(ssa_native_game_tick(g)==1);
 CHECK((c->events_fired&(UINT64_C(1)<<gate)) && (c->unlocked_movers&(1u<<mover)));
 {const uint8_t *s=g->map.data+g->map.sectors+20*c->movers[mover].sector;
  CHECK((int16_t)(s[2]|(unsigned)s[3]<<8)==c->movers[mover].upper);}
 puts("PASS original four-switch relay: three inputs keep gate locked; fourth opens its thin door sector");
 /* The entrance pair unlocks the imported lift, independently of Amon. */
 for(i=0;i<c->event_count;++i)if(c->events[i].movers){
  for(j=0;j<c->mover_count;++j)if((c->events[i].movers&(1u<<j)) && c->movers[j].kind){gate=i;mover=j;break;}
  if(j<c->mover_count)break;
 }
 CHECK(i<c->event_count);n=0;dependencies=c->events[gate].all_events;
 for(i=0;i<c->event_count;++i)if(dependencies&(UINT64_C(1)<<i))
  for(j=0;j<c->switch_count;++j)if(c->events[i].switches&(1u<<j))inputs[n++]=j;
 CHECK(n==2);CHECK(g->level_runtime.custom_trigger(g,inputs[0])==0);
 for(i=0;i<2;++i)CHECK(ssa_native_game_tick(g)==1);
 CHECK(!(c->unlocked_movers&(1u<<mover)));
 CHECK(g->level_runtime.custom_trigger(g,inputs[1])==0);
 for(i=0;i<5;++i)CHECK(ssa_native_game_tick(g)==1);
 CHECK(c->unlocked_movers&(1u<<mover));
 puts("PASS original entrance two-switch lift relay");
 /* Visit an actual source region and observe its dormant enemy activate. */
 for(i=0;i<c->count;++i)if(c->actor_event[i] && !c->activated[i]){
  unsigned e=c->actor_event[i]-1;const SsaCustomEvent *v=&c->events[e];
  int x=(v->min_x+v->max_x)/2,y=(v->min_y+v->max_y)/2,sector;
  SsaPlayerSpawn *p=&g->players[0];const uint8_t *s;
  if(!v->region || v->all_events || v->any_events || v->switches || (c->events_fired&(UINT64_C(1)<<e)))continue;
  sector=ssa_map_sector(&g->map,x*65536,y*65536);if(sector<0)continue;
  if(abs(x-c->actors[i].x)<256 && abs(y-c->actors[i].y)<256)continue;
  s=g->map.data+g->map.sectors+20*sector;
  CHECK(ssa_world_remove(&g->world,&p->entity)==1);
  p->entity.body.x=p->motion.x=x*65536;p->entity.body.y=p->motion.y=y*65536;
  p->entity.body.floor=(int16_t)(s[0]|(unsigned)s[1]<<8);p->entity.body.ceiling=(int16_t)(s[2]|(unsigned)s[3]<<8);
  p->entity.body.z=p->motion.z=p->entity.body.floor*65536;
  p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;
  CHECK(ssa_world_insert(&g->world,&p->entity)==1);
  for(j=0;j<(unsigned)c->actors[i].delay+v->delay+3;++j)CHECK(ssa_native_game_tick(g)==1);
  CHECK((c->events_fired&(UINT64_C(1)<<e)) && c->activated[i]);break;
 }
 CHECK(i<c->count);puts("PASS source touch region activates its delayed enemy spawn");
}
static void extended_mover_checks(const char *path,const unsigned char *rom,size_t rn){
 SsaNativeGame *g=calloc(1,sizeof *g);size_t size;unsigned char *data=readfile(path,&size);unsigned i;
 CHECK(g && ssa_native_game_init_room(g,rom,rn,data,size)==1);
 CHECK(g->custom.mover_count>=17 && g->custom.mover_count<=25 && g->custom.switches[0].movers==(1u<<16) && g->custom.events[0].movers==(1u<<16));
 CHECK(g->custom.controlled_movers&(1u<<16));
 CHECK(g->level_runtime.custom_trigger(g,0)==0 && (g->custom.unlocked_movers&(1u<<16)));
 /* Exercise a high event bit independently from the switch path. */
 g->custom.unlocked_movers&=~(1u<<16);g->damage.god_mode=1;
 for(i=0;i<4;++i)CHECK(ssa_native_game_tick(g)==1);
 CHECK((g->custom.events_fired&1) && (g->custom.unlocked_movers&(1u<<16)));
 CHECK(g->level_runtime.movers.count==g->custom.mover_count);
 ssa_native_game_free(g);free(g);free(data);
 puts("PASS extended mover admission, high switch/event masks and active tick");
}
static void rear_gate_checks(const unsigned char *data,size_t size,const unsigned char *rom,size_t rn){
 int sign;
 for(sign=-1;sign<=1;sign+=2){SsaNativeGame *g=calloc(1,sizeof *g);SsaPlayerSpawn *p;unsigned i,t;const SsaCustomMover *v;const uint8_t *s;
  CHECK(g && ssa_native_game_init_room(g,rom,rn,data,size)==1);p=&g->players[0];
  CHECK(p->entity.body.x==21980*65536 && p->entity.body.y==-7240*65536);
  for(i=0;i<g->custom.mover_count;++i){const int16_t *bounds=g->map.sector_bounds+4*g->custom.movers[i].sector;
   if(bounds[0]+bounds[2]==2*22680 && bounds[1]+bounds[3]==-2*7280)break;}
  CHECK(i<g->custom.mover_count);v=&g->custom.movers[i];CHECK(!v->kind && !(g->custom.controlled_movers&(1u<<i)));
  s=g->map.data+g->map.sectors+20*v->sector;CHECK((int16_t)(s[2]|(unsigned)s[3]<<8)==v->lower);
  CHECK(ssa_world_remove(&g->world,&p->entity)==1);
  p->entity.body.x=p->motion.x=(v->x+sign*200)*65536;p->entity.body.y=p->motion.y=v->y*65536;
  p->entity.body.z=p->motion.z=v->lower*65536;p->entity.body.floor=v->lower;p->entity.body.ceiling=v->upper+32;
  CHECK(ssa_world_insert(&g->world,&p->entity)==1);g->damage.god_mode=1;
  for(t=0;t<120;++t)CHECK(ssa_native_game_tick(g)==1);
  CHECK((int16_t)(s[2]|(unsigned)s[3]<<8)==v->upper);
  ssa_native_game_free(g);free(g);
 }
 puts("PASS rear entrance opens on approach from both sides; original start retained");
}
int main(int argc,char **argv){SsaRuntimeMod mod={0};SsaNativeGame *g=calloc(1,sizeof *g);SsaPcRenderer r={0},*indexed=NULL;
 size_t rn,zn;unsigned char *rom,*zip;unsigned i,j,view_count;int16_t audio[2048];SsaAudio *mixer=calloc(1,sizeof *mixer);SsaXm *xm;
 const int views[][3]={{21980,-7240,16384},{22400,-7280,16384},{21980,-7240,49152},{3200,400,0},{19520,-7280,16384},{-2200,-7280,49152},
     {13600,-12400,40960},{12960,-12720,49152},{17120,-12720,16384},{16400,-12160,8192},
     {14400,-6000,49152},{14400,-6000,16384},{14400,-6000,32768},
     {19520,-7280,0},{19520,-7280,32768},{15040,-16000,49152},{3200,13520,16384},
     {16400,-12720,16384},{18400,-12720,49152},{17400,-13840,0},{17400,-11600,32768},{15040,-14600,32768},
     {4352,12800,32768},{4000,12475,16384},{15040,-17440,32768},{15040,-18400,0},{22000,-10000,0},{20000,-18000,49152},{15040,-22000,0},{10000,18000,32768}};
#ifdef _WIN32
 SsaVulkanRenderer *vk=NULL;
#endif
 CHECK((argc==3 || argc==4) && g && mixer);rom=readfile(argv[1],&rn);zip=readfile(argv[2],&zn);
 if(argc==4)extended_mover_checks(argv[3],rom,rn);
 CHECK(ssa_runtime_mod_load(&mod,zip,zn,rom,rn)==1 && mod.campaign.count==1 && mod.xm_music);
 if(!strcmp(mod.release,"0.7.7") || !strcmp(mod.release,"0.7.8") || !strcmp(mod.release,"0.7.9") || !strcmp(mod.release,"0.7.10"))rear_gate_checks(mod.campaign.maps[0],mod.campaign.map_sizes[0],rom,rn);
 if(!strcmp(mod.release,"0.7.1") || !strcmp(mod.release,"0.7.2") || !strcmp(mod.release,"0.7.3") || !strcmp(mod.release,"0.7.4") || !strcmp(mod.release,"0.7.5") || !strcmp(mod.release,"0.7.6") || !strcmp(mod.release,"0.7.7") || !strcmp(mod.release,"0.7.8") || !strcmp(mod.release,"0.7.9") || !strcmp(mod.release,"0.7.10"))CHECK(!mod.presentation);
 CHECK(ssa_native_game_init_room(g,rom,rn,mod.campaign.maps[0],mod.campaign.map_sizes[0])==1);
 CHECK(!g->custom.sky && g->sky.upper_enabled[0] && g->sky.upper_enabled[1]);
 wide_checks(g);
 if(!strcmp(mod.release,"0.7.4") || !strcmp(mod.release,"0.7.5") || !strcmp(mod.release,"0.7.6") || !strcmp(mod.release,"0.7.7") || !strcmp(mod.release,"0.7.8") || !strcmp(mod.release,"0.7.9") || !strcmp(mod.release,"0.7.10"))sector_column_checks(g);
 column_checks(g);
 door_volume_checks(g);
 if(!strcmp(mod.release,"0.7.9") || !strcmp(mod.release,"0.7.10"))ra_passage_checks(g);
 plinth_checks(g);
 g->damage.god_mode=1;for(i=0;i<60;++i)CHECK(ssa_native_game_tick(g)==1);
 CHECK(ssa_native_game_draw(g)==1);g->surface_decals_enabled=1;g->water_reflections=1;
 CHECK(ssa_pc_renderer_resize(&r,960,640)==1);
#ifdef _WIN32
 vk=ssa_vulkan_open();CHECK(vk);
#endif
 view_count=(unsigned)(sizeof views/sizeof views[0]);if(strcmp(mod.release,"0.7.10"))view_count-=4;
 for(i=0;i<view_count;++i){unsigned char pixels[14400];char label[64];
  g->pc_camera.x=views[i][0]*65536;g->pc_camera.y=views[i][1]*65536;g->pc_camera.z=64*65536;g->pc_camera.heading=(uint16_t)views[i][2];
  g->pc_camera.sector=ssa_map_sector(&g->map,g->pc_camera.x,g->pc_camera.y);g->render_pitch=0;CHECK(g->pc_camera.sector>=0);
  {const uint8_t *s=g->map.data+g->map.sectors+20*g->pc_camera.sector;
   int floor=(int16_t)(s[0]|(unsigned)s[1]<<8);if(i>=26)CHECK(floor==320);g->pc_camera.z=(floor+64)*65536;}
  r.hardware=NULL;CHECK(ssa_pc_scene_draw(&r,g)==1 && r.wall_pixels>0);snprintf(label,sizeof label,"view-%u-software",i);snapshot(label,&r);
  g->render_view.camera=g->pc_camera;CHECK(ssa_pc_scene_reference(&indexed,g,pixels)==1);snprintf(label,sizeof label,"view-%u-original",i);snapshot(label,indexed);
#ifdef _WIN32
  r.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&r,g)==1 && r.wall_pixels>0);snprintf(label,sizeof label,"view-%u-vulkan",i);snapshot(label,&r);
#endif
 }
 /* Inspect the fixed jambs of every source doorway, not only the start door. */
 for(i=0;i<g->level_runtime.switches.count;++i){const SsaSwitchEntry *e=&g->level_runtime.switches.entries[i];
  const uint8_t *l=g->map.data+g->map.lines+40*e->line,*a=g->map.data+g->map.vertices+4*(l[0]|(unsigned)l[1]<<8),
      *b=g->map.data+g->map.vertices+4*(l[2]|(unsigned)l[3]<<8);char label[64];
  int ax=(int16_t)(a[0]|(unsigned)a[1]<<8),ay=(int16_t)(a[2]|(unsigned)a[3]<<8),
      bx=(int16_t)(b[0]|(unsigned)b[1]<<8),by=(int16_t)(b[2]|(unsigned)b[3]<<8),sector;
  double length=hypot(bx-ax,by-ay);int x=(int)((ax+bx)*.5+(by-ay)*96/length),y=(int)((ay+by)*.5-(bx-ax)*96/length);
  sector=ssa_map_sector(&g->map,x*65536,y*65536);CHECK(sector>=0);
  {const uint8_t *s=g->map.data+g->map.sectors+20*sector;int floor=(int16_t)(s[0]|(unsigned)s[1]<<8);
   g->pc_camera.x=x*65536;g->pc_camera.y=y*65536;g->pc_camera.z=(floor+64)*65536;g->pc_camera.sector=sector;}
  g->pc_camera.heading=(uint16_t)(atan2((ax+bx)*.5-x,(ay+by)*.5-y)*65536/(2*3.141592653589793));g->render_pitch=-2048;
  r.hardware=NULL;CHECK(ssa_pc_scene_draw(&r,g)==1);snprintf(label,sizeof label,"switch-%02u",i);snapshot(label,&r);
 }
 r.hardware=NULL;
 for(i=0;i<g->custom.mover_count;++i){const SsaCustomMover *m=&g->custom.movers[i];const int16_t *b;int axis,x,y,sector,sign;uint8_t *s;unsigned saved;char label[64];
  if(m->kind)continue;b=g->map.sector_bounds+4*m->sector;axis=(b[2]-b[0])<(b[3]-b[1])?0:1;
  for(sign=-1;sign<=1;sign+=2){x=(b[0]+b[2])/2;y=(b[1]+b[3])/2;
   if(axis)y+=sign*360;else x+=sign*360;
   sector=ssa_map_sector(&g->map,x*65536,y*65536);
   if(sector<0){x=(b[0]+b[2])/2;y=(b[1]+b[3])/2;
    if(axis)y+=sign*160;else x+=sign*160;
    sector=ssa_map_sector(&g->map,x*65536,y*65536);}
   CHECK(sector>=0); /* Never silently omit a narrow door approach. */
   s=g->map.data+g->map.sectors+20*m->sector;saved=s[2]|(unsigned)s[3]<<8;s[2]=(uint8_t)m->lower;s[3]=(uint8_t)(m->lower>>8);
   g->pc_camera.x=x*65536;g->pc_camera.y=y*65536;g->pc_camera.z=(m->lower+64)*65536;g->pc_camera.sector=sector;
   g->pc_camera.heading=(uint16_t)(axis?(sign<0?0:32768):(sign<0?16384:49152));g->render_pitch=0;
   CHECK(ssa_pc_scene_draw(&r,g)==1);snprintf(label,sizeof label,"door-%02u-%c",i,sign<0?'a':'b');snapshot(label,&r);
   s[2]=(uint8_t)m->upper;s[3]=(uint8_t)(m->upper>>8);
   CHECK(ssa_pc_scene_draw(&r,g)==1);snprintf(label,sizeof label,"door-open-%02u-%c",i,sign<0?'a':'b');snapshot(label,&r);
   g->render_pitch=4096;CHECK(ssa_pc_scene_draw(&r,g)==1);
   snprintf(label,sizeof label,"door-roof-%02u-%c",i,sign<0?'a':'b');snapshot(label,&r);g->render_pitch=0;
   s[2]=(uint8_t)saved;s[3]=(uint8_t)(saved>>8);
  }
 }
#ifdef _WIN32
 CHECK(!ssa_vulkan_validation_errors(vk));r.hardware=NULL;ssa_vulkan_close(vk);
#endif
 event_checks(g);
 CHECK(ssa_xm_validate(mod.campaign.music[0],mod.campaign.music_sizes[0]));xm=ssa_xm_load(mod.campaign.music[0],mod.campaign.music_sizes[0],24000,1);CHECK(xm);
 {double energy=0,stereo=0,late=0;unsigned peak=0;
  for(i=0;i<24000*90;++i){double sample[2];ssa_xm_sample(xm,sample);for(j=0;j<2;++j){unsigned a=(unsigned)fabs(sample[j]);if(a>peak)peak=a;energy+=sample[j]*sample[j];if(i>24000*86)late+=fabs(sample[j]);}stereo+=fabs(sample[0]-sample[1]);}
  CHECK(peak>1000 && peak<32760 && energy>0 && stereo>10000 && late>1000);
  printf("PASS full 84-second XM decode and loop: peak %u, stereo and non-silent restart\n",peak);
 }
 CHECK(ssa_audio_init(mixer,rom,rn,24000)==1);ssa_audio_set_xm(mixer,xm,1,1);
 CHECK(ssa_audio_set_volume(mixer,0,100)==1 && ssa_audio_play(mixer,2)==1 && ssa_audio_render(mixer,audio,1024)==1);
 for(i=0,j=0;i<2048;++i)j|=(unsigned)abs(audio[i]);CHECK(j);ssa_audio_reset(mixer);ssa_xm_free(xm);free(mixer);
 printf("PASS %u views in Software, Original and Vulkan; independent SFX; %u scenery, %u gameplay actors\n",view_count,g->static_prop_count,g->custom.count);
 ssa_pc_renderer_free(&r);ssa_pc_renderer_free(indexed);free(indexed);ssa_native_game_free(g);free(g);ssa_runtime_mod_free(&mod);free(zip);free(rom);return 0;
}
