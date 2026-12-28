#include "ssa/coop_preview.h"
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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop controls line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->coop_teleport_cooldowns);
    H(g->frame_game);H(g->decoration_ticks);H(g->sound_serial);H(g->score);
    for(unsigned i=0;i<g->static_prop_count;++i)H(g->static_props[i].entity.body);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        SsaActorAnimation *a=i==g->local_player?&g->player_animation:&g->remote_animation[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(p->entity.sector);H(p->entity.cell);
        H(r->camera);H(r->camera_frame);H(r->jump);H(r->game);H(r->pose);H(*a);
    }
#undef H
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_try_move(&g->world,&p->entity,x*65536,y*65536)==1);
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;
}
static void denied(SsaNativeGame *g,SsaCoopMoveCommand *c,uint32_t tick,unsigned n){uint32_t before=state(g);
    CHECK(ssa_coop_preview_traverse(g,tick,c,n)==-1 && state(g)==before && !g->error_line);
}
static void guards(SsaNativeGame *g,SsaCoopMoveCommand *c){unsigned n=g->player_count;uint32_t before=state(g);
    CHECK(ssa_coop_preview_move(g,0,c,n)==-1 && state(g)==before);
    denied(g,NULL,0,n);denied(g,c,1,n);denied(g,c,0,n-1);
    c[n-1].keys=1;denied(g,c,0,n);c[n-1].keys=0;
    c[n-1].jump_down=2;denied(g,c,0,n);c[n-1].jump_down=0;
#define DENY(v,n) do{unsigned old=(v);(v)=(n);denied(g,c,0,g->player_count);(v)=old;}while(0)
    DENY(g->custom.count,1);DENY(g->custom.mover_count,1);DENY(g->custom.switch_count,1);DENY(g->custom.exit_ankh,1);
    DENY(g->custom.surfaces[1],3);DENY(g->custom.ticks,UINT32_MAX);
    DENY(g->custom.event_count,65);DENY(g->custom.teleport_count,17);
#undef DENY
}
int main(int argc,PathChar **argv){size_t rn,n;uint8_t *rom;unsigned views=0,steps=0;uint32_t expected[180];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g);rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);
        int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[SSA_MAX_PLAYERS]={0};SsaInventory inventories[SSA_MAX_PLAYERS];
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            CHECK(g->custom.event_count==3 && g->custom.teleport_count==1 && g->static_prop_count+g->plan.object_count==1);
            SsaEntity *prop=g->static_prop_count?&g->static_props[0].entity:&g->spawn.actors[0].entity;
            for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;inventories[i]=g->players[i].inventory;}
            guards(g,cmd);
            for(unsigned tick=0;tick<180;++tick){
                if(tick==1)place(g,1,offset+320,offset+200); /* Armed delays survive leaving the region. */
                if(tick==80)place(g,1,offset+320,offset+128); /* Reentry cannot refire one-shot events. */
                if(tick==7){place(g,1,offset+1400,offset+128);
                    CHECK(ssa_world_try_move(&g->world,prop,(offset+900)*65536,(offset+900)*65536)==1);}
                if(tick==8){CHECK(ssa_world_try_move(&g->world,prop,(offset+900)*65536,(offset+500)*65536)==1);
                    place(g,0,offset+900,offset+900);if(c->player_count>2)place(g,2,offset+1600,offset+128);}
                if(tick==9)place(g,0,offset+900,offset+700);
                if(tick==10){place(g,1,offset+1400,offset+128);place(g,0,offset+1800,offset+128);}
                if(tick==11)place(g,0,offset+900,offset+700);
                if(tick==12 && c->player_count>2)place(g,2,offset+900,offset+300);
                if(tick==8 || tick==10 || tick==25){
                    uint32_t before=state(g);cmd[c->player_count-1].keys=1;denied(g,cmd,tick,c->player_count);cmd[c->player_count-1].keys=0;CHECK(state(g)==before);
                    g->frame_game.flags|=1;before=state(g);
                    CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;
                }
                CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1);++steps;
                CHECK(g->custom.ticks==tick+1 && g->frame_game.counter==tick+1 && !g->custom.teleport_cooldown);
                CHECK(g->custom.event_armed[0]==1);
                CHECK(g->custom.events_fired==(tick<3?0:tick<5?5:7));
                if(tick>=5)CHECK(g->custom.event_armed[1]==4 && g->custom.event_armed[2]==4);
                if(tick==7 || tick==8)CHECK(g->players[1].entity.sector==1 && !g->coop_teleport_cooldowns[1]);
                if(tick==9){CHECK(g->players[1].motion.x==(offset+900)*65536 && g->players[1].motion.y==(offset+900)*65536 && g->coop_teleport_cooldowns[1]==30);
                    CHECK(g->players[1].motion.movement.heading==g->custom.teleports[0].heading);
                    if(c->player_count>2)CHECK(g->players[2].entity.sector==1 && !g->coop_teleport_cooldowns[2]);}
                if(tick==10)CHECK(g->coop_teleport_cooldowns[0]==30 && g->coop_teleport_cooldowns[1]==29 && g->players[1].entity.sector==1);
                if(tick==11 && c->player_count>2)CHECK(g->coop_teleport_cooldowns[2]==30 && g->players[2].entity.sector==0);
                if(tick==39)CHECK(!g->coop_teleport_cooldowns[1] && g->players[1].entity.sector==1);
                if(tick==40)CHECK(g->coop_teleport_cooldowns[1]==30 && g->players[1].entity.sector==0);
                for(unsigned i=0;i<c->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
                    CHECK(!memcmp(&p->inventory,&inventories[i],sizeof(p->inventory)) && p->entity.body.x==p->motion.x && p->entity.body.y==p->motion.y);}
                uint32_t checksum=state(g);if(observer){if(checksum!=expected[tick])fprintf(stderr,"observer %u map %u tick %u\n",observer,map,tick);CHECK(checksum==expected[tick]);}else expected[tick]=checksum;
                if(tick==9 || tick==40 || tick==179){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==checksum);}
            }
            SsaNativeCarry carry={0};uint32_t before=state(g);
            CHECK(ssa_native_game_tick(g)==-1 && ssa_native_game_carry_capture(&carry,g)==-1 && !g->sound_serial && !g->score && !g->finished);
            CHECK(ssa_native_game_reload_art(g,c->campaign.maps[map],c->campaign.map_sizes[map])==-1 && state(g)==before);
            ssa_native_game_free(g);++views;
        }
        ssa_coop_preview_free(c);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(c);free(rom);
    printf("PASS co-op controls: %u observer/map views, %u agreed steps, remote region activation, all/any dependencies, one-shot delays, per-player teleports/cooldowns, scenery/player arrival blocking, canonical contention, pause/batch rejection, Original/Software/Vulkan and unchanged inventory\n",views,steps);return 0;
}
