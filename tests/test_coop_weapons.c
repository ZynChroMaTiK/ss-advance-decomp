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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop weapons line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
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
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0;uint32_t expected[740];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            SsaInventory initial=g->players[0].inventory;SsaWeaponRuntime *target=observer==1?&g->weapon:&g->remote_weapons[1];
            SsaWeaponRuntime *last=observer==c->player_count-1?&g->weapon:&g->remote_weapons[c->player_count-1];
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
#define DENY(v,n) do{unsigned saved=(v);(v)=(n);denied(g,cmd,0);(v)=saved;}while(0)
            DENY(cmd[c->player_count-1].keys,1);DENY(last->fire_pending_weapon,3);DENY(last->controller.held,1);
            DENY(last->player->weapon.flags,0x400);DENY(last->player->weapon.requested,11);DENY(last->double_colt,1);
            DENY(g->players[c->player_count-1].inventory.pending_count,11);DENY(g->custom.actors[0].type,30);DENY(g->custom.actors[0].type,48);
#undef DENY
            g->players[c->player_count-1].inventory.pending_count=1;g->players[c->player_count-1].inventory.pending_weapons[0]=3;
            denied(g,cmd,0);g->players[c->player_count-1].inventory=initial; /* Ten remaining items already exhaust capacity. */
            SsaInventory dry=initial;dry.ammo[0]=999; /* Original HUD unlimited-ammo normalization. */
            for(unsigned tick=0;tick<740;++tick){
                if(tick>=10 && tick<710 && (tick-10)%70==0 && (!map || tick==10)){
                    unsigned item=map?0:(tick-10)/70;const SsaCustomActor *a=&g->custom.actors[item];
                    place(g,1,a->x,a->y,0);place(single,0,a->x,a->y,0);
                }
                unsigned active=map?(tick>=10 && tick<90):(tick>=10 && tick<710 && (tick-10)%70<2);
                cmd[1].keys=active?(map && (tick&1)?0x80:0x40):0;
                CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'W',cmd[1].keys==0x40,0)==1);
                CHECK(ssa_pc_input_runtime_key(&single->input_runtime,'S',cmd[1].keys==0x80,0)==1);
                if(tick==10){cmd[c->player_count-1].keys|=1;denied(g,cmd,tick);cmd[c->player_count-1].keys&=~1u;
                    g->frame_game.flags|=1;uint32_t hash=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==hash);g->frame_game.flags&=~1u;}
                int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                if(result!=1)fprintf(stderr,"map%u observer%u tick%u result%d error%u flags%x pending%u\n",map,observer,tick,result,g->error_line,target->player->weapon.flags,g->players[1].inventory.pending_count);
                CHECK(result==1 && ssa_native_game_tick(single)==1);++steps;
                if(memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof initial))fprintf(stderr,"inventory map%u obs%u tick%u collected%u/%u owned%x/%x pending%u/%u\n",map,observer,tick,g->pickup.game.collected,single->pickup.game.collected,g->players[1].inventory.weapons,single->players[0].inventory.weapons,g->players[1].inventory.pending_count,single->players[0].inventory.pending_count);
                if(memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof initial))for(unsigned j=0;j<sizeof initial;++j){const unsigned char *a=(void *)&g->players[1].inventory,*b=(void *)&single->players[0].inventory;if(a[j]!=b[j])fprintf(stderr,"inventory byte%u %u/%u\n",j,a[j],b[j]);}
                CHECK(!memcmp(&g->players[1].inventory,&single->players[0].inventory,sizeof initial));
                CHECK(target->player->weapon.current==single->gameplay.weapon.current && target->player->weapon.requested==single->gameplay.weapon.requested);
                CHECK((target->player->weapon.flags&~0x20000u)==(single->gameplay.weapon.flags&~0x20000u));
                CHECK(target->object.y==single->weapon.object.y && target->object.animation==single->weapon.object.animation && target->object.frame_index==single->weapon.object.frame_index && target->object.elapsed==single->weapon.object.elapsed && target->object.done==single->weapon.object.done);
                CHECK(g->pickup.game.collected==single->pickup.game.collected && !g->score && !g->sound_serial && !target->shot_serial);
                for(unsigned i=0;i<c->player_count;++i)if(i!=1)CHECK(!memcmp(&dry,&g->players[i].inventory,sizeof dry));
                uint32_t hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==30 || tick==739){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            CHECK(g->pickup.game.collected==10 && g->players[1].inventory.weapons==1023 && !g->players[1].inventory.pending_count);
            CHECK(target->player->weapon.current==8 && target->object.y==0x5000);
            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        /* Fatal boundary while weapon acquisition is still queued: explicit
         * retry must discard the queue/equip state and restore every pickup. */
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,1,0,rom,rn,NULL)==1);
        SsaNativeGame *owned=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
        SsaInventory initial=owned->players[1].inventory;
        const SsaCustomActor *item=&owned->custom.actors[0];place(owned,1,item->x,item->y,0);cmd[1].keys=0x40;
        unsigned tick=0;
        do{cmd[1].keys=(tick&1)?0x80:0x40;
            CHECK(ssa_coop_session_step(session,1,tick,cmd,c->player_count)==1);++tick;
        }while(tick<90 && (owned->pickup.game.collected<2 || !owned->players[1].inventory.pending_count));
        CHECK(owned->pickup.game.collected>=2 && owned->players[1].inventory.pending_count);
        /* Test-only legacy void mutation, never an authoring/reload feature. */
        owned->custom.architecture=0;memset(owned->custom.surfaces,0,sizeof owned->custom.surfaces);
        owned->map.data[owned->map.sectors+20*owned->players[1].entity.sector+10]=255;cmd[1].keys=0;
        CHECK(ssa_coop_session_step(session,1,tick,cmd,c->player_count)==SSA_COOP_TRAVERSE_FATAL);++tick;
        CHECK(owned->players[1].inventory.health<=0 && owned->frame_game.counter==tick && !owned->error_line);
        uint32_t hash=state(owned);CHECK(ssa_coop_session_step(session,1,tick,cmd,c->player_count)==-1 && state(owned)==hash);
        CHECK(ssa_coop_session_retry(session,1,tick,NULL)==1);owned=ssa_coop_session_game(session);
        CHECK(!owned->pickup.game.collected && !memcmp(&initial,&owned->players[1].inventory,sizeof initial));
        for(unsigned i=0;i<10;++i)CHECK(owned->spawn.actors[owned->custom.first_slot+i].owned && !owned->custom.activated[i]);
        item=&owned->custom.actors[0];place(owned,1,item->x,item->y,0);cmd[1].keys=0x40;
        CHECK(ssa_coop_session_step(session,2,0,cmd,c->player_count)==1 && owned->pickup.game.collected>0);
        CHECK(ssa_coop_session_close(&session)==1);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op weapon pickups: %u observer/map views, %u single-player baseline steps, nine original weapons, duplicate ammo, bounded ten-item burst/LIFO queue, original acquire/equip timing, three fatal/retry/restock cases, stale-fire/pause rejection, no attacks and Original/Software/Vulkan\n",views,steps);return 0;
}
