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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop encounters line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->pickup.game.collected);H(g->custom.defeated);H(g->custom.activated);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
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
static void compare(const SsaScriptActor *a,const SsaScriptActor *b,unsigned tick){
    if(a->owned!=b->owned || a->activation.state!=b->activation.state || memcmp(&a->entity.body,&b->entity.body,sizeof a->entity.body))
        fprintf(stderr,"baseline tick%u state%u/%u flags%x/%x xy%d,%d/%d,%d health%d/%d\n",tick,a->activation.state,b->activation.state,a->entity.body.flags,b->entity.body.flags,a->entity.body.x,a->entity.body.y,b->entity.body.x,b->entity.body.y,a->activation.health,b->activation.health);
    CHECK(a->owned==b->owned && a->activation.state==b->activation.state && !memcmp(&a->entity.body,&b->entity.body,sizeof a->entity.body));
    CHECK(a->activation.health==b->activation.health && a->activation.timer==b->activation.timer && a->group_released==b->group_released);
    CHECK(a->animation==b->animation && a->animation_counter==b->animation_counter && a->animation_display_frame==b->animation_display_frame);
}
static unsigned defeated(const SsaNativeGame *g){unsigned count=0;
    for(unsigned i=0;i<g->custom.count;++i)count+=g->custom.defeated[i];
    return count;
}
static void kill(SsaNativeGame *g,unsigned actor,unsigned credit){
    SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+actor];
    CHECK(a->owned && a->activation.state && a->activation.health>0);
    unsigned previous=g->damage.credit_player;
    if(!g->coop_entry)g->damage.credit_player=credit;
    SsaEntity *source=credit?&g->players[g->player_count-1].entity:&a->entity;
    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,source,NULL,1000,&g->combat_ops)==0);
    g->damage.credit_player=previous;CHECK(a->activation.health==0);
}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0;uint32_t expected[1000];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[16]={0};CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(g->custom.count==6);
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            place(g,1,offset+1880,offset+512,0);place(single,0,offset+1880,offset+512,0);
            uint32_t before=state(g);CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==-1 && state(g)==before);
#define DENY(v,n) do{unsigned saved=(v);(v)=(n);denied(g,cmd,0);(v)=saved;}while(0)
            DENY(g->custom.actors[5].kills,65);DENY(g->custom.defeated[0],1);DENY(g->custom.defeated[1],2);DENY(g->custom.defeated[3],1);
