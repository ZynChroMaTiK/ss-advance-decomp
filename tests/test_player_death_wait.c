#include "ssa/player_lifecycle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"death wait line%d\n",__LINE__);exit(1);}}while(0)
typedef struct Fixture {SsaPlayerSpawn player;SsaPlayerFrame frame;SsaCamera camera;SsaWeaponControl weapon;
    SsaRespawnWeaponView view;SsaPlayerLifecycle life;SsaPlayerLifecycleGame game;SsaPlayerLifecycleOps ops;unsigned events,spawns;} Fixture;
static int event(void *v,SsaPlayerLifecycle *l,SsaPlayerLifecycleGame *g,enum SsaPlayerLifecycleEvent e,int32_t a,int32_t b,int32_t c,int32_t d){
    Fixture *f=v;(void)e;(void)a;(void)b;(void)c;(void)d;CHECK(l->updating && ssa_player_death_wait(l,g,&f->ops)==-1);++f->events;return 0;}
static int spawn(void *v,SsaPlayerLifecycle *l,SsaPlayerLifecycleGame *g,SsaSpawnMarker *m){Fixture *f=v;(void)l;(void)g;*m=(SsaSpawnMarker){128,256,0,64};++f->spawns;return 0;}
static void init(Fixture *f,unsigned count,unsigned slot,int eye){memset(f,0,sizeof(*f));
    f->player.entity.player_index=(uint8_t)slot;f->player.motion.movement.flags=4;f->player.vertical.eye_offset=eye*65536;
    f->frame.entity=&f->player.entity;f->frame.movement=&f->player.motion.movement;
    f->life=(SsaPlayerLifecycle){&f->player,&f->frame,&f->camera,&f->weapon,&f->view,0,0};
    f->game.ticks=1;f->game.player_count=(uint8_t)count;f->game.local_player=(uint8_t)slot;
    f->ops=(SsaPlayerLifecycleOps){event,spawn,f};}
int main(void){unsigned cases=0,comparisons=0,held=0;unsigned counts[]={2,4,16};
    for(unsigned k=0;k<3;++k)for(unsigned i=0;i<counts[k];++i)for(unsigned eye=0;eye<2;++eye){Fixture original,waiting;init(&original,counts[k],i,eye?96:4);init(&waiting,counts[k],i,eye?96:4);
        for(unsigned tick=0;tick<300;++tick){CHECK(ssa_player_death_step(&original.life,&original.game,&original.ops)==0 && ssa_player_death_wait(&waiting.life,&waiting.game,&waiting.ops)==0);
            CHECK(!memcmp(&original.player,&waiting.player,sizeof original.player) && !memcmp(&original.camera,&waiting.camera,sizeof original.camera) &&
                  !memcmp(&original.weapon,&waiting.weapon,sizeof original.weapon) && original.life.death_ticks==waiting.life.death_ticks && original.events==waiting.events);++comparisons;}
        CHECK(ssa_player_death_step(&original.life,&original.game,&original.ops)==0 && original.player.inventory.health==100 && original.spawns==1);
        for(unsigned tick=0;tick<66000;++tick){CHECK(ssa_player_death_wait(&waiting.life,&waiting.game,&waiting.ops)==0 && waiting.life.death_ticks==301 && !waiting.player.inventory.health && !waiting.spawns);++held;}
        ++cases;
    }
    printf("PASS death wait: %u cases, %u original comparisons, %u held ticks\n",cases,comparisons,held);return 0;}
