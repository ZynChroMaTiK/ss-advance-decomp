#include "ssa/native_game.h"
#include "ssa/pc_renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"control editor line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static int word(const uint8_t *p){return (int16_t)(p[0]|p[1]<<8);}
static void place(SsaNativeGame *g,int x,int y,unsigned heading){SsaPlayerSpawn *p=&g->players[0];CHECK(ssa_world_remove(&g->world,&p->entity));
    p->entity.body.x=p->motion.x=x*65536;p->entity.body.y=p->motion.y=y*65536;p->entity.body.z=p->motion.z=0;
    p->motion.velocity_z=p->motion.movement.velocity_x=p->motion.movement.velocity_y=0;p->motion.movement.heading=(uint16_t)heading;p->motion.facing=(uint8_t)(heading>>8);
    CHECK(ssa_world_insert(&g->world,&p->entity));}
int main(int argc,char **argv){size_t rn,n;uint8_t *rom,*zip;SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};unsigned lift;
    CHECK(argc==4 && g);lift=!strcmp(argv[3],"lift");rom=readfile(argv[1],&rn);zip=readfile(argv[2],&n);CHECK(ssa_native_game_init_room(g,rom,rn,zip,n)==1);free(zip);
    CHECK(g->custom.mover_count==1 && g->custom.switch_count==1 && g->custom.teleport_count==1);
    SsaCustomMover *m=&g->custom.movers[0];CHECK(m->sector==1 && m->kind==lift && m->speed==4 && m->wait==90 && m->radius==256 && m->upper==(lift?128:224));
    CHECK(g->custom.switches[0].line==1 && g->custom.switches[0].movers==1 && g->custom.teleports[0].sector==2 && g->custom.teleports[0].x==160 && g->custom.teleports[0].y==128);
    const uint8_t *sector=g->map.data+g->map.sectors+20;CHECK(word(sector+(lift?0:2))==0);
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    place(g,128,208,0);CHECK(ssa_native_game_tick(g)==1 && g->hud_use_available);
    CHECK(ssa_pc_input_runtime_key(&g->input_runtime,'E',1,0)==1 && ssa_pc_input_runtime_key(&g->input_runtime,'E',0,0)==1);
    CHECK(ssa_native_game_tick(g)==1 && g->custom.switches_on==1 && g->custom.unlocked_movers==1);
    /* Lifts retain their authored initial wait after being unlocked, unlike
     * switch-opened doors. Observe the endpoint instead of assuming 80 ticks. */
    unsigned frames=0;while(frames<m->wait+300u && word(sector+(lift?0:2))!=m->upper){CHECK(ssa_native_game_tick(g)==1);++frames;}
    CHECK(word(sector+(lift?0:2))==m->upper && frames>0);if(lift)CHECK(frames>=m->wait);
    CHECK(ssa_pc_renderer_resize(&renderer,480,320)==1 && ssa_native_game_draw(g)==1 && ssa_pc_renderer_draw(&renderer,g)==1);
    place(g,640,128,0);CHECK(ssa_native_game_tick(g)==1 && g->custom.teleport_cooldown==30);
    CHECK(g->players[0].entity.body.x==160*65536 && g->players[0].entity.body.y==128*65536 && g->players[0].entity.sector==0);
    CHECK(g->players[0].motion.movement.heading==g->custom.teleports[0].heading);
    CHECK(ssa_native_game_tick(g)==1 && g->custom.teleport_cooldown==29);
    CHECK(ssa_native_game_draw(g)==1 && ssa_pc_renderer_draw(&renderer,g)==1);
    ssa_pc_renderer_free(&renderer);ssa_native_game_free(g);free(g);free(rom);
    printf("PASS: edited %s limits/speed/wait/radius, native E switch activation, mover endpoint, teleport position/heading/cooldown, Original/Software draw\n",lift?"lift":"door");return 0;
}
