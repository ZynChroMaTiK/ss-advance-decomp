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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop hazards line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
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
static SsaPlayerRuntime *runtime(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static void exposure(SsaNativeGame *g,SsaNativeGame *single,int offset,int sector,int height){
    for(unsigned i=1;i<g->player_count;++i){place(g,i,offset+sector*1024+128+192*(i%4),offset+128+192*(i/4),0);
        g->players[i].entity.body.z+=height*65536;g->players[i].motion.z=g->players[i].entity.body.z;}
    place(single,0,offset+sector*1024+128,offset+128,0);
    single->players[0].entity.body.z+=height*65536;single->players[0].motion.z=single->players[0].entity.body.z;
}
static void denied(SsaNativeGame *g,SsaCoopMoveCommand *c,unsigned tick){uint32_t before=state(g);
    CHECK(ssa_coop_preview_traverse(g,tick,c,g->player_count)==-1 && state(g)==before && !g->error_line);}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0,fatals=0,policies=0;uint32_t expected[400];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);free(data);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[SSA_MAX_PLAYERS]={0};unsigned fatal=0;
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            SsaInventory dry=g->players[0].inventory;
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            uint32_t before=state(g);CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==-1 && before==state(g));
            g->level_runtime.movers.hazard_count=9;denied(g,cmd,0);g->level_runtime.movers.hazard_count=0;
            g->level_runtime.movers.hazard_count=1;g->level_runtime.movers.hazard_sectors[0]=g->map.sector_count;denied(g,cmd,0);g->level_runtime.movers.hazard_count=0;
            g->custom.surfaces[0]=3;denied(g,cmd,0);g->custom.surfaces[0]=0;
            if(!map)exposure(g,single,offset,1,0);
            else{place(g,1,offset+960,offset+512,0);place(single,0,offset+960,offset+512,0);}
            for(unsigned tick=0;tick<400;++tick){
                if(!map){
                    if(tick==29)exposure(g,single,offset,1,48); /* Airborne at damage pulse. */
                    if(tick==30 || tick==90)exposure(g,single,offset,1,0);
                    if(tick==60)exposure(g,single,offset,2,0); /* Water does not damage. */
                }else{
                    if(tick==60){CHECK(word(g->map.data+g->map.sectors+22)==224);place(g,1,offset+128,offset+896,0);place(single,0,offset+128,offset+896,0);}
                    if(tick==150){
                        unsigned ceiling=word(g->map.data+g->map.sectors+22);
                        CHECK(ceiling==(g->map.sector_tree?224:0)); /* Preserve convex stay-open behavior. */
                        place(g,1,offset+960,offset+512,0);place(single,0,offset+960,offset+512,0);
                    }
                    if(tick==210){CHECK(word(g->map.data+g->map.sectors+22)==224);
                        /* Exercise the native closing list on every profile. For convex maps this
                         * is an explicit test command, not a newly authored closing behavior. */
                        CHECK(ssa_sector_movers_command(&g->level_runtime.movers,0,SSA_SECTOR_MOVER_CLOSE,NULL)==1);
                        CHECK(ssa_sector_movers_command(&single->level_runtime.movers,0,SSA_SECTOR_MOVER_CLOSE,NULL)==1);
                        exposure(g,single,offset,1,0);
                    }
                }
                if(tick==29){cmd[c->player_count-1].keys=1;denied(g,cmd,tick);cmd[c->player_count-1].keys=0;
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;}
                int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);CHECK(result==1 || result==SSA_COOP_TRAVERSE_FATAL);
                CHECK(ssa_native_game_tick(single)==1);++steps;
                CHECK(g->frame_game.counter==tick+1 && g->custom.ticks==tick+1 && g->lava_ticks==single->lava_ticks);
                CHECK(!memcmp(&dry,&g->players[0].inventory,sizeof dry));
                for(unsigned i=1;i<g->player_count;++i){
                    CHECK(!memcmp(&g->players[i].inventory,&single->players[0].inventory,sizeof dry));
                    CHECK(g->players[i].entity_health==g->players[i].inventory.health);
                    CHECK(runtime(g,i)->frame.timer==single->player.frame.timer);
                }
                CHECK(!memcmp(g->map.data,single->map.data,g->map.size));
                CHECK(g->level_runtime.movers.hazard_count==single->level_runtime.movers.hazard_count);
                CHECK(!g->sound_serial && !g->score && !g->finished && !g->error_line);
                uint32_t checksum=state(g);if(observer)CHECK(checksum==expected[tick]);else expected[tick]=checksum;
                if(tick==59 || result==SSA_COOP_TRAVERSE_FATAL){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==checksum);
                }
                if(result==SSA_COOP_TRAVERSE_FATAL){CHECK(!single->players[0].inventory.health && !g->players[1].inventory.health);
                    denied(g,cmd,tick+1);SsaNativeCarry carry={0};CHECK(ssa_native_game_tick(g)==-1 && ssa_native_game_carry_capture(&carry,g)==-1 && state(g)==checksum);
                    fatal=1;++fatals;break;}
            }
            CHECK(fatal);ssa_native_game_free(g);ssa_native_game_free(single);
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && !g->frame_game.counter && !g->lava_ticks);
            for(unsigned i=0;i<c->player_count;++i)CHECK(!memcmp(&dry,&g->players[i].inventory,sizeof dry));
            ssa_native_game_free(g);
            if(!map)for(unsigned policy=0;policy<7;++policy){
                CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
                exposure(g,single,offset,1,0);g->lava_ticks=single->lava_ticks=29;
                g->damage.difficulty=single->damage.difficulty=policy<4?policy:1;
                if(policy==4)g->damage.god_mode=single->damage.god_mode=1;
                if(policy==5){for(unsigned i=1;i<g->player_count;++i){g->players[i].entity.body.flags|=1;runtime(g,i)->frame.timer=60;}
                    single->players[0].entity.body.flags|=1;single->player.frame.timer=60;}
                if(policy==6){ /* Legacy void floor policy, independent of authored surface tags. */
                    g->custom.architecture=single->custom.architecture=0;
                    memset(g->custom.surfaces,0,sizeof g->custom.surfaces);memset(single->custom.surfaces,0,sizeof single->custom.surfaces);
                    g->map.data[g->map.sectors+30]=single->map.data[single->map.sectors+30]=255;
                }
                CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==(policy==6?SSA_COOP_TRAVERSE_FATAL:1));
                CHECK(ssa_native_game_tick(single)==1);
                for(unsigned i=1;i<g->player_count;++i){CHECK(!memcmp(&g->players[i].inventory,&single->players[0].inventory,sizeof dry));
                    CHECK(runtime(g,i)->frame.timer==single->player.frame.timer);}
                if(policy==4 || policy==5)CHECK(!memcmp(&dry,&g->players[1].inventory,sizeof dry));
                CHECK(!memcmp(&dry,&g->players[0].inventory,sizeof dry));
                ssa_native_game_free(g);ssa_native_game_free(single);++policies;
            }
            ++views;
        }ssa_coop_preview_free(c);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op hazards: %u observer/map views, %u agreed single-player baseline steps, %u fatal boundaries, %u difficulty/god/immunity/void probes, lava armor/timer/water/airborne policy, native doors, pause/atomic rejection, explicit rebuild and Original/Software/Vulkan\n",views,steps,fatals,policies);return 0;
}