#undef DENY
            unsigned held_clearance=0;
            for(unsigned tick=0;tick<1000;++tick){
                if(tick==1){place(g,1,offset+1600,offset+512,0);place(single,0,offset+1600,offset+512,0);}
                if(tick==2){place(g,1,offset+1880,offset+512,0);place(single,0,offset+1880,offset+512,0);}
                if(map && tick==20){place(g,1,offset+48,offset+256,49152);place(single,0,offset+48,offset+256,49152);cmd[1].keys=0x10000;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',1,0)==1);}
                if(tick==21){cmd[1].keys=0;if(map)CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',0,0)==1);place(g,1,offset+2304,offset+512,0);place(single,0,offset+2304,offset+512,0);}
                if(tick==170){place(g,1,offset+1600,offset+512,0);place(single,0,offset+1600,offset+512,0);}
                if(tick==190){place(g,1,offset+1880,offset+512,0);place(single,0,offset+1880,offset+512,0);}
                g->players[1].inventory.health=g->players[1].entity_health=200;
                single->players[0].inventory.health=single->players[0].entity_health=200;
                if(tick==150){kill(g,1,1);kill(single,1,1);}
                if(tick==300){kill(g,2,0);kill(single,2,0);}
                if(tick==1){g->custom.defeated[0]=1;denied(g,cmd,tick);g->custom.defeated[0]=0;}
                if(tick==351){g->custom.defeated[3]=1;denied(g,cmd,tick);g->custom.defeated[3]=0;}
                if(tick==2 || tick==150 || tick==300){
                    cmd[c->player_count-1].keys|=1;denied(g,cmd,tick);cmd[c->player_count-1].keys&=~1u;
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;
                }
                if(tick==350){place(g,1,offset+2820,offset+512,0);place(single,0,offset+2820,offset+512,0);
                    g->players[1].inventory.health=g->players[1].entity_health=25;
                    single->players[0].inventory.health=single->players[0].entity_health=25;
                    cmd[1].keys=0x40;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',1,0)==1);}
                if(tick==351){cmd[1].keys=0;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',0,0)==1);}
                int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                if(result!=1)fprintf(stderr,"encounter map%u obs%u tick%u result%d error%u defeated%u\n",map,observer,tick,result,g->error_line,defeated(g));
                CHECK(result==1 && ssa_native_game_tick(single)==1);++steps;
                CHECK(!memcmp(g->custom.defeated,single->custom.defeated,sizeof g->custom.defeated));
                CHECK(!memcmp(g->custom.activated,single->custom.activated,sizeof g->custom.activated));
                CHECK(!memcmp(g->custom.armed_at,single->custom.armed_at,sizeof g->custom.armed_at));
                CHECK(g->custom.events_fired==single->custom.events_fired && g->custom.switches_on==single->custom.switches_on);
                for(unsigned i=0;i<6;++i)compare(&g->spawn.actors[g->custom.first_slot+i],&single->spawn.actors[single->custom.first_slot+i],tick);
                CHECK(g->players[1].inventory.health==single->players[0].inventory.health && g->players[1].inventory.stat_c4==single->players[0].inventory.stat_c4);
                CHECK(!g->sound_serial && g->score==single->score && !memcmp(g->damage.enemy_kills,single->damage.enemy_kills,sizeof g->damage.enemy_kills));
                CHECK(defeated(g)==(tick<2?0:tick<150?1:tick<300?2:3));
                CHECK(!g->custom.activated[4] && !g->custom.activated[5]);
                if(tick==1)CHECK(!g->score && !g->damage.enemy_kills[0] && !g->custom.armed_at[1]);
                if(map && tick==155)CHECK(!g->custom.armed_at[2]);
                if(map && tick==180){CHECK(g->custom.armed_at[2] && !g->custom.activated[2]);held_clearance=1;}
                if(tick==350)CHECK(g->pickup.game.collected==1 && g->players[1].inventory.health==50);
                uint32_t hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==180 || tick==999){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            CHECK(!map || held_clearance);
            for(unsigned i=0;i<3;++i)CHECK(g->custom.defeated[i]==1 && !g->spawn.actors[g->custom.first_slot+i].owned);
            CHECK(g->score>0 && g->damage.enemy_kills[3]==1 && g->damage.enemy_kills[8]==1 && !g->damage.enemy_kills[0]);
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        /* Retry after actual encounter progress restores counters, dormant
         * waves and collected authored pickups, not the mutable fatal world. */
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,c->player_count-1,rom,rn,NULL)==1);
        SsaNativeGame *owned=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
        place(owned,1,offset+1880,offset+512,0);
        for(unsigned tick=0;tick<22;++tick){
            if(tick==1)place(owned,1,offset+1600,offset+512,0);
            if(tick==2)place(owned,1,offset+1880,offset+512,0);
            if(tick==8)kill(owned,1,1);
            if(tick==16)kill(owned,2,0);
            if(tick==21){place(owned,1,offset+2820,offset+512,0);owned->players[1].inventory.health=owned->players[1].entity_health=25;cmd[1].keys=0x40;}
            CHECK(ssa_coop_session_step(session,1,tick,cmd,c->player_count)==1);
        }
        CHECK(defeated(owned)==3 && owned->pickup.game.collected==1 && owned->score>0);
        cmd[1].keys=0;owned->custom.architecture=0;memset(owned->custom.surfaces,0,sizeof owned->custom.surfaces);owned->map.data[owned->map.sectors+10]=255;
        CHECK(ssa_coop_session_step(session,1,22,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL && defeated(owned)==3);
        CHECK(ssa_coop_session_step(session,1,23,cmd,c->player_count)==-1);
        CHECK(ssa_coop_session_retry(session,1,23,NULL)==1);owned=ssa_coop_session_game(session);
        CHECK(!defeated(owned) && !owned->score && !owned->pickup.game.collected && owned->map.data[owned->map.sectors+10]!=255);
        for(unsigned i=0;i<6;++i)CHECK(!owned->custom.activated[i] && !owned->custom.armed_at[i] && owned->spawn.actors[owned->custom.first_slot+i].owned);
        CHECK(ssa_coop_session_close(&session)==1);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op encounters: %u observer/map views, %u single-player baseline steps, 132 defeated enemies including44 uncredited CD suicides, 44 conditional pickup contacts, 22 combined switch/event/sector/delay/clearance cases, 3 progress/fatal/retry cases, pause/rejection and Original/Software/Vulkan\n",views,steps);return 0;
}
