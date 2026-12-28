#include "ssa/coop_session.h"
#include "ssa/pc_scene.h"
#ifdef _WIN32
#include "vulkan_renderer.h"
#include <wchar.h>
typedef wchar_t PathChar;
#define main wmain
#define open_input(path) _wfopen(path,L"rb")
#else
typedef char PathChar;
#define open_input(path) fopen(path,"rb")
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop retry line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.timer);}
#undef H
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y,unsigned heading){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;p->motion.velocity_z=0;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
    p->motion.movement.heading=(uint16_t)heading;p->motion.facing=(uint8_t)(heading>>8);
}
typedef struct Budget {SsaCoopSession **handle;SsaNativeGame *old;uint32_t hash;unsigned calls,stop;} Budget;
static int proceed(void *v){Budget *b=v;++b->calls;
    if(b->handle && *b->handle){SsaCoopSessionInfo info;SsaCoopMoveCommand cmd[16]={0};
        CHECK(ssa_coop_session_info(*b->handle,&info)==1 && info.status==SSA_COOP_SESSION_FATAL);
        CHECK(!ssa_coop_session_game(*b->handle) && state(b->old)==b->hash);
        CHECK(ssa_coop_session_step(*b->handle,info.generation,info.tick,cmd,info.players)==-1);
        CHECK(ssa_coop_session_retry(*b->handle,info.generation,info.tick,NULL)==-1);
        CHECK(ssa_coop_session_close(b->handle)==-1);
    }
    return b->calls<b->stop;
}
static unsigned fatal(SsaCoopSession *s,unsigned map,int offset){SsaCoopSessionInfo info;SsaCoopMoveCommand cmd[16]={0};
    CHECK(ssa_coop_session_info(s,&info)==1);SsaNativeGame *g=ssa_coop_session_game(s);
    for(unsigned i=0;i<info.players;++i)cmd[i].controls_enabled=1;
    if(!map)place(g,info.players-1,offset+1280,offset+256,0);
    else place(g,info.players-1,offset+960,offset+512,0);
    unsigned steps=0;
    for(unsigned tick=0;tick<300;++tick){
        if(map && tick==60){CHECK(word(g->map.data+g->map.sectors+22)==224);
            CHECK(ssa_sector_movers_command(&g->level_runtime.movers,0,SSA_SECTOR_MOVER_CLOSE,NULL)==1);
            place(g,info.players-1,offset+1280,offset+256,0);}
        int result=ssa_coop_session_step(s,info.generation,tick,cmd,info.players);++steps;
        CHECK(result==1 || result==SSA_COOP_TRAVERSE_FATAL);
        if(result==SSA_COOP_TRAVERSE_FATAL){CHECK(ssa_coop_session_info(s,&info)==1 && info.status==SSA_COOP_SESSION_FATAL);
            CHECK(info.tick==tick+1 && g->players[0].inventory.health>0 && !g->players[info.players-1].inventory.health);
            uint32_t before=state(g);CHECK(ssa_coop_session_step(s,info.generation,info.tick,cmd,info.players)==-1 && state(g)==before);return steps;}
    }CHECK(0);return 0;
}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0,cancellations=0,retries=0,open_cancels=0,failed_builds=0;
    CHECK(argc==5);uint8_t *rom=readfile(argv[1],&rn),*borrowed=malloc(rn);CHECK(rn==0x800000 && borrowed);memcpy(borrowed,rom,rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaPcRenderer renderer={0};CHECK(c && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        SsaCoopSession *s=NULL;
        CHECK(ssa_coop_session_open(&s,data,n,2,0,borrowed,rn,NULL)==-1 && !s);
        CHECK(ssa_coop_session_open(&s,data,n,0,c->player_count,borrowed,rn,NULL)==-1 && !s);
        CHECK(ssa_coop_session_open(&s,data,n,0,0,borrowed,rn-1,NULL)==-1 && !s);
        CHECK(ssa_coop_session_open(&s,data,n-1,0,0,borrowed,rn,NULL)==-1 && !s);
        if(file==2){
            for(unsigned stop=1;stop<32;++stop){Budget budget={&s,NULL,0,0,stop};SsaLoadControl control={proceed,&budget};
                int result=ssa_coop_session_open(&s,data,n,0,0,borrowed,rn,&control);
                if(result==1){CHECK(ssa_coop_session_close(&s)==1);break;}
                CHECK(!s);++open_cancels;
            }CHECK(open_cancels>2 && open_cancels<31);
        }
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            uint8_t *input=malloc(n);CHECK(input);memcpy(input,data,n);
            CHECK(ssa_coop_session_open(&s,input,n,map,observer,borrowed,rn,NULL)==1);
            memset(input,0,n);free(input); /* Session owns its admitted source. */
            SsaNativeGame *g=ssa_coop_session_game(s);uint32_t initial=state(g);SsaCoopSessionInfo first,info;
            CHECK(ssa_coop_session_info(s,&first)==1 && first.generation==1 && !first.tick && first.status==SSA_COOP_SESSION_ACTIVE);
            CHECK(first.map==map && first.observer==observer && first.players==c->player_count && !memcmp(first.identity,c->identity,32));
            CHECK(ssa_coop_session_open(&s,data,n,map,observer,borrowed,rn,NULL)==-1 && ssa_coop_session_game(s)==g);
            CHECK(ssa_coop_session_retry(s,1,0,NULL)==-1 && state(g)==initial);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            cmd[c->player_count-1].keys=1;CHECK(ssa_coop_session_step(s,1,0,cmd,c->player_count)==-1 && state(g)==initial);cmd[c->player_count-1].keys=0;
            CHECK(ssa_coop_session_step(s,0,0,cmd,c->player_count)==-1 && ssa_coop_session_step(s,1,1,cmd,c->player_count)==-1 && state(g)==initial);
            g->frame_game.flags|=1;uint32_t paused=state(g);CHECK(ssa_coop_session_step(s,1,0,cmd,c->player_count)==0 && state(g)==paused);g->frame_game.flags&=~1u;
            steps+=fatal(s,map,offset);CHECK(ssa_coop_session_info(s,&info)==1);uint32_t dead=state(g);
            CHECK(ssa_coop_session_retry(s,0,info.tick,NULL)==-1 && ssa_coop_session_retry(s,1,info.tick-1,NULL)==-1 && state(g)==dead);
            for(unsigned stop=1;stop<=2;++stop){Budget budget={&s,g,dead,0,stop};SsaLoadControl control={proceed,&budget};
                CHECK(ssa_coop_session_retry(s,1,info.tick,&control)==-1 && budget.calls==stop);
                CHECK(ssa_coop_session_game(s)==g && state(g)==dead);SsaCoopSessionInfo after;
                CHECK(ssa_coop_session_info(s,&after)==1 && !memcmp(&info,&after,sizeof info));++cancellations;
            }
            if(!observer){ /* Fault-inject only into our test-owned ROM copy, restore before drawing. */
                memset(borrowed,0,rn);CHECK(ssa_coop_session_retry(s,1,info.tick,NULL)==-1);memcpy(borrowed,rom,rn);
                CHECK(ssa_coop_session_game(s)==g && state(g)==dead);++failed_builds;
            }
            CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1 && state(g)==dead);
            Budget budget={&s,g,dead,0,3};SsaLoadControl control={proceed,&budget};
            uintptr_t old_address=(uintptr_t)g;
            CHECK(ssa_coop_session_retry(s,1,info.tick,&control)==1 && budget.calls==2);++retries;
            g=ssa_coop_session_game(s);CHECK((uintptr_t)g!=old_address && state(g)==initial);
            CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==2 && !info.tick && info.status==SSA_COOP_SESSION_ACTIVE);
            CHECK(info.map==map && info.observer==observer && info.players==c->player_count && !memcmp(info.identity,first.identity,32));
            CHECK(ssa_coop_session_step(s,1,0,cmd,c->player_count)==-1 && state(g)==initial); /* Old tick0 cannot replay. */
            CHECK(ssa_native_game_tick(g)==-1);SsaNativeCarry carry={0};CHECK(ssa_native_game_carry_capture(&carry,g)==-1);
            CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(state(g)==initial);
            steps+=fatal(s,map,offset);CHECK(ssa_coop_session_info(s,&info)==1);
            CHECK(ssa_coop_session_retry(s,2,info.tick,NULL)==1);++retries;g=ssa_coop_session_game(s);
            CHECK(ssa_coop_session_info(s,&info)==1 && info.generation==3 && !info.tick && state(g)==initial);
            CHECK(ssa_coop_session_step(s,2,0,cmd,c->player_count)==-1 && state(g)==initial);
            CHECK(ssa_coop_session_step(s,3,0,cmd,c->player_count)==1);
            /* Poisoned simulation is not a fatal-attempt retry. Closing remains legal. */
            g->error_line=123;CHECK(ssa_coop_session_step(s,3,1,cmd,c->player_count)==-1);
            CHECK(ssa_coop_session_info(s,&info)==1 && info.status==SSA_COOP_SESSION_FAILED);
            CHECK(ssa_coop_session_retry(s,3,1,NULL)==-1 && ssa_coop_session_close(&s)==1 && !s && ssa_coop_session_close(&s)==1);++views;
        }ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(c);free(borrowed);free(rom);
    printf("PASS co-op retry: %u observer/map cases, %u steps, %u atomic retries, %u retry cancellations, %u open cancellations, %u native construction failures; owned admission, stale-generation/reentry rejection, exact fresh-entry reset and Original/Software/Vulkan\n",views,steps,retries,cancellations,open_cancels,failed_builds);return 0;
}
