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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop switches line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
typedef struct Trigger {int (*original)(void *,unsigned);void *context;unsigned calls;} Trigger;
static int triggered(void *v,unsigned id){Trigger *t=v;++t->calls;return t->original(t->context,id);}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);}
#undef H
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y,unsigned heading){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_try_move(&g->world,&p->entity,x*65536,y*65536)==1);
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
    p->motion.movement.heading=(uint16_t)heading;p->motion.facing=(uint8_t)(heading>>8);
}
static void denied(SsaNativeGame *g,SsaCoopMoveCommand *c,unsigned tick){uint32_t before=state(g);
    CHECK(ssa_coop_preview_traverse(g,tick,c,g->player_count)==-1 && state(g)==before && !g->error_line);}
static void guards(SsaNativeGame *g,SsaCoopMoveCommand *c){uint32_t before=state(g);
    CHECK(ssa_coop_preview_move(g,0,c,g->player_count)==-1 && state(g)==before);
#define DENY(v,n) do{unsigned old=(v);(v)=(n);denied(g,c,0);(v)=old;}while(0)
    DENY(g->custom.switch_count,17);DENY(g->level_runtime.switches.count,0);DENY(g->level_runtime.switches.updating,1);DENY(g->level_runtime.updating,1);
    DENY(g->custom.switches[0].movers,0);DENY(g->custom.count,1);DENY(g->level_runtime.movers.hazard_count,9);
    DENY(c[g->player_count-1].keys,0x10001);
#undef DENY
    SsaPlayerGameplay *last=g->local_player==g->player_count-1?&g->gameplay:&g->remote_gameplay[g->player_count-1];
    const SsaMapAssets *map=last->interaction.map;last->interaction.map=NULL;denied(g,c,0);last->interaction.map=map;
}
int main(int argc,PathChar **argv){size_t rn,n;uint8_t *rom;unsigned views=0,steps=0;uint32_t expected[180];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[SSA_MAX_PLAYERS]={0};SsaInventory inventory[SSA_MAX_PLAYERS];
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(g->custom.switch_count==1 && g->custom.mover_count==2 && g->custom.event_count==1);
            Trigger team={g->level_runtime.custom_trigger,g->level_runtime.custom_context,0},solo={single->level_runtime.custom_trigger,single->level_runtime.custom_context,0};
            g->level_runtime.custom_trigger=triggered;g->level_runtime.custom_context=&team;
            single->level_runtime.custom_trigger=triggered;single->level_runtime.custom_context=&solo;
            place(single,0,offset+48,offset+256,49152);ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;inventory[i]=g->players[i].inventory;}
            guards(g,cmd);
            SsaCustomSwitch *sw=&g->custom.switches[0];const uint8_t *line=g->map.data+g->map.lines+40*sw->line;
            unsigned side=word(line+8);CHECK(side<g->map.side_count);
            const uint8_t *texture=g->map.data+g->map.sides+12*side+((g->level_runtime.switches.entries[0].flags&SSA_SWITCH_LOWER_WALL)?8:6);
            CHECK(sw->off_texture!=sw->on_texture);
            for(unsigned tick=0;tick<180;++tick){
                if(!tick)place(g,1,offset+256,offset+256,49152); /* Too far. */
                if(tick==1)place(g,1,offset+48,offset+256,16384); /* Facing away. */
                if(tick==2){place(g,1,offset+48,offset+256,49152);cmd[1].controls_enabled=0;}
                if(tick==3){cmd[1].controls_enabled=1;g->players[1].motion.movement.flags|=8;}
                if(tick==4){g->players[1].motion.movement.flags&=~8u;place(g,0,offset+48,offset+128,49152);
                    if(!map)g->players[0].motion.movement.flags|=8; /* Another player's view cannot block use. */
                    CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',1,0)==1);}
                if(tick==5)g->players[0].motion.movement.flags&=~8u;
                if(tick==9)CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',0,0)==1);
                cmd[1].keys=0x10000;cmd[0].keys=(tick>=5 || (map && tick==4))?0x10000:0;
                if(tick==4){uint32_t before=state(g);cmd[c->player_count-1].keys|=1;denied(g,cmd,tick);cmd[c->player_count-1].keys&=~1u;CHECK(state(g)==before && !team.calls);
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before && !team.calls);g->frame_game.flags&=~1u;}
                CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && ssa_native_game_tick(single)==1);++steps;
                CHECK(team.calls==(tick>=4) && solo.calls==team.calls && g->custom.switches_on==(tick>=4));
                CHECK(word(texture)==(tick>=4?sw->on_texture:sw->off_texture));
                CHECK(g->custom.unlocked_movers==(tick<4?0:tick<8?2:3));
                CHECK(g->custom.events_fired==(tick>=8) && (tick<5 || g->custom.event_armed[0]==6));
                CHECK(g->map.size==single->map.size && !memcmp(g->map.data,single->map.data,g->map.size));
                CHECK(!memcmp(g->level_runtime.switches.entries,single->level_runtime.switches.entries,sizeof(SsaSwitchEntry)));
                CHECK(!memcmp(g->level_runtime.movers.records,single->level_runtime.movers.records,sizeof g->level_runtime.movers.records));
                CHECK(!g->level_runtime.movers.hazard_count && !g->sound_serial && !g->finished && !g->score);
                for(unsigned i=0;i<c->player_count;++i)CHECK(!memcmp(&inventory[i],&g->players[i].inventory,sizeof(inventory[i])));
                uint32_t checksum=state(g);if(observer){if(checksum!=expected[tick])fprintf(stderr,"observer%u map%u tick%u\n",observer,map,tick);CHECK(checksum==expected[tick]);}else expected[tick]=checksum;
                if(tick==5 || tick==60 || tick==179){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==checksum);}
            }
            SsaNativeCarry carry={0};CHECK(ssa_native_game_tick(g)==-1 && ssa_native_game_carry_capture(&carry,g)==-1);
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        ssa_coop_preview_free(c);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op switches: %u observer/map views, %u agreed steps, remote/simultaneous Use, original reach/facing and per-player view/control gates, exactly-once latch, texture/door/lift/event agreement with single-player, pause/batch rejection and Original/Software/Vulkan\n",views,steps);return 0;
}
