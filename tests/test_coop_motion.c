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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop motion line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static SsaPlayerRuntime *player(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
/* Test fingerprint supplements the arena diagnostic. All structures below
 * contain values only, were zero initialized, and are not a wire protocol. */
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->decoration_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->frame_game);H(g->score);H(g->sound_serial);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=player(g,i);SsaPlayerSpawn *p=&g->players[i];
        SsaActorAnimation *a=i==g->local_player?&g->player_animation:&g->remote_animation[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(p->entity.sector);H(p->entity.cell);
        H(p->animation);H(p->animation_ticks);H(r->camera);H(r->camera_frame);H(r->jump);H(r->game);H(r->pose);
        H(r->frame.x);H(r->frame.y);H(r->frame.eye_z);H(r->frame.timer);H(r->frame.animation_state);H(*a);
    }
#undef H
    return h;
}
static void reject(SsaNativeGame *g,SsaCoopMoveCommand *cmd,unsigned count,uint32_t tick){
    uint32_t before=state(g);CHECK(ssa_coop_preview_move(g,tick,cmd,count)==-1);CHECK(state(g)==before && !g->error_line);
}
static void guards(SsaNativeGame *g){SsaCoopMoveCommand cmd[SSA_MAX_PLAYERS]={0};unsigned n=g->player_count;uint32_t before;
    for(unsigned i=0;i<n;++i)cmd[i].controls_enabled=1;
    reject(g,NULL,n,0);reject(g,cmd,n-1,0);reject(g,cmd,17,0);reject(g,cmd,n,1);reject(g,cmd,n,UINT32_MAX);
    g->frame_game.counter=UINT32_MAX;reject(g,cmd,n,UINT32_MAX);g->frame_game.counter=0;
    cmd[n-1].keys=1;reject(g,cmd,n,0);cmd[n-1].keys=0;
    cmd[n-1].yaw_delta=32768;reject(g,cmd,n,0);cmd[n-1].yaw_delta=-32769;reject(g,cmd,n,0);cmd[n-1].yaw_delta=0;
    cmd[n-1].jump_down=2;reject(g,cmd,n,0);cmd[n-1].jump_down=0;
    cmd[n-1].controls_enabled=2;reject(g,cmd,n,0);cmd[n-1].controls_enabled=1;
#define DENY(field,value) do{unsigned old=(field);(field)=(value);reject(g,cmd,n,0);(field)=old;}while(0)
    DENY(g->custom.count,1);DENY(g->custom.mover_count,1);DENY(g->custom.switch_count,1);
    DENY(g->custom.teleport_count,1);DENY(g->custom.event_count,1);DENY(g->custom.exit_ankh,1);
    DENY(g->custom.surfaces[1],1);DENY(g->custom.surfaces[1],2);DENY(g->coop_entry,0);
    DENY(g->game.updating,1);DENY(g->world.query_active,1);DENY(g->players[n-1].inventory.health,0);
    {unsigned arch=g->custom.architecture,level=g->level;uint8_t *floor=g->map.data+g->map.sectors+10;uint8_t old=*floor;
        g->custom.architecture=0;DENY(*floor,255);g->level=6;DENY(*floor,35);
        g->custom.architecture=arch;g->level=level;CHECK(*floor==old);}
#undef DENY
    g->frame_game.flags|=1;before=state(g);cmd[0].jump_down=1;cmd[0].keys=0x40;
    CHECK(ssa_coop_preview_move(g,0,cmd,n)==0 && state(g)==before);g->frame_game.flags&=~1u;
}
static void command(SsaCoopMoveCommand *cmd,unsigned count,unsigned tick){
    for(unsigned i=0;i<count;++i){SsaCoopMoveCommand *c=&cmd[i];memset(c,0,sizeof(*c));c->controls_enabled=1;
        if(tick<120)c->keys=0x40;
        else if(tick<240)c->keys=0x80;
        else if(tick<360){c->keys=0x100;c->yaw_delta=(i&1)?127:-129;}
        else if(tick<480){c->keys=0x240;c->yaw_delta=33;}
        if(!tick)c->yaw_delta=-16384; /* Source angle0 is native heading16384. */
        c->jump_down=(tick>=150 && tick<230)||(tick>=300 && tick<305);
        if(tick>=480 && tick<510){c->controls_enabled=0;c->keys=0x40;c->jump_down=1;c->yaw_delta=300;}
    }
}
static void relocate(SsaNativeGame *g,unsigned i,int32_t x,int32_t y){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_try_move(&g->world,&p->entity,x,y)==1);p->motion.x=x;p->motion.y=y;}
int main(int argc,PathChar **argv){size_t rn,n;uint8_t *rom;unsigned views=0,steps=0;
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g));SsaPcRenderer renderer={0};
    uint32_t expected[600],push=0;SsaCoopMoveCommand cmd[SSA_MAX_PLAYERS];
    CHECK(argc==5 && c && g);rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);guards(g);
            SsaInventory inventory[SSA_MAX_PLAYERS];unsigned air=0,landed=0;int32_t min_y=INT32_MAX,max_y=INT32_MIN;
            for(unsigned i=0;i<c->player_count;++i)inventory[i]=g->players[i].inventory;
            for(unsigned tick=0;tick<600;++tick){command(cmd,c->player_count,tick);
                uint16_t headings[SSA_MAX_PLAYERS];for(unsigned i=0;i<c->player_count;++i)headings[i]=g->players[i].motion.movement.heading;
                CHECK(ssa_coop_preview_move(g,tick,cmd,c->player_count)==1);++steps;
                CHECK(g->frame_game.counter==tick+1 && g->decoration_ticks==tick+1 && !g->custom.ticks && !g->sound_serial && !g->score);
                for(unsigned i=0;i<c->player_count;++i){SsaPlayerSpawn *p=&g->players[i];
                    CHECK(!memcmp(&inventory[i],&p->inventory,sizeof(*inventory)) && p->entity.body.x==p->motion.x && p->entity.body.y==p->motion.y);
                    CHECK(p->entity.sector>=0 && (unsigned)p->entity.sector<g->map.sector_count && !g->deaths[i] && !g->frags[i]);
                    if(tick>=480 && tick<510)CHECK(!p->motion.movement.keys && p->motion.movement.heading==headings[i] && player(g,i)->jump.was_down);
                }
                SsaPlayerSpawn *p=&g->players[0];if(p->motion.z>p->entity.body.floor*65536)++air;else if(air)++landed;
                if(tick<120 && p->motion.y>max_y)max_y=p->motion.y;if(tick>=120 && tick<240 && p->motion.y<min_y)min_y=p->motion.y;
                uint32_t checksum=state(g);if(observer){if(checksum!=expected[tick])fprintf(stderr,"observer mismatch file%d map%u observer%u tick%u\n",file,map,observer,tick);CHECK(checksum==expected[tick]);}else expected[tick]=checksum;
                if(tick==0 || tick==200 || tick==599){
                    CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==checksum);
                }
            }
            CHECK(air && landed);
            if(file==2 && !map){int32_t offset=c->starts[0][0].y-128;
                if(!(max_y>(offset+300)*65536 && max_y<=(offset+346)*65536 && min_y>=(offset+31)*65536 && min_y<(offset+40)*65536))fprintf(stderr,"collision bounds min%d max%d\n",min_y/65536,max_y/65536);
                CHECK(max_y>(offset+300)*65536 && max_y<=(offset+346)*65536 && min_y>=(offset+31)*65536 && min_y<(offset+40)*65536);
            }
            reject(g,cmd,c->player_count,599);SsaNativeCarry carry={0};uint32_t before=state(g);
            CHECK(ssa_native_game_tick(g)==-1 && ssa_native_game_step(g)==-1 && ssa_native_game_carry_capture(&carry,g)==-1);
            CHECK(ssa_native_game_carry_apply(g,&carry)==-1 && ssa_native_game_arena_rules(g,0)==-1);
            CHECK(ssa_native_game_reload_art(g,c->campaign.maps[map],c->campaign.map_sizes[map])==-1 && state(g)==before);
            ssa_native_game_free(g);++views;
            /* Original peer pushing is applied to both authoritative slots. */
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            relocate(g,1,g->players[0].motion.x+40*65536,g->players[0].motion.y);
            memset(cmd,0,sizeof cmd);for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==1);
            CHECK(g->players[0].motion.movement.impulse>0 && g->players[1].motion.movement.impulse>0);
            if(observer)CHECK(state(g)==push);else push=state(g);ssa_native_game_free(g);
        }
        ssa_coop_preview_free(c);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(c);free(rom);
    printf("PASS co-op traversal: %u observer/map views, %u agreed steps, 2/4/16 players, BSP/convex/wide, wall/scenery collision, peer push, jumping, pause/batch rejection, Original/Software/Vulkan and campaign isolation\n",views,steps);return 0;
}
