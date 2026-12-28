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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop CD line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.timer);}
#undef H
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];bytes(&h,&a->owned,sizeof a->owned);bytes(&h,&a->animation,6);}
    return h;
}
static void place(SsaNativeGame *g,unsigned i,int x,int y,unsigned heading){SsaPlayerSpawn *p=&g->players[i];
    CHECK(ssa_world_remove(&g->world,&p->entity)==1);p->entity.body.x=x*65536;p->entity.body.y=y*65536;
    p->entity.body.velocity_x=p->entity.body.velocity_y=p->entity.body.velocity_z=0;
    CHECK(ssa_world_insert(&g->world,&p->entity)==1);p->entity.body.z=p->entity.body.floor*65536;p->motion.velocity_z=0;
    p->motion.x=p->entity.body.x;p->motion.y=p->entity.body.y;p->motion.z=p->entity.body.z;
    p->motion.movement.heading=(uint16_t)heading;p->motion.facing=(uint8_t)(heading>>8);
}
static void denied(SsaNativeGame *g,SsaCoopMoveCommand *cmd,unsigned tick){uint32_t hash=state(g);
    CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==-1 && !g->error_line && state(g)==hash);}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0,explosions=0,releases=0;uint32_t expected[700];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[16]={0};CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(g->custom.count==2 && g->definitions.thing[g->custom.actors[0].type].type==0xcd);
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            place(g,1,offset+1880,offset+512,0);place(single,0,offset+1880,offset+512,0);
            unsigned slot=g->custom.first_slot;SsaScriptActor *a=&g->spawn.actors[slot],*b=&single->spawn.actors[single->custom.first_slot];
            uint32_t before=state(g);CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==-1 && state(g)==before);
#define DENY(v,n) do{unsigned saved=(v);(v)=(n);denied(g,cmd,0);(v)=saved;}while(0)
            DENY(g->custom.actors[0].kills,65);DENY(g->custom.actors[0].reserved,1);DENY(g->custom.actors[1].type,6);
            DENY(a->script.trigger,256);DENY(a->parameter34,1);DENY(g->queries.updating,1);
