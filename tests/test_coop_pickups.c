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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop pickups line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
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
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0,contacts=0;uint32_t expected[400];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[16]={0};CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(g->custom.count==20);SsaInventory initial=g->players[0].inventory;
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            uint32_t before=state(g);CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==-1 && state(g)==before);
#define DENY(v,n) do{unsigned saved=(v);(v)=(n);denied(g,cmd,0);(v)=saved;}while(0)
            DENY(g->custom.actors[0].type,15);DENY(g->custom.actors[0].type,30);DENY(g->custom.actors[0].type,48);
            DENY(g->custom.actors[0].kills,65);DENY(g->custom.actor_event[0],65);DENY(g->custom.count,65);
            DENY(g->pickup.failed,1);DENY(g->spawn.actors[g->custom.first_slot].script.trigger,256);
            DENY(g->pickup.pc_pickups,2);DENY(g->pickup.collect_owned_weapons,2);DENY(g->pickup.repeat_weapon,11);
#undef DENY
            for(unsigned tick=0;tick<140;++tick){
                if(map && tick==2){place(g,1,offset+48,offset+256,49152);place(single,0,offset+48,offset+256,49152);cmd[1].keys=0x10000;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',1,0)==1);}
                if(map && tick==3){cmd[1].keys=0;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'E',0,0)==1);place(g,1,offset+2304,offset+256,0);place(single,0,offset+2304,offset+256,0);}
                if(map && tick==4){place(g,1,offset+128,offset+896,0);place(single,0,offset+128,offset+896,0);}
                unsigned item=tick>=10 && tick<110?(tick-10)/5:20;
                if(item<20 && (tick-10)%5==0){
                    g->players[1].inventory=single->players[0].inventory=initial;
                    const SsaCustomActor *a=&g->custom.actors[item];place(g,1,a->x,a->y,0);place(single,0,a->x,a->y,0);
                    cmd[1].keys=0x40;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',1,0)==1);++contacts;
                }
                if(item<20 && (tick-10)%5==2){cmd[1].keys=0;CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',0,0)==1);}
                if(tick==4){cmd[c->player_count-1].keys|=1;denied(g,cmd,tick);cmd[c->player_count-1].keys&=~1u;
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;}
                CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && ssa_native_game_tick(single)==1);++steps;
                if(memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof initial))fprintf(stderr,"map%u observer%u tick%u item%u collect%u/%u hp%d/%d armor%d/%d keys%x/%x pos%d,%d/%d,%d\n",map,observer,tick,item,g->pickup.game.collected,single->pickup.game.collected,g->players[1].inventory.health,single->players[0].inventory.health,g->players[1].inventory.stat_c4,single->players[0].inventory.stat_c4,g->players[1].motion.movement.keys,single->players[0].motion.movement.keys,g->players[1].entity.body.x/65536,g->players[1].entity.body.y/65536,single->players[0].entity.body.x/65536,single->players[0].entity.body.y/65536);
                CHECK(!memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof initial));
                for(unsigned i=0;i<c->player_count;++i)if(i!=1)CHECK(!memcmp(&initial,&g->players[i].inventory,sizeof initial));
                CHECK(g->pickup.game.collected==single->pickup.game.collected && !g->players[1].inventory.pending_count && !g->sound_serial && !g->score);
                CHECK(!memcmp(g->custom.activated,single->custom.activated,sizeof g->custom.activated));
                CHECK(!memcmp(g->custom.armed_at,single->custom.armed_at,sizeof g->custom.armed_at));
                for(unsigned i=0;i<20;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i],*b=&single->spawn.actors[single->custom.first_slot+i];
                    CHECK(a->owned==b->owned && a->entity.type==b->entity.type && a->entity.body.flags==b->entity.body.flags);
                    CHECK(a->animation_counter==b->animation_counter && a->animation_display_frame==b->animation_display_frame && a->activation.timer==b->activation.timer);}
                CHECK(g->custom.activated[0]==(!map || tick>=6));
                uint32_t hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==7 || tick==139){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            CHECK(g->pickup.game.collected==20);
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        /* One shared health item: first eligible slot wins, independent of observer. */
        for(unsigned observer=0;observer<c->player_count;++observer)for(unsigned full=0;full<2;++full)for(unsigned kind=0;kind<3;++kind){
            CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1);SsaCoopMoveCommand cmd[16]={0};
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            unsigned item=kind==0?3:kind==1?0:12;const SsaCustomActor *a=&g->custom.actors[item];
            CHECK(a->type==(kind==0?39:kind==1?36:55));
            /* Isolate one shared item using native world registration. E1
             * contact is cell-based, so adjacent fixture items are not a
             * valid radius-based isolation assumption, especially wide maps. */
            for(unsigned i=0;i<20;++i)if(i!=item)CHECK(ssa_world_try_move(&g->world,&g->spawn.actors[g->custom.first_slot+i].entity,(offset+3500)*65536,(offset+896)*65536)==1);
            place(g,0,a->x-10,a->y,0);place(g,1,a->x+10,a->y,0);cmd[0].keys=cmd[1].keys=0x40;
            int16_t *v0=kind==0?&g->players[0].inventory.health:kind==1?&g->players[0].inventory.stat_c4:&g->players[0].inventory.ammo[2];
            int16_t *v1=kind==0?&g->players[1].inventory.health:kind==1?&g->players[1].inventory.stat_c4:&g->players[1].inventory.ammo[2];
            int base=kind==0?25:kind==1?0:17,amount=kind==2?10:25;
            if(full)*v0=100;
            int result=ssa_coop_preview_traverse(g,0,cmd,c->player_count);
            if(result!=1 || g->pickup.game.collected!=1)fprintf(stderr,"contention obs%u kind%u full%u result%d error%u collected%u values%d/%d pos%d,%d/%d,%d\n",observer,kind,full,result,g->error_line,g->pickup.game.collected,*v0,*v1,g->players[0].entity.body.x/65536,g->players[0].entity.body.y/65536,g->players[1].entity.body.x/65536,g->players[1].entity.body.y/65536);
            CHECK(result==1 && g->pickup.game.collected==1);
            CHECK(*v0==(full?100:base+amount) && *v1==(full?base+amount:base));
            CHECK(!g->spawn.actors[g->custom.first_slot+item].owned);ssa_native_game_free(g);
        }
        /* Retry owns original entry data, including previously consumed items.
         * Inject a legacy void floor only into the mutable test world to reach
         * the fatal boundary; it must not become the next attempt's map. */
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,c->player_count-1,rom,rn,NULL)==1);
        SsaNativeGame *owned=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
        const SsaCustomActor *health=&owned->custom.actors[3];place(owned,1,health->x,health->y,0);cmd[1].keys=0x40;
        CHECK(ssa_coop_session_step(session,1,0,cmd,c->player_count)==1 && !owned->spawn.actors[owned->custom.first_slot+3].owned);
        owned->custom.architecture=0;memset(owned->custom.surfaces,0,sizeof owned->custom.surfaces);owned->map.data[owned->map.sectors+10]=255;
        cmd[1].keys=0;CHECK(ssa_coop_session_step(session,1,1,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL);
        CHECK(ssa_coop_session_retry(session,1,2,NULL)==1);owned=ssa_coop_session_game(session);
        CHECK(!owned->pickup.game.collected && owned->players[1].inventory.health==25 && owned->map.data[owned->map.sectors+10]!=255);
        for(unsigned i=0;i<20;++i)CHECK(owned->spawn.actors[owned->custom.first_slot+i].owned && !owned->custom.activated[i]);
        health=&owned->custom.actors[3];place(owned,1,health->x,health->y,0);cmd[1].keys=0x40;
        CHECK(ssa_coop_session_step(session,2,0,cmd,c->player_count)==1 && !owned->spawn.actors[owned->custom.first_slot+3].owned);
        CHECK(ssa_coop_session_close(&session)==1);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op consumables: %u observer/map views, %u single-player baseline steps, %u item contacts, 132 contention cases, 3 owned retry/restock cases, all20 original consumable types, activation/delay, caps, shared removal, pause/rejection and Original/Software/Vulkan\n",views,steps,contacts);return 0;
}
