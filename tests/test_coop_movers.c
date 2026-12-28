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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop movers line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static int height(SsaNativeGame *g,unsigned sector,unsigned ceiling){const uint8_t *s=g->map.data+g->map.sectors+20*sector+2*ceiling;return (int16_t)(s[0]|s[1]<<8);}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.eye_z);
    }
#undef H
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_try_move(&g->world,&p->entity,x*65536,y*65536)==1);
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
}
static void denied(SsaNativeGame *g,SsaCoopMoveCommand *c){uint32_t before=state(g);
    CHECK(ssa_coop_preview_traverse(g,0,c,g->player_count)==-1 && state(g)==before && !g->error_line);}
static void guards(SsaNativeGame *g,SsaCoopMoveCommand *c){uint32_t before=state(g);
    CHECK(ssa_coop_preview_move(g,0,c,g->player_count)==-1 && state(g)==before);
#define DENY(v,n) do{unsigned old=(v);(v)=(n);denied(g,c);(v)=old;}while(0)
    DENY(g->custom.events[0].movers,0);DENY(g->custom.movers[0].upper,300);
    DENY(g->custom.mover_count,26);DENY(g->level_runtime.movers.count,1);DENY(g->level_runtime.movers.updating,1);
    DENY(g->level_runtime.movers.hazard_count,9);DENY(g->custom.switch_count,1);DENY(g->custom.count,1);
    DENY(c[g->player_count-1].keys,1);
#undef DENY
}
int main(int argc,PathChar **argv){size_t rn,n;uint8_t *rom;unsigned views=0,steps=0;uint32_t expected[256];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[SSA_MAX_PLAYERS]={0};SsaInventory inventory[SSA_MAX_PLAYERS];unsigned rising=0,falling=0,upper=0,lower=0,air=0,landed=0;
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(g->custom.mover_count==2 && g->custom.movers[0].kind==1 && !g->custom.movers[1].kind);
            place(single,0,offset+320,offset+128); /* Match the remote player's region trigger. */
            for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;inventory[i]=g->players[i].inventory;}
            guards(g,cmd);
            for(unsigned tick=0;tick<256;++tick){
                if(tick==2){for(unsigned i=0;i<c->player_count;++i)place(g,i,offset+1152+192*(i%4),offset+128+192*(i/4));
                    place(single,0,offset+1152,offset+128);}
                cmd[c->player_count-1].jump_down=tick>=70 && tick<90;
                if(tick==20 || tick==100){uint32_t before=state(g);cmd[c->player_count-1].keys=1;
                    CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==-1 && state(g)==before);cmd[c->player_count-1].keys=0;
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;}
                int old_floor=height(g,1,0);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && ssa_native_game_tick(single)==1);++steps;
                int floor=height(g,1,0),door=height(g,2,1);CHECK(floor==height(single,1,0) && door==height(single,2,1));
                CHECK(!memcmp(g->level_runtime.movers.records,single->level_runtime.movers.records,sizeof g->level_runtime.movers.records));
                CHECK(!memcmp(g->custom.mover_wait,single->custom.mover_wait,sizeof g->custom.mover_wait));
                CHECK(g->custom.events_fired==single->custom.events_fired && g->custom.event_armed[0]==1);
                CHECK(!g->level_runtime.movers.hazard_count && !g->custom.switches_on && !g->sound_serial);
                CHECK(g->custom.ticks==tick+1 && g->frame_game.counter==tick+1 && floor>=0 && floor<=128);
                rising+=floor>old_floor;falling+=floor<old_floor;upper+=floor==128;lower+=floor==0;
                if(tick>=59)CHECK(door==224);
                for(unsigned i=0;i<c->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
                    CHECK(!memcmp(&inventory[i],&p->inventory,sizeof(p->inventory)) && p->entity.body.z==p->motion.z);
                    if(tick>=2 && (i!=c->player_count-1 || tick<70)){
                        CHECK(p->entity.body.floor==single->players[0].entity.body.floor && p->motion.z==single->players[0].motion.z);
                        CHECK(p->motion.velocity_z==single->players[0].motion.velocity_z);
                    }
                }
                SsaPlayerSpawn *jump=&g->players[c->player_count-1];if(tick>=70){if(jump->motion.z>jump->entity.body.floor*65536)++air;else if(air)++landed;}
                uint32_t checksum=state(g);if(observer){if(checksum!=expected[tick])fprintf(stderr,"observer%u map%u tick%u\n",observer,map,tick);CHECK(checksum==expected[tick]);}else expected[tick]=checksum;
                if(tick==30 || tick==90 || tick==255){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==checksum);}
            }
            CHECK(rising && falling && upper && lower && air && landed);
            SsaNativeCarry carry={0};uint32_t before=state(g);CHECK(ssa_native_game_tick(g)==-1 && ssa_native_game_carry_capture(&carry,g)==-1);
            CHECK(ssa_native_game_reload_art(g,c->campaign.maps[map],c->campaign.map_sizes[map])==-1 && state(g)==before);
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        ssa_coop_preview_free(c);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op movers: %u observer/map views, %u agreed steps, original single-player lift/door phase agreement, all-slot lift passengers, jump/landing, event-unlocked and automatic lifts, event-opened doors, headroom/controller-consistency rejection, pause and Original/Software/Vulkan\n",views,steps);return 0;
}
