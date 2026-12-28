#define SSA_COOP_RANGED_MAIN ssa_ranged_baseline_unused
#include "test_coop_ranged.c"
#include "../src/coop_internal.h"
#include "ssa/room_preview.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop boss line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned boss_views,boss_steps,boss_summons,boss_releases,boss_guards,boss_retries,boss_cancels,boss_waits,boss_advances;
static int boss_particles(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){
    (void)v;(void)r;(void)x;(void)y;(void)z;CHECK(id==13 || id==14);return 0;
}
static uint32_t boss_hash(SsaNativeGame *g){uint32_t h=ranged_state(g);
    bytes(&h,&g->custom.boss_armed,sizeof g->custom.boss_armed);bytes(&h,g->custom.boss_members,sizeof g->custom.boss_members);
    bytes(&h,&g->spawn.game.boss_phase,sizeof g->spawn.game.boss_phase);bytes(&h,g->level_runtime.script.alive,sizeof g->level_runtime.script.alive);
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        bytes(&h,&a->activation.state,sizeof a->activation.state);bytes(&h,&a->activation.timer,sizeof a->activation.timer);
        bytes(&h,&a->activation.boss_ticks,sizeof a->activation.boss_ticks);}
    return h;
}
static void replenish(SsaNativeGame *g,unsigned player){
    g->players[player].inventory.health=g->players[player].entity_health=200;
    g->players[player].motion.movement.impulse=0;
}
static void damage_progress(SsaNativeGame *g,unsigned player,unsigned tick){
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(g->custom.actors[i].type>16 || !a->owned || !a->activation.state || a->activation.health<=0 || (a->entity.body.flags&1))continue;
        if(i+1==g->custom.boss_actor){if(tick<4600 || g->custom.boss_armed!=3)continue;}
        else if(!g->custom.armed_at[i] || g->custom.ticks-g->custom.armed_at[i]<32)continue;
        unsigned credit=g->damage.credit_player;g->damage.credit_player=player+1;
        CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[player].entity,NULL,lethal(g,a->activation.health),&g->combat_ops)==0);
        g->damage.credit_player=credit;
    }
}
static void check_guards(SsaNativeGame *g,SsaCoopMoveCommand *cmd,unsigned tick){
    uint32_t h=boss_hash(g);g->frame_game.flags|=1;uint32_t paused=boss_hash(g);
    CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==0 && boss_hash(g)==paused);g->frame_game.flags&=~1u;CHECK(boss_hash(g)==h);++boss_guards;
    cmd[g->player_count-1].keys=1;CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==-1 && boss_hash(g)==h);cmd[g->player_count-1].keys=0;++boss_guards;
    unsigned phase=g->spawn.game.boss_phase;g->spawn.game.boss_phase=2;CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==-1);g->spawn.game.boss_phase=(uint8_t)phase;CHECK(boss_hash(g)==h);++boss_guards;
    unsigned kind=g->custom.actors[g->custom.boss_actor-1].type==15?0:1,group=g->enemies.boss_rules.groups[kind][0];
    ++g->level_runtime.script.alive[group];CHECK(ssa_coop_preview_traverse(g,tick,cmd,g->player_count)==-1);--g->level_runtime.script.alive[group];CHECK(boss_hash(g)==h);++boss_guards;
}
typedef struct BossCancel {unsigned calls,stop;} BossCancel;
static int cancel_boss(void *v){BossCancel *c=v;return ++c->calls<c->stop;}
static void phase_wait_and_advance(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned players,int offset){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,0,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<players;++i)cmd[i].controls_enabled=1;
    g->damage.god_mode=1;place(g,1,offset+1880,offset+512,49152);
    unsigned tick=0;for(;tick<1500 && !g->custom.boss_armed;++tick)CHECK(ssa_coop_session_step(session,1,tick,cmd,players)==1);
    CHECK(g->custom.boss_armed==1 && !g->custom.activated[1] && !g->custom.armed_at[1]);
    uint32_t h=boss_hash(g);g->frame_game.flags|=1;uint32_t paused=boss_hash(g);
    CHECK(ssa_coop_session_step(session,1,tick,cmd,players)==0 && boss_hash(g)==paused);g->frame_game.flags&=~1u;CHECK(boss_hash(g)==h);
    cmd[players-1].keys=1;CHECK(ssa_coop_session_step(session,1,tick,cmd,players)==-1 && boss_hash(g)==h);cmd[players-1].keys=0;
    place(g,1,offset+2560,offset+256,0);
    for(unsigned i=0;i<20;++i,++tick)CHECK(ssa_coop_session_step(session,1,tick,cmd,players)==1);
    CHECK(g->custom.armed_at[1] && !g->custom.activated[1] && !g->custom.armed_at[2] && !g->custom.activated[2]);
    unsigned armed=g->custom.armed_at[1];place(g,1,offset+2688,offset+256,0);
    CHECK(ssa_coop_session_step(session,1,tick++,cmd,players)==1 && g->custom.activated[1] && g->custom.armed_at[1]==armed);++boss_waits;
    place(g,1,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(session,1,tick++,cmd,players)==1 && ssa_coop_session_at_exit(session));
    h=boss_hash(g);for(unsigned stop=1;stop<=2;++stop){BossCancel c={0,stop};SsaLoadControl control={cancel_boss,&c};
        CHECK(ssa_coop_session_advance(session,1,tick,&control)==-1 && c.calls==stop && ssa_coop_session_game(session)==g && boss_hash(g)==h);++boss_cancels;}
    uint32_t score=g->score;CHECK(ssa_coop_session_advance(session,1,tick,NULL)==1);g=ssa_coop_session_game(session);
    CHECK(ssa_coop_boss_valid(g) && g->custom.boss_actor && !g->custom.boss_armed && !g->spawn.game.boss && !live(g) && g->score==score);
    CHECK(ssa_coop_session_step(session,1,0,cmd,players)==-1 && ssa_coop_session_step(session,2,0,cmd,players)==1);
    place(g,1,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(session,2,1,cmd,players)==1 && ssa_coop_session_at_exit(session));
    CHECK(ssa_coop_session_advance(session,2,2,NULL)==2 && ssa_coop_session_close(&session)==1);++boss_advances;
}
static void fatal_retry(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned players,int offset){
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,players-1,rom,rn,NULL)==1);
    SsaNativeGame *g=ssa_coop_session_game(session);SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<players;++i)cmd[i].controls_enabled=1;
    place(g,1,offset+1880,offset+512,49152);unsigned tick=0,armed=0;int result=0;
    for(;tick<1800;++tick){if(!armed)replenish(g,1);else g->players[1].inventory.health=g->players[1].entity_health=1;
        damage_progress(g,1,tick);result=ssa_coop_session_step(session,1,tick,cmd,players);
        if(result==SSA_COOP_TRAVERSE_FATAL){++tick;break;}CHECK(result==1);
        armed=g->custom.boss_armed!=0;
    }
    CHECK(armed && result==SSA_COOP_TRAVERSE_FATAL && !g->error_line);
    uint32_t h=boss_hash(g);for(unsigned stop=1;stop<=2;++stop){BossCancel c={0,stop};SsaLoadControl control={cancel_boss,&c};
        CHECK(ssa_coop_session_retry(session,1,tick,&control)==-1 && c.calls==stop && ssa_coop_session_game(session)==g && boss_hash(g)==h);++boss_cancels;}
    CHECK(ssa_coop_session_retry(session,1,tick,NULL)==1);g=ssa_coop_session_game(session);
    CHECK(!g->custom.boss_armed && !g->spawn.game.boss && !g->spawn.game.boss_phase && !live(g) && ssa_coop_boss_valid(g));
    for(unsigned i=0;i<g->custom.count;++i)CHECK(!g->custom.activated[i] && !g->custom.defeated[i]);
    CHECK(ssa_coop_session_step(session,1,0,cmd,players)==-1 && ssa_coop_session_step(session,2,0,cmd,players)==1);
    CHECK(ssa_coop_session_close(&session)==1);++boss_retries;
}
#include "coop_gameplay_music.inc"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop boss line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(int argc,PathChar **argv){
    if(argc==4)return score_test(argv);
    size_t rn,n;CHECK(argc>=8);uint8_t *rom=readfile(argv[1],&rn);
    SsaCoopPreview *c=calloc(1,sizeof(*c));SsaNativeGame *g=calloc(1,sizeof(*g)),*s=calloc(1,sizeof(*s));SsaPcRenderer renderer={0};CHECK(c && g && s && ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<8;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(c,data,n)==1);int offset=c->starts[0][0].x-128;
        for(unsigned observer=0;observer<c->player_count;++observer){
            CHECK(ssa_coop_preview_build_entry(c,0,observer,g,rom,rn)==1 && ssa_native_game_init_room(s,rom,rn,c->campaign.maps[0],c->campaign.map_sizes[0])==1);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<c->player_count;++i){cmd[i].controls_enabled=1;if(i!=1)place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
            place(g,1,offset+1880,offset+512,49152);place(s,0,offset+1880,offset+512,49152);
            ssa_pc_input_runtime_focus(&s->input_runtime,1);ssa_pc_input_runtime_enable(&s->input_runtime,1);
            CHECK(ssa_native_game_select_weapon(s,7)==1);
            s->weapon_ops.event=quiet_weapon;s->projectiles.particle_rules=NULL;s->projectile_ops.particle=boss_particles;
            unsigned summons=0;for(unsigned tick=0;tick<5400;++tick){replenish(g,1);replenish(s,0);damage_progress(g,1,tick);damage_progress(s,0,tick);
                cmd[1].weapon=!tick?7:0;cmd[1].fire_held=cmd[1].fire_pressed=tick==80;
                CHECK(ssa_pc_input_runtime_button(&s->input_runtime,1,tick==80)==1);
                if(!tick || tick==900 || tick==4800)check_guards(g,cmd,tick);
                unsigned state=g->spawn.actors[g->custom.first_slot].activation.state;
                int result=ssa_coop_preview_traverse(g,tick,cmd,c->player_count);
                if(result!=1)fprintf(stderr,"boss type%u observer%u tick%u state%u result%d error%u\n",g->custom.actors[0].type,observer,tick,state,result,g->error_line);
                CHECK(result==1 && ssa_native_game_tick(s)==1);++boss_steps;
                for(unsigned i=0;i<g->custom.count;++i)compare_actor(&g->spawn.actors[g->custom.first_slot+i],&s->spawn.actors[s->custom.first_slot+i],tick,g->custom.actors[i].type);
                compare_shots(g,s,tick);
                CHECK(!g->level_runtime.script.count && !s->level_runtime.script.count && g->custom.boss_armed==s->custom.boss_armed && g->spawn.game.boss_phase==s->spawn.game.boss_phase);
                CHECK(!memcmp(g->level_runtime.script.alive,s->level_runtime.script.alive,sizeof g->level_runtime.script.alive));
                CHECK(!memcmp(&g->players[1].inventory,&s->players[0].inventory,sizeof(SsaInventory)) && g->score==s->score);
                if(tick==180){CHECK(g->weapon_game.shots[6]==1 && g->players[1].inventory.ammo[6]==9 && !(g->spawn.actors[g->custom.first_slot].entity.body.flags&0x400));
                    for(unsigned k=0;k<100;++k)CHECK(!g->projectiles.active[k] || g->spawn.actors[k].entity.type!=0xe2);}
                if(state==4 && g->spawn.actors[g->custom.first_slot].activation.state==5)++summons;
                uint32_t h=boss_hash(g);if(tick==100 || tick==900 || tick==5300){CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(boss_hash(g)==h);}
            }
            if(!(g->custom.boss_armed==3 && summons>=3 && g->coop_actor_retired[0] && !g->spawn.game.boss))
                fprintf(stderr,"final boss armed%u summons%u retired%u state%u health%d timer%u defeated%u/%u/%u\n",g->custom.boss_armed,summons,g->coop_actor_retired[0],g->spawn.actors[g->custom.first_slot].activation.state,g->spawn.actors[g->custom.first_slot].activation.health,g->spawn.actors[g->custom.first_slot].activation.timer,g->custom.defeated[0],g->custom.defeated[1],g->custom.defeated[2]);
            CHECK(g->custom.boss_armed==3 && summons>=3 && g->coop_actor_retired[0] && !g->spawn.game.boss);
            for(unsigned i=0;i<g->custom.count;++i)CHECK(g->custom.defeated[i]);
            boss_summons+=summons;++boss_releases;++boss_views;ssa_native_game_free(g);ssa_native_game_free(s);
        }
        fatal_retry(data,n,rom,rn,c->player_count,offset);phase_wait_and_advance(data,n,rom,rn,c->player_count,offset);ssa_coop_preview_free(c);free(data);
    }
    unsigned malformed=0;for(int file=8;file<argc;++file){uint8_t *data=readfile(argv[file],&n);SsaRoomPreview *r=calloc(1,sizeof(*r));CHECK(r);
        CHECK(ssa_room_preview_load(r,data,n)==-1);ssa_room_preview_free(r);free(r);free(data);++malformed;}
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(c);free(g);free(s);free(rom);
    printf("PASS co-op boss: %u observer cases, %u single-player steps, %u summons, %u boss releases, %u guards, %u retries, %u cancellations, %u malformed maps, %u phase waits, %u advances\n",boss_views,boss_steps,boss_summons,boss_releases,boss_guards,boss_retries,boss_cancels,malformed,boss_waits,boss_advances);return 0;
}
