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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop knockback line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *readfile(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024);rewind(f);p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
static void bytes(uint32_t *h,const void *p,size_t n){const uint8_t *b=p;while(n--){*h^=*b++;*h*=16777619u;}}
static uint32_t state(SsaNativeGame *g){uint32_t h=ssa_native_game_arena_checksum(g);
#define H(v) bytes(&h,&(v),sizeof(v))
    H(g->pickup.game.collected);H(g->custom.activated);H(g->custom.armed_at);H(g->lava_ticks);H(g->custom.ticks);H(g->custom.events_fired);H(g->custom.event_armed);H(g->custom.mover_wait);H(g->custom.unlocked_movers);H(g->custom.switches_on);
    H(g->coop_teleport_cooldowns);H(g->frame_game);H(g->decoration_ticks);bytes(&h,g->map.data,g->map.size);
    for(unsigned i=0;i<g->player_count;++i){SsaPlayerRuntime *r=i==g->local_player?&g->player:&g->remote_players[i];SsaPlayerSpawn *p=&g->players[i];
        H(p->motion);H(p->vertical);H(p->inventory);H(p->entity.body);H(r->camera);H(r->jump);H(r->pose);H(r->frame.timer);H(r->contact_impulse);}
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
int main(int argc,PathChar **argv){size_t rn,n;unsigned views=0,steps=0,hits=0,releases=0;uint32_t expected[1100];
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*single=calloc(1,sizeof(*single));SsaPcRenderer renderer={0};
    CHECK(argc==5 && c && g && single);uint8_t *rom=readfile(argv[1],&rn);CHECK(rn==0x800000 && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            SsaCoopMoveCommand cmd[16]={0};CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);
            CHECK(ssa_native_game_init_room(single,rom,rn,c->campaign.maps[map],c->campaign.map_sizes[map])==1);
            CHECK(g->custom.count==2);unsigned type=g->definitions.thing[g->custom.actors[0].type].type;CHECK(type==0xce);
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            int tx=1880;
            place(g,1,offset+tx,offset+512,0);place(single,0,offset+tx,offset+512,0);
            unsigned slot=g->custom.first_slot;SsaScriptActor *a=&g->spawn.actors[slot],*b=&single->spawn.actors[single->custom.first_slot];
            uint32_t before=state(g);CHECK(ssa_coop_preview_move(g,0,cmd,c->player_count)==-1 && state(g)==before);
#define DENY(v,n) do{unsigned saved=(v);(v)=(n);denied(g,cmd,0);(v)=saved;}while(0)
            DENY(g->custom.actors[0].kills,65);DENY(g->custom.actors[0].reserved,1);DENY(g->custom.actors[1].type,15);
            DENY(a->script.trigger,256);DENY(a->parameter34,1);DENY(g->enemies.updating,1);DENY(g->projectiles.updating,1);
#undef DENY
            unsigned contacted=0,released=0;
            for(unsigned tick=0;tick<1100;++tick){
                /* Enemy phases straddle player movement in the two schedulers.
                 * Reset both targets before each step to compare the original
                 * controller/contact math independently of impulse consumption. */
                place(g,1,offset+1880,offset+512,0);place(single,0,offset+1880,offset+512,0);
                g->players[1].motion.movement.impulse=0;single->players[0].motion.movement.impulse=0;
                g->combat.players[1]->contact_impulse=0;
                if(tick==4){cmd[c->player_count-1].keys=1;denied(g,cmd,tick);cmd[c->player_count-1].keys=0;
                    if(!map){g->enemies.controllers[slot].updating=1;denied(g,cmd,tick);g->enemies.controllers[slot].updating=0;}
                    g->frame_game.flags|=1;before=state(g);CHECK(ssa_coop_preview_traverse(g,tick,cmd,c->player_count)==0 && state(g)==before);g->frame_game.flags&=~1u;}
                /* Keep the stationary baseline alive through repeated native
                 * contact; fatal attempts are tested separately below. */
                g->players[1].inventory.health=g->players[1].entity_health=200;
                single->players[0].inventory.health=single->players[0].entity_health=200;
                if(tick==400 || tick==600){unsigned amount=tick==400?1:1000;
                    CHECK(a->owned && a->activation.health>0);
                    CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[1].entity,NULL,amount,&g->combat_ops)==0);
                    unsigned credit=single->damage.credit_player;single->damage.credit_player=1;
                    CHECK(ssa_combat_runtime_damage(&single->combat,&b->entity,&single->players[0].entity,NULL,amount,&single->combat_ops)==0);
                    single->damage.credit_player=credit;
                }
                SsaEntity *projection=g->enemies.game.player;int32_t px=g->enemies.game.player_x,py=g->enemies.game.player_y;
                uint32_t *walk=g->enemies.walk_count;
                int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                if(result!=1)fprintf(stderr,"melee type%x map%u obs%u tick%u result%d error%u state%u active%u owned%u flags%x\n",type,map,observer,tick,result,g->error_line,a->activation.state,g->enemies.active[slot],a->owned,a->entity.body.flags);
                CHECK(result==1 && ssa_native_game_tick(single)==1);++steps;
                CHECK(g->enemies.game.player==projection && g->enemies.game.player_x==px && g->enemies.game.player_y==py && g->enemies.walk_count==walk);
                compare(a,b,tick);
                if(map)compare(&g->spawn.actors[slot+1],&single->spawn.actors[single->custom.first_slot+1],tick);
                CHECK(g->players[1].inventory.health==single->players[0].inventory.health && g->players[1].inventory.stat_c4==single->players[0].inventory.stat_c4);
                CHECK(!g->sound_serial && g->score==single->score && !memcmp(g->damage.enemy_kills,single->damage.enemy_kills,sizeof g->damage.enemy_kills));
                if(tick>120 && tick<600 && g->players[1].inventory.health<200){contacted=1;++hits;}
                if(g->players[1].inventory.health<200)CHECK(g->players[1].motion.movement.impulse>0 || map);
                if(!a->owned && !released){released=1;++releases;CHECK(!g->enemies.active[slot]);}
                uint32_t hash=state(g);if(observer)CHECK(hash==expected[tick]);else expected[tick]=hash;
                if(tick==150 || tick==1099){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==hash);}
            }
            CHECK(contacted && released && g->score>0);
            CHECK(g->custom.defeated[0]==1 && !g->enemies.game.loop_source);

            ssa_native_game_free(g);ssa_native_game_free(single);++views;
        }
        /* Every living teammate blocks dormant enemy activation strictly inside
         *128 units; clearing just one player is insufficient. Equality admits. */
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,map,observer,g,rom,rn)==1);SsaCoopMoveCommand cmd[16]={0};
            for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
            unsigned index=map?1:0,last=c->player_count-1;
            const SsaCustomActor *source=&g->custom.actors[index];int x=source->x,y=source->y;
            place(g,0,x-127,y,0);place(g,last,x+127,y,0);
            CHECK(ssa_coop_preview_traverse(g,0,cmd,c->player_count)==1 && !g->custom.activated[index]);
            CHECK(g->custom.armed_at[index]==1);
            place(g,last,x+128,y,0);
            CHECK(ssa_coop_preview_traverse(g,1,cmd,c->player_count)==1 && !g->custom.activated[index]);
            place(g,0,x-128,y,0);
            CHECK(ssa_coop_preview_traverse(g,2,cmd,c->player_count)==1 && g->custom.activated[index]);
            CHECK(g->custom.armed_at[index]==1 && g->spawn.actors[g->custom.first_slot+index].activation.state==1);
            ssa_native_game_free(g);
        }
        /* Controlled contact must reach fatal status; retry creates a fresh
         * unbound controller, without weapon fire or an injected death. */
        /* The nearest pursuit target is behind CE, but its existing waypoint
         * leads into a different teammate. Both damage and impulse must hit
         * the contact body, independent of the rendering observer. */
        for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1);SsaCoopMoveCommand commands[16]={0};
            for(unsigned i=0;i<c->player_count;++i)commands[i].controls_enabled=1;
            CHECK(ssa_coop_preview_traverse(g,0,commands,c->player_count)==1);
            unsigned slot=g->custom.first_slot;SsaScriptActor *actor=&g->spawn.actors[slot];
            SsaEnemyNavigation *nav=&g->enemies.navigation[slot];
            int x=actor->entity.body.x/65536,y=actor->entity.body.y/65536;
            int gap=(actor->entity.radius+g->players[1].entity.radius)/65536;
            place(g,0,x-gap,y,0);place(g,1,x+gap+1,y,0);
            actor->activation.facing=(uint8_t)(ssa_direction(&g->math,-1,0)>>8);
            nav->phase=1;nav->waypoint_x=(uint16_t)(x+500);nav->waypoint_y=(uint16_t)y;
            int health=g->players[0].inventory.health,armor=g->players[0].inventory.stat_c4;
            CHECK(ssa_coop_preview_traverse(g,1,commands,c->player_count)==1);
            CHECK(g->players[0].inventory.health==health && g->players[0].inventory.stat_c4==armor && !g->players[0].motion.movement.impulse);
            CHECK(g->players[1].inventory.health<health && g->players[1].motion.movement.impulse>0);
            CHECK(g->combat.players[1]->contact_impulse==1);
            CHECK(!g->enemies.game.prion_targets && g->enemies.game.contact_player_knockback==1);
            int32_t impulse=g->players[1].motion.movement.impulse,px=g->players[1].motion.x;
            uint32_t before=state(g);g->frame_game.flags|=1;uint32_t paused=state(g);
            CHECK(ssa_coop_preview_traverse(g,2,commands,c->player_count)==0 && state(g)==paused);
            g->frame_game.flags&=~1u;CHECK(state(g)==before);
            commands[c->player_count-1].keys=1;denied(g,commands,2);commands[c->player_count-1].keys=0;
            g->combat.players[1]->contact_impulse=2;denied(g,commands,2);g->combat.players[1]->contact_impulse=1;
            CHECK(g->players[1].motion.movement.impulse==impulse);
            CHECK(ssa_coop_preview_traverse(g,2,commands,c->player_count)==1);
            CHECK(g->players[1].motion.x>px && g->players[1].motion.movement.impulse<impulse);
            CHECK(g->combat.players[1]->contact_impulse==1);
            /* A real peer push still wins and clears the enemy tag. Its
             * impulse must reset next tick when that peer moves away. */
            place(g,0,offset+2260,offset+512,0);place(g,1,offset+2300,offset+512,0);
            CHECK(ssa_coop_preview_traverse(g,3,commands,c->player_count)==1);
            CHECK(!g->combat.players[1]->contact_impulse && g->players[1].motion.movement.impulse>0);
            place(g,0,offset+128,offset+128,0);
            CHECK(ssa_coop_preview_traverse(g,4,commands,c->player_count)==1);
            CHECK(!g->combat.players[1]->contact_impulse && !g->players[1].motion.movement.impulse);
            ssa_native_game_free(g);
        }
        SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,c->player_count-1,rom,rn,NULL)==1);
        SsaNativeGame *owned=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};
        for(unsigned i=0;i<c->player_count;++i)cmd[i].controls_enabled=1;
        cmd[c->player_count-1].weapon=3;
        CHECK(ssa_coop_session_step(session,1,0,cmd,c->player_count)==1);
        unsigned slot=owned->custom.first_slot;SsaScriptActor *actor=&owned->spawn.actors[slot];
        int x=actor->entity.body.x/65536,y=actor->entity.body.y/65536;
        int gap=(actor->entity.radius+owned->players[1].entity.radius)/65536;
        place(owned,0,x-gap,y,0);place(owned,1,x+gap+1,y,0);
        actor->activation.facing=(uint8_t)(ssa_direction(&owned->math,-1,0)>>8);
        owned->enemies.navigation[slot].phase=1;
        owned->enemies.navigation[slot].waypoint_x=(uint16_t)(x+500);
        owned->enemies.navigation[slot].waypoint_y=(uint16_t)y;
        owned->players[1].inventory.health=owned->players[1].entity_health=1;
        owned->players[1].inventory.stat_c4=owned->players[1].inventory.stat_c6=0;
        unsigned tick=2;int result=ssa_coop_session_step(session,1,1,cmd,c->player_count);
        CHECK(result==SSA_COOP_TRAVERSE_FATAL && owned->players[1].inventory.health<=0);
        CHECK(ssa_coop_session_step(session,1,tick,cmd,c->player_count)==-1);
        CHECK(ssa_coop_session_retry(session,1,tick,NULL)==1);owned=ssa_coop_session_game(session);
        CHECK(!owned->enemies.active[owned->custom.first_slot] && owned->players[1].inventory.health==123);
        for(unsigned i=0;i<c->player_count;++i)CHECK(!owned->combat.players[i]->contact_impulse && !owned->players[i].motion.movement.impulse);
        CHECK(ssa_coop_session_close(&session)==1);ssa_coop_preview_free(c);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(g);free(single);free(c);free(rom);
    printf("PASS co-op original CE knockback: %u observer/map views, %u single-player baseline steps, %u contact damage ticks, %u corpse releases, 22 contact-vs-pursuit/impulse/peer-priority cases, 3 controlled-contact fatal/retry cases, mixed CD dispatch, pause/rejection and Original/Software/Vulkan\n",views,steps,hits,releases);return 0;
}
