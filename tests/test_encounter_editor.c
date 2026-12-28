#include "ssa/native_game.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"encounter editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void place(SsaNativeGame *g,int x){SsaPlayerSpawn *p=&g->players[0];CHECK(ssa_world_remove(&g->world,&p->entity));
    p->entity.body.x=p->motion.x=x*65536;p->entity.body.y=p->motion.y=128*65536;p->entity.body.z=p->motion.z=0;
    p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;CHECK(ssa_world_insert(&g->world,&p->entity));}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom,*zip;SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    CHECK(argc==3 && g);rom=readfile(argv[1],&rn);zip=readfile(argv[2],&n);CHECK(ssa_native_game_init_room(g,rom,rn,zip,n)==1);free(zip);
    SsaCustomLevel *c=&g->custom;CHECK(c->event_count==2 && c->count==3 && c->ticks==0);
    CHECK(c->events[0].region && c->events[0].delay==5 && c->events[1].all_events==1 && c->events[1].delay==7);
    CHECK(c->actors[0].type==6 && !c->actors[0].reserved && c->actors[0].delay==30 && c->actor_event[0]==2);
    CHECK(c->actors[1].type==5 && c->actors[1].sector==0 && c->actors[1].delay==20 && c->actor_event[1]==2);
    place(g,192);for(unsigned i=0;i<8;++i){CHECK(ssa_native_game_tick(g)==1);CHECK(!c->events_fired && !c->activated[0] && !c->activated[1]);}
    CHECK(c->activated[2]);place(g,128);
    for(unsigned step=1;step<=55;++step){g->players[0].inventory.health=200;CHECK(ssa_native_game_tick(g)==1 && c->ticks==8+step);
        CHECK(c->events_fired==(step>=13?3:step>=6?1:0));CHECK(c->activated[1]==(step>=33));CHECK(c->activated[0]==(step>=43));
        if(step==3){unsigned ticks=c->ticks;g->frame_game.flags|=1;for(unsigned pause=0;pause<12;++pause)CHECK(ssa_native_game_tick(g)==1);CHECK(c->ticks==ticks && !c->events_fired);g->frame_game.flags&=~1u;}
    }
    CHECK(c->event_armed[0]==9 && c->event_armed[1]==14 && c->armed_at[0]==21 && c->armed_at[1]==21);
    place(g,192);CHECK(ssa_native_game_tick(g)==1);place(g,128);CHECK(ssa_native_game_tick(g)==1);
    CHECK(c->events_fired==3 && c->event_armed[0]==9 && c->event_armed[1]==14);
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1 && ssa_native_game_draw(g)==1 && ssa_pc_renderer_draw(&renderer,g)==1);
    CHECK(g->world.entity_count==g->spawn.pool.active_count+g->spawn.scenery_count);
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);free(g);free(rom);
    puts("PASS: edited region containment, all-event dependency delays, group and legacy actor activation delays, pause freeze, one-shot reentry, preserved actor type/health and Original/Software draw");return 0;
}
