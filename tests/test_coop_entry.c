#include "ssa/coop_preview.h"
#include "ssa/room_preview.h"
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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop entry line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void spawn_rollback(const SsaCoopPreview *c){SsaRoomPreview *r=calloc(1,sizeof(*r));SsaWorld world={0};SsaPlayerSpawn players[2]={0};SsaEntity blocker={0};SsaSpawnPlan plan={0};SsaSpawnMarker starts[2];
    CHECK(r && ssa_room_preview_load(r,c->campaign.maps[0],c->campaign.map_sizes[0])==1 && ssa_world_init(&world,&r->map,8));
    memcpy(starts,c->starts[0],sizeof starts);plan.map=&r->map;plan.player_starts=starts;plan.player_count=2;
    blocker.type=0xd9;blocker.radius=32*65536;blocker.body.height=100*65536;blocker.body.flags=2;
    blocker.body.x=starts[1].x*65536;blocker.body.y=starts[1].y*65536;blocker.body.z=starts[1].z*65536;blocker.sector=blocker.leaf=-1;blocker.cell=SIZE_MAX;
    CHECK(ssa_world_insert(&world,&blocker));
    CHECK(!ssa_players_spawn_coop_entry(players,&world,&plan,2,0) && world.entity_count==1 && !players[0].entity.owner && !players[1].entity.owner);
    CHECK(!memcmp(starts,c->starts[0],sizeof starts) && ssa_world_remove(&world,&blocker));
    CHECK(ssa_players_spawn_coop_entry(players,&world,&plan,2,1) && world.entity_count==2);
    for(unsigned i=0;i<2;++i){CHECK(players[i].motion.x==starts[i].x*65536 && players[i].motion.y==starts[i].y*65536);CHECK(ssa_world_remove(&world,&players[i].entity));}
    ssa_world_free(&world);ssa_room_preview_free(r);free(r);
}
static void entry(const SsaCoopPreview *c,unsigned map,unsigned observer,SsaNativeGame *g,const uint8_t *rom,size_t rn){
    int result=ssa_coop_preview_build_entry(c,map,observer,g,rom,rn);
    if(result!=1)fprintf(stderr,"entry construction result %d error %u\n",result,g->error_line);CHECK(result==1);
    CHECK(g->loaded && g->coop_entry && g->room_preview && !g->arena_mode && g->player_count==c->player_count && g->local_player==observer);
    CHECK(!g->frame_game.counter && !g->decoration_ticks && !g->damage.kill_limit && !g->damage.arena_mode && !g->combat.arena_authority);
    CHECK(g->hud_suppressed && !g->reload_map && !g->finished && !g->error_line && g->custom.count==2 && g->custom.activated[0]==0);
    CHECK(!c->campaign.active && !c->campaign.has_entry && !c->campaign.index && !c->campaign.complete);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerSpawn *p=&g->players[i];SsaPlayerRuntime *r=i==observer?&g->player:&g->remote_players[i];
        SsaPlayerGameplay *gp=i==observer?&g->gameplay:&g->remote_gameplay[i];SsaWeaponRuntime *w=i==observer?&g->weapon:&g->remote_weapons[i];
        CHECK(p->active && p->entity.owner==&g->world && p->entity.player_index==i && p->entity.type==0xc9+(i&3) && p->entity.body.flags==0x1a);
        CHECK(p->motion.x==c->starts[map][i].x*65536 && p->motion.y==c->starts[map][i].y*65536 && p->motion.z==c->starts[map][i].z*65536);
        CHECK(p->motion.movement.heading==c->starts[map][i].heading*256 && p->entity.body.x==p->motion.x && p->entity.body.y==p->motion.y);
        CHECK(r->player==p && gp->runtime==r && w->player==gp && g->combat.players[i]==r && g->game.weapons[i]==w);
        CHECK(!r->arena_mode && !gp->life_game.arena_mode && !g->frags[i] && !g->deaths[i]);
        CHECK(p->inventory.health==(map?100:137) && p->inventory.stat_c4==(map?0:41));
        CHECK(p->inventory.weapons==(map?1:7) && gp->weapon.current==(map?1:3) && gp->weapon.requested==gp->weapon.current);
        if(!map)CHECK(p->inventory.ammo[2]==17 && p->entity_health==137);
    }
    uint32_t before=ssa_native_game_arena_checksum(g);SsaNativeCarry carry={0};
    SsaCoopMoveCommand commands[SSA_MAX_PLAYERS]={0};
    CHECK(ssa_coop_preview_move(g,0,commands,g->player_count)==-1); /* Authored actors need real campaign simulation. */
    CHECK(ssa_native_game_tick(g)==-1 && ssa_native_game_step(g)==-1 && ssa_native_game_arena_rules(g,0)==-1);
    CHECK(ssa_native_game_carry_capture(&carry,g)==-1 && ssa_native_game_carry_apply(g,&carry)==-1);
    CHECK(ssa_native_game_reload_art(g,c->campaign.maps[map],c->campaign.map_sizes[map])==-1);
    SsaCampaignPreview *route=malloc(sizeof(*route));CHECK(route);*route=c->campaign;route->active=g;route->index=map;
    CHECK(ssa_campaign_preview_checkpoint(route,g)==-1 && !route->has_entry);
    unsigned old_sector=g->players[0].entity.sector;g->frame_game.counter=1;g->players[0].entity.sector=c->campaign.exits[map];
    CHECK(!ssa_campaign_preview_at_exit(route,g));g->players[0].entity.sector=old_sector;g->frame_game.counter=0;free(route);
    CHECK(ssa_native_game_arena_checksum(g)==before && !g->error_line && !g->frame_game.counter);
}
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0;uint8_t *rom;SsaPcRenderer renderer={0};
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g));SsaNativeGame *reference=calloc(1,sizeof(*reference));SsaNativeCarry normal={0};
    CHECK(argc==5 && c && g && reference);rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *bytes=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,bytes,n)==1);free(bytes);
        spawn_rollback(c);
        if(file==2){uint8_t *bad_rom=calloc(rn,1);CHECK(bad_rom);
            CHECK(ssa_coop_preview_build_entry(c,0,0,g,bad_rom,rn)==-1 && !g->rom && !g->map.data && !g->world.entity_count && !g->coop_entry);free(bad_rom);}
        CHECK(ssa_coop_preview_build_entry(c,2,0,g,rom,rn)==-1 && !g->rom);
        CHECK(ssa_coop_preview_build_entry(c,0,c->player_count,g,rom,rn)==-1 && !g->rom);
        CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn-1)==-1 && !g->rom);
        SsaSpawnMarker saved=c->starts[0][1];c->starts[0][1]=c->starts[0][0];
        CHECK(ssa_coop_preview_build_entry(c,0,0,g,rom,rn)==-1 && !g->rom);c->starts[0][1]=saved;
        for(unsigned map=0;map<2;++map){uint32_t canonical=0;
            CHECK(ssa_native_game_init_room(reference,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(ssa_native_game_carry_capture(&normal,reference)==1 && !reference->coop_entry);
            for(unsigned observer=0;observer<c->player_count;++observer){entry(c,map,observer,g,rom,rn);
                CHECK(!memcmp(&g->players[0].inventory,&reference->players[0].inventory,sizeof(SsaInventory)));
                CHECK(g->map.size==reference->map.size && !memcmp(g->map.data,reference->map.data,g->map.size));
                CHECK(!memcmp(g->preview_palette,reference->preview_palette,sizeof g->preview_palette));
                uint32_t checksum=ssa_native_game_arena_checksum(g);if(observer)CHECK(canonical==checksum);else canonical=checksum;
                CHECK(ssa_native_game_prepare_view(g)==1 && g->pc_camera.x==g->players[observer].motion.x && g->pc_camera.y==g->players[observer].motion.y);
                unsigned player_sources=0;for(unsigned i=0;i<g->spawn.pool.active_count;++i)if(g->sources[i].entity->type>=0xc9 && g->sources[i].entity->type<=0xcc){
                    unsigned id=g->sources[i].entity->player_index;++player_sources;CHECK(!!(g->sources[i].flags&0x80)==(id==observer));}
                CHECK(player_sources==c->player_count && ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                CHECK(ssa_native_game_arena_checksum(g)==canonical && !g->frame_game.counter);++views;
                CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==-1 && ssa_native_game_arena_checksum(g)==canonical);
                ssa_native_game_free(g);CHECK(!g->rom && !g->coop_entry);
            }
            CHECK(ssa_native_game_tick(reference)==1);ssa_native_game_free(reference);
        }
        /* No map/campaign archive borrow survives construction. */
        entry(c,0,0,g,rom,rn);ssa_coop_preview_free(c);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);ssa_native_game_free(g);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(c);free(g);free(reference);free(rom);
    printf("PASS frozen co-op entry: %u canonical observer/map views, exact player slots/loadouts, owned world, Original/Software/Vulkan, unchanged single-player entry/tick, spawn/construction rollback, invalid input and tick/carry/checkpoint/exit/reload isolation\n",views);return 0;
}
