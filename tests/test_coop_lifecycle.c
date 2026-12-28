#define SSA_COOP_SELECTION_MAIN ssa_selection_unused
#include "test_coop_selection.c"
#include "../src/coop_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop lifecycle line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static SsaPlayerGameplay *gp(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->gameplay:&g->remote_gameplay[i];}
static uint32_t life_hash(SsaNativeGame *g){uint32_t h=state(g);for(unsigned i=0;i<g->player_count;++i)bytes(&h,&gp(g,i)->lifecycle.death_ticks,sizeof(uint16_t));return h;}
static void fatal_floor(SsaNativeGame *g){g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);g->map.data[g->map.sectors+10]=255;}
static unsigned views,steps,respawns,guards,wipes,advances,combat_deaths;
static void combat_case(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,0,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};unsigned count=g->player_count;int offset=g->plan.player_starts[0].x-128;
    CHECK(ssa_coop_session_lifecycle_start(session,1,0)==1);
    for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;
    place(g,1,offset+1880,offset+512,49152);g->players[1].inventory.health=g->players[1].entity_health=1;
    unsigned tick=0;for(;tick<1500 && g->players[1].inventory.health>0;++tick)CHECK(ssa_coop_session_step(session,2,tick,cmd,count)==1);
    CHECK(tick<1500 && !g->players[1].inventory.health && !g->error_line);g->damage.god_mode=1;
    unsigned deaths=0;for(unsigned j=0;j<340;++j,++tick){CHECK(ssa_coop_session_step(session,2,tick,cmd,count)==1);deaths+=!g->players[1].inventory.health;}
    CHECK(deaths==340 && gp(g,1)->lifecycle.death_ticks==301 && ssa_coop_session_respawn(session,2,tick,1)==1);
    CHECK(ssa_coop_session_step(session,3,tick,cmd,count)==1 && ssa_coop_session_close(&session)==1);++combat_deaths;
}
int main(int argc,PathChar **argv){CHECK(argc>=5);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<5;++file){uint8_t *data=readfile(argv[file],&n);SsaCoopPreview *preview=calloc(1,sizeof(*preview));CHECK(preview && ssa_coop_preview_load(preview,data,n)==1);int offset=preview->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<preview->player_count;++observer){
            SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,map,observer,rom,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(session);unsigned count=g->player_count,victim=count-1;SsaInventory entry=g->players[victim].inventory;entry.health=100;entry.ammo[2]=17;entry.weapons=7;
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;place(g,i,offset+1280+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
            CHECK(ssa_coop_session_lifecycle_start(session,1,0)==1 && ssa_coop_session_lifecycle_start(session,2,0)==1);
            CHECK(ssa_coop_session_step(session,1,0,cmd,count)==-1);++guards;
            place(g,victim,offset+128,offset+128,0);fatal_floor(g);g->score=12345;
            CHECK(ssa_coop_session_step(session,2,0,cmd,count)==1 && !g->players[victim].inventory.health);++steps;
            SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1 && info.status==SSA_COOP_SESSION_ACTIVE && info.player_lifecycle);
            uint32_t h=life_hash(g);CHECK(ssa_coop_session_respawn(session,2,1,victim)==0 && life_hash(g)==h);++guards;
            /* Dead commands remain syntax-checked but cannot act or latch fire. */
            cmd[victim].fire_held=cmd[victim].fire_pressed=1;cmd[victim].weapon=7;cmd[victim].keys=0x103f0;cmd[victim].jump_down=1;cmd[victim].yaw_delta=100;
            for(unsigned tick=1;tick<=650;++tick){
                if(tick==2){SsaEntity *item=&g->spawn.actors[g->custom.first_slot].entity;
                    CHECK(ssa_world_remove(&g->world,item)==1);item->body.x=g->players[victim].entity.body.x;item->body.y=g->players[victim].entity.body.y;CHECK(ssa_world_insert(&g->world,item)==1);}
                if(tick==2 || tick==301 || tick==600){h=life_hash(g);cmd[count-1].weapon=11;CHECK(ssa_coop_session_step(session,2,tick,cmd,count)==-1 && life_hash(g)==h);cmd[count-1].weapon=7;++guards;
                    g->frame_game.flags|=1;h=life_hash(g);CHECK(ssa_coop_session_step(session,2,tick,cmd,count)==0 && life_hash(g)==h);g->frame_game.flags&=~1u;++guards;}
                int result=ssa_coop_session_step(session,2,tick,cmd,count);if(result!=1)fprintf(stderr,"tick%u health%d dead%x life%u flags%x error%u\n",tick,g->players[victim].inventory.health,g->players[victim].motion.movement.flags,gp(g,victim)->lifecycle.death_ticks,g->players[victim].entity.body.flags,g->error_line);
                CHECK(result==1);++steps;
                CHECK(!g->players[victim].inventory.health && !g->coop_prion_controls && !g->coop_weapon_attacks && g->score==12345);
                CHECK(g->spawn.actors[g->custom.first_slot].owned && !g->pickup.game.collected);
                CHECK(gp(g,victim)->lifecycle.death_ticks==(tick<301?tick:301));
            }
            CHECK((g->players[victim].motion.movement.flags&0x10) && (g->players[victim].entity.body.flags&0x20));
            h=life_hash(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
            renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
            CHECK(life_hash(g)==h);
            CHECK(ssa_coop_session_respawn(session,1,651,victim)==-1 && life_hash(g)==h);++guards;
            g->frame_game.flags|=1;h=life_hash(g);
            CHECK(ssa_coop_session_respawn(session,2,651,victim)==0 && life_hash(g)==h);g->frame_game.flags&=~1u;++guards;
            g->players[victim].inventory.ammo[2]=17;g->players[victim].inventory.weapons=7;
            unsigned selected=3;
            if(map){SsaInventory *v=&g->players[victim].inventory;v->ammo[2]=0;v->pending_count=2;v->pending_weapons[0]=6;v->pending_weapons[1]=4;
                entry=*v;SsaWeaponControl control={0};control.current=control.requested=2;
                CHECK(ssa_weapon_update_pc(&entry,&control,&g->inventory_rules,1)==0);control.flags=0;CHECK(ssa_weapon_update_pc(&entry,&control,&g->inventory_rules,1)==0);
                selected=control.requested;entry.health=100;entry.stat_c4=entry.stat_c6=0;memset(entry.pending_weapons,0,sizeof entry.pending_weapons);}
            /* A living teammate blocks the authored start; no displacement. */
            SsaSpawnMarker start=preview->starts[map][victim];place(g,0,start.x,start.y,0);h=life_hash(g);
            CHECK(ssa_coop_session_respawn(session,2,651,victim)==0 && life_hash(g)==h);++guards;
            place(g,0,offset+1700,offset+900,0);g->map.data[g->map.sectors+10]=8;memset(&cmd[victim],0,sizeof cmd[victim]);cmd[victim].controls_enabled=1;
            unsigned sector=(unsigned)ssa_map_sector(&g->map,start.x*65536,start.y*65536);uint8_t *ceiling=g->map.data+g->map.sectors+20*sector+2;uint8_t saved_ceiling[2]={ceiling[0],ceiling[1]};
            ceiling[0]=99;ceiling[1]=0;h=life_hash(g);CHECK(ssa_coop_session_respawn(session,2,651,victim)==0 && life_hash(g)==h);memcpy(ceiling,saved_ceiling,2);
            SsaEntity *item=&g->spawn.actors[g->custom.first_slot].entity;CHECK(ssa_world_remove(&g->world,item)==1);item->body.x=start.x*65536;item->body.y=start.y*65536;CHECK(ssa_world_insert(&g->world,item)==1);
            SsaInventory teammates[16];for(unsigned i=0;i<count;++i)teammates[i]=g->players[i].inventory;
            CHECK(ssa_coop_session_respawn(session,2,651,victim)==1);++respawns;
            CHECK(g->players[victim].entity.body.x==start.x*65536 && g->players[victim].entity.body.y==start.y*65536 &&
                  !memcmp(&g->players[victim].inventory,&entry,sizeof entry) && !gp(g,victim)->lifecycle.death_ticks && g->score==12345 && ssa_coop_lifecycle_valid(g,victim));
            CHECK(gp(g,victim)->weapon.current==selected && g->spawn.actors[g->custom.first_slot].owned && !g->pickup.game.collected);
            for(unsigned i=0;i<count;++i)if(i!=victim)CHECK(!memcmp(&g->players[i].inventory,&teammates[i],sizeof(SsaInventory)));
            CHECK(ssa_coop_session_step(session,2,651,cmd,count)==-1 && ssa_coop_session_step(session,3,651,cmd,count)==1);++steps;
            /* First death stays nonfatal, then last living death latches a wipe. */
            fatal_floor(g);for(unsigned i=0;i<count;++i)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);
            CHECK(ssa_coop_session_step(session,3,652,cmd,count)==SSA_COOP_TRAVERSE_FATAL);++wipes;
            h=life_hash(g);CHECK(ssa_coop_preview_traverse(g,653,cmd,count)==-1 && life_hash(g)==h);++guards;
            CHECK(ssa_coop_session_respawn(session,3,653,victim)==-1 && ssa_coop_session_step(session,3,653,cmd,count)==-1);
            CHECK(ssa_coop_session_retry(session,3,653,NULL)==1);g=ssa_coop_session_game(session);
            CHECK(g->coop_player_lifecycle && !gp(g,victim)->lifecycle.death_ticks && ssa_coop_session_step(session,4,0,cmd,count)==1);
            if(!map){place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(session,4,1,cmd,count)==1 && ssa_coop_session_at_exit(session));
                CHECK(ssa_coop_session_advance(session,4,2,NULL)==1);g=ssa_coop_session_game(session);
                CHECK(g->coop_player_lifecycle && ssa_coop_session_step(session,5,0,cmd,count)==1);++advances;}
            CHECK(ssa_coop_session_close(&session)==1);++views;
        }
        ssa_coop_preview_free(preview);free(preview);free(data);
    }
    for(int file=5;file<argc;++file){uint8_t *data=readfile(argv[file],&n);combat_case(data,n,rom,rn);free(data);}
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(rom);printf("PASS co-op lifecycle: %u views, %u survivor steps, %u respawns, %u guards, %u wipes/retries, %u advances, %u combat deaths\n",views,steps,respawns,guards,wipes,advances,combat_deaths);return 0;
}
