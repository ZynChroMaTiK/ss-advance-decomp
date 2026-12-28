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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop selection line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->coop_weapon_controls);H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.timer);SsaWeaponRuntime *w=i==g->local_player?&g->weapon:&g->remote_weapons[i];H(w->player->weapon);H(w->object.y);H(w->object.animation);H(w->object.frame_index);H(w->object.elapsed);H(w->object.done);}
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
#ifndef SSA_COOP_SELECTION_MAIN
#define SSA_COOP_SELECTION_MAIN main
#endif
int SSA_COOP_SELECTION_MAIN(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0;uint32_t expected[800];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            SsaWeaponRuntime *last=observer==c->player_count-1?&g->weapon:&g->remote_weapons[c->player_count-1];
            uint32_t hash=state(g);CHECK(ssa_native_game_select_weapon(g,1)==-1 && ssa_native_game_cycle_weapon(g,1)==-1 && ssa_native_game_previous_weapon(g)==-1 && state(g)==hash);
            cmd[0].weapon=3;cmd[c->player_count-1].weapon=11;denied(g,cmd,0);cmd[c->player_count-1].weapon=0;
            hash=state(g);CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==-1 && state(g)==hash);
            unsigned requested=last->player->weapon.requested;last->player->weapon.requested=11;denied(g,cmd,0);last->player->weapon.requested=(uint16_t)requested;
            cmd[0].keys=1;denied(g,cmd,0);cmd[0].keys=0;
            g->coop_weapon_controls=2;denied(g,cmd,0);g->coop_weapon_controls=0;
            g->frame_game.flags|=1;hash=state(g);CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==0 && state(g)==hash);g->frame_game.flags&=~1u;
            cmd[0].controls_enabled=0;SsaWeaponObject before=g->weapon.object;
            CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==1 && !g->coop_weapon_controls && (map || !memcmp(&before,&g->weapon.object,sizeof before)));
            cmd[0].controls_enabled=1;g->players[0].motion.movement.flags|=8;
            CHECK(ssa_coop_preview_traverse(g,1,cmd,c->player_count)==1 && !g->coop_weapon_controls);g->players[0].motion.movement.flags&=~8u;
            if(map){cmd[0].weapon=8;CHECK(ssa_coop_preview_traverse(g,2,cmd,c->player_count)==1 && !g->coop_weapon_controls);
                cmd[0].weapon=4;CHECK(ssa_coop_preview_traverse(g,3,cmd,c->player_count)==1 && !g->coop_weapon_controls);}
            ssa_native_game_free(g);
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            memset(cmd,0,sizeof cmd);for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            SsaWeaponRuntime *target=observer==1?&g->weapon:&g->remote_weapons[1];
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            SsaInventory untouched=g->players[0].inventory;
            for(unsigned tick=0;tick<(map?800u:720u);++tick){
                static const unsigned choices[10]={3,1,4,8,2,5,6,7,9,10};
                unsigned choose=tick<720 && tick%70==0?choices[tick/70%10]:0;
                if(map && tick==720){const SsaCustomActor *item=&g->custom.actors[0];place(g,1,item->x,item->y,0);place(single,0,item->x,item->y,0);choose=1;}
                cmd[1].keys=map && tick>=720 && tick<722?0x40:0;
                CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',cmd[1].keys!=0,0)==1);
                /* Reversal while lowering, plus repeated direct-selection input. */
                if(tick==5 || tick==6 || tick==7)choose=1;
                if(tick==141)choose=4;
                if(tick==281)choose=2;
                cmd[1].weapon=choose;cmd[1].controls_enabled=tick==140?0:1;
                if(tick==280){g->players[1].motion.movement.flags|=8;single->players[0].motion.movement.flags|=8;}
                if(tick==281){g->players[1].motion.movement.flags&=~8u;single->players[0].motion.movement.flags&=~8u;}
                if(choose && cmd[1].controls_enabled && !(g->players[1].motion.movement.flags&8)){
                    int available=(g->players[1].inventory.weapons&(1u<<(choose-1))) && g->players[1].inventory.ammo[choose-1];
                    CHECK(ssa_native_game_select_weapon(single,choose)==!!available);
                }
                if(tick==350){g->frame_game.flags|=1;hash=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==hash);g->frame_game.flags&=~1u;
                    cmd[c->player_count-1].weapon=11;denied(g,cmd,tick);cmd[c->player_count-1].weapon=0;
                    if(c->player_count==2)cmd[1].weapon=choose;}
                CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==1 && ssa_native_game_tick(single)==1);++steps;
                if(memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof untouched) || target->object.y!=single->weapon.object.y)
                    fprintf(stderr,"map%u observer%u tick%u choice%u current%u/%u requested%u/%u y%d/%d flags%x/%x\n",map,observer,tick,choose,target->player->weapon.current,single->gameplay.weapon.current,target->player->weapon.requested,single->gameplay.weapon.requested,target->object.y,single->weapon.object.y,target->player->weapon.flags,single->gameplay.weapon.flags);
                CHECK(g->coop_weapon_controls==1 && !memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof untouched));
                CHECK(target->player->weapon.current==single->gameplay.weapon.current && target->player->weapon.requested==single->gameplay.weapon.requested);
                CHECK((target->player->weapon.flags&~0x20000u)==(single->gameplay.weapon.flags&~0x20000u));
                CHECK(target->object.y==single->weapon.object.y && target->object.animation==single->weapon.object.animation && target->object.frame_index==single->weapon.object.frame_index && target->object.elapsed==single->weapon.object.elapsed && target->object.done==single->weapon.object.done);
                CHECK(g->pickup.game.collected==single->pickup.game.collected && !g->score && !g->sound_serial && !target->shot_serial);
                for(unsigned i=0;i<c->player_count;++i)if(i!=1)CHECK(!memcmp(&untouched,&g->players[i].inventory,sizeof untouched));
                hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==35 || tick==719 || tick==799){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            if(map)CHECK(g->pickup.game.collected==1 && (g->players[1].inventory.weapons&512));
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,0,rom,rn,NULL)==1);
        SsaNativeGame *owned=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;cmd[i].weapon=(i%10)+1;}
        CHECK(ssa_coop_session_step(session,1,0,cmd,c->player_count)==1 && owned->coop_weapon_controls==1);
        for(unsigned i=0;i<c->player_count;++i){SsaWeaponRuntime *w=i?&owned->remote_weapons[i]:&owned->weapon;CHECK(w->player->weapon.requested==cmd[i].weapon);cmd[i].weapon=0;}
        owned->custom.architecture=0;memset(owned->custom.surfaces,0,sizeof owned->custom.surfaces);owned->map.data[owned->map.sectors+10]=255;
        CHECK(ssa_coop_session_step(session,1,1,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL);
        CHECK(ssa_coop_session_retry(session,1,2,NULL)==1);owned=ssa_coop_session_game(session);CHECK(!owned->coop_weapon_controls && !owned->frame_game.counter);
        cmd[1].weapon=2;uint32_t hash=state(owned);CHECK(ssa_coop_session_step(session,1,0,cmd,c->player_count)==-1 && state(owned)==hash);
        CHECK(ssa_coop_session_step(session,2,0,cmd,c->player_count)==1 && owned->coop_weapon_controls && owned->remote_gameplay[1].weapon.requested==2);
        CHECK(ssa_coop_session_close(&session)==1);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op weapon selection: %u observer/map views, %u single-player baseline steps, direct IDs, repeated/reversed switches, 22 selection/pickup priority cases, unavailable/disabled/view gates, untouched teammates, atomic pause/rejection, three simultaneous team/fatal/retry cases, no attacks and Original/Software/Vulkan\n",views,steps);return 0;
}