#undef DENY
            unsigned exploded=0,released=0;
            for(unsigned tick=0;tick<700;++tick){
                if(tick==4){cmd[c->player_count-1].keys=1;denied(g,cmd,tick);cmd[c->player_count-1].keys=0;
                    if(!map){g->game.owned_cd[slot].updating=1;denied(g,cmd,tick);g->game.owned_cd[slot].updating=0;}
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;}
                SsaEntity *projection=g->game.cd_game.player;int32_t px=g->game.cd_game.player_x,py=g->game.cd_game.player_y;
                int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                if(result!=1)fprintf(stderr,"CD map%u obs%u tick%u result%d error%u state%u active%u owned%u flags%x\n",map,observer,tick,result,g->error_line,a->activation.state,g->game.owned_cd[slot].active,a->owned,a->entity.body.flags);
                CHECK(result==1 && ssa_native_game_tick(single)==1);++steps;
                CHECK(g->game.cd_game.player==projection && g->game.cd_game.player_x==px && g->game.cd_game.player_y==py);
                if(a->owned!=b->owned || a->activation.state!=b->activation.state || memcmp(&a->entity.body,&b->entity.body,sizeof a->entity.body))
                    fprintf(stderr,"baseline tick%u state%u/%u flags%x/%x xy%d,%d/%d,%d health%d/%d\n",tick,a->activation.state,b->activation.state,a->entity.body.flags,b->entity.body.flags,a->entity.body.x,a->entity.body.y,b->entity.body.x,b->entity.body.y,a->activation.health,b->activation.health);
                CHECK(a->owned==b->owned && a->activation.state==b->activation.state && !memcmp(&a->entity.body,&b->entity.body,sizeof a->entity.body));
                CHECK(a->activation.health==b->activation.health && a->activation.timer==b->activation.timer && a->group_released==b->group_released);
                CHECK(a->animation==b->animation && a->animation_counter==b->animation_counter && a->animation_display_frame==b->animation_display_frame);
                CHECK(g->players[1].inventory.health==single->players[0].inventory.health && g->players[1].inventory.stat_c4==single->players[0].inventory.stat_c4);
                CHECK(!g->sound_serial && !g->score && !g->damage.enemy_kills[0]);
                if(a->activation.state==1)CHECK(a->activation.health==ssa_enemy_initial_health(a->entity.type));
                if(a->activation.state==2 && !exploded){exploded=1;++explosions;CHECK(a->group_released && g->players[1].inventory.health<123);}
                if(!a->owned && !released){released=1;++releases;CHECK(!g->game.owned_cd[slot].active);}
                uint32_t hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==20 || tick==699){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            CHECK(exploded && released);
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        /* Equal distances choose the lowest canonical slot; moving a different
         * teammate closer changes the next original navigation target. */
        for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1);SsaCoopMoveCommand cmd[16]={0};
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            place(g,0,offset+1136,offset+512,0);place(g,1,offset+1936,offset+512,0);
            CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==1);
            unsigned slot=g->custom.first_slot;SsaScriptActor *a=&g->spawn.actors[slot];
            for(unsigned chosen=0;chosen<2;++chosen){
                if(chosen)place(g,1,offset+1740,offset+512,0);
                g->game.owned_cd[slot].navigation.phase=0;
                SsaEnemyMotion face={&a->entity,0,a->activation.facing,0,0};
                CHECK(ssa_enemy_face(&face,&g->players[chosen].entity,&g->math)==0);
                CHECK(ssa_coop_preview_traverse(g,chosen+1,cmd,c->player_count)==1);
                CHECK(g->game.owned_cd[slot].navigation.desired_facing==face.desired_facing);
            }
            /* A teammate killed by this tick's native floor hazard is excluded
             * from targeting before the complete batch reaches fatal status. */
            place(g,0,offset+1000,offset+512,0);place(g,1,offset+2304,offset+512,0);
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
            g->map.data[g->map.sectors+10]=255;g->game.owned_cd[slot].navigation.phase=0;
            SsaEnemyMotion face={&a->entity,0,a->activation.facing,0,0};
            CHECK(ssa_enemy_face(&face,&g->players[1].entity,&g->math)==0);
            CHECK(ssa_coop_preview_traverse(g,3,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL);
            CHECK(g->players[0].inventory.health<=0 && g->players[1].inventory.health>0 &&
                g->game.owned_cd[slot].navigation.desired_facing==face.desired_facing);
            ssa_native_game_free(g);
        }
        /* A real enemy blast reaches the owned session fatal boundary, then an
         * explicit retry recreates its authored controller and all team health. */
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,c->player_count-1,rom,rn,NULL)==1);
        SsaNativeGame *owned=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
        cmd[c->player_count-1].weapon=3;
        CHECK(ssa_coop_session_step(session,1,0,cmd,c->player_count)==1);
        place(owned,0,offset+1600,offset+512,0);place(owned,1,offset+1536,offset+576,0);
        for(unsigned i=0;i<2;++i){owned->players[i].inventory.health=owned->players[i].entity_health=1;owned->players[i].inventory.stat_c4=owned->players[i].inventory.stat_c6=0;}
        CHECK(ssa_coop_session_step(session,1,1,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL);
        CHECK(owned->players[0].inventory.health<=0 && owned->players[1].inventory.health<=0 && owned->frame_game.counter==2);
        CHECK(ssa_coop_session_step(session,1,2,cmd,c->player_count)==-1);
        CHECK(ssa_coop_session_retry(session,1,2,NULL)==1);owned=ssa_coop_session_game(session);
        CHECK(!owned->game.owned_cd[owned->custom.first_slot].active && owned->players[0].inventory.health==123);
        CHECK(ssa_coop_session_close(&session)==1);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op original CD: %u observer/map views, %u single-player baseline steps, %u explosions, %u corpse releases, 3 real blast fatal/retry cases, pause/rejection and Original/Software/Vulkan\n",views,steps,explosions,releases);return 0;
}
