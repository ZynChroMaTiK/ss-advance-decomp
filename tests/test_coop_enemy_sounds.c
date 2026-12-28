#define SSA_COOP_RANGED_MAIN ranged_unused
#include "test_coop_ranged.c"
#include "../src/coop_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"enemy sounds line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "coop_audio_oracle.inc"
static const uint64_t enemy_token=UINT64_C(0xF353430000000000);
static const unsigned loops[5]={0x3a,0x3d,0x4e,0x51,0x5f};
typedef struct Cue {SsaAudioSourceCommand command;unsigned song,actor;SsaAudioPoint point;} Cue;
typedef struct Capture {SsaNativeGame *game;unsigned count;Cue cues[512];} Capture;
static void source(void *v,SsaAudioSourceCommand command,unsigned song,uint64_t identity,const SsaAudioPoint *p){
    Capture *c=v;SsaNativeGame *g=c->game;
    if(!identity)return;
    for(unsigned i=0;i<g->custom.count;++i)if(identity==g->audio_entity_sources[g->custom.first_slot+i]){
        CHECK(c->count<512);c->cues[c->count++]=(Cue){command,song,i,p?*p:(SsaAudioPoint){0,0,0}};return;
    }
}
static void ignore(void *v,unsigned song){(void)v;(void)song;}
static void ignore_at(void *v,unsigned song,const SsaAudioPoint *p){(void)v;(void)song;(void)p;}
static int ignore_particle(void *v,const SsaProjectileRuntime *r,unsigned id,int32_t x,int32_t y,int32_t z){(void)v;(void)r;(void)id;(void)x;(void)y;(void)z;return 0;}
static SsaCoopSoundInfo info(SsaCoopSession *s){SsaCoopSoundInfo i;CHECK(ssa_coop_session_sounds_info(s,&i)==1);return i;}
static void listen(SsaAudio *m,SsaNativeGame *g){const SsaPlayerSpawn *p=&g->players[g->local_player];int32_t sn,cs;
    ssa_sincos(&g->math,p->motion.movement.heading,&sn,&cs);SsaAudioListener l={{p->entity.body.x,p->entity.body.y,g->player.camera.eye_z},cs,-sn};CHECK(ssa_audio_listen(m,&l)==1);}
static void kill(SsaNativeGame *g,unsigned player,unsigned tick){
    for(unsigned i=0;i<g->custom.count;++i){SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot+i];
        if(!a->owned || !a->activation.state || a->activation.health<=0 || (a->entity.body.flags&1))continue;
        if(g->custom.boss_actor){
            if(i+1==g->custom.boss_actor){if(tick<4600 || g->custom.boss_armed!=3)continue;}
            else if(!g->custom.armed_at[i] || g->custom.ticks-g->custom.armed_at[i]<32)continue;
        }else if(tick!=120 && tick<650)continue;
        unsigned damage=(!g->custom.boss_actor && tick==120)?1:lethal(g,a->activation.health);
        unsigned old=g->damage.credit_player;g->damage.credit_player=player+1;
        CHECK(ssa_combat_runtime_damage(&g->combat,&a->entity,&g->players[player].entity,NULL,damage,&g->combat_ops)==0);g->damage.credit_player=old;
    }
}
static unsigned cancel_calls;
static SsaNativeGame *flood_game;
static int (*original_visibility)(void *,int,int,int *);
static int flood_visibility(void *ctx,int player,int enemy,int *blocked){
    CHECK(ctx==&flood_game->queries);
    for(unsigned i=0;i<257;++i)ssa_coop_enemy_sound(flood_game,&flood_game->spawn.actors[flood_game->custom.first_slot].entity,0x3d,0);
    return original_visibility(ctx,player,enemy,blocked);
}
static int cancel(void *v){SsaCoopSession *s=v;SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(s,&i)==1);
    CHECK(ssa_coop_session_enemy_sounds_set(s,i.generation,i.tick,0)==-1);++cancel_calls;return 0;}
int main(int argc,PathChar **argv){CHECK(argc>=3);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);unsigned cases=0,steps=0,played=0,looped=0,retired=0,guard_count=0;
    SsaCoopPreview *preview=calloc(1,sizeof *preview);SsaNativeGame *single=calloc(1,sizeof *single),*quiet=calloc(1,sizeof *quiet);SsaAudio *m=calloc(1,sizeof *m);CHECK(preview && single && quiet && m);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count,rate=count==2?8000:count==4?44100:48000;int offset=preview->starts[0][0].x-128;
        for(unsigned observer=0;observer<count;++observer){
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(ssa_coop_preview_build_entry(preview,0,observer,quiet,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,preview->campaign.maps[0],preview->campaign.map_sizes[0])==1);
            CHECK(ssa_coop_session_enemy_sounds_set(s,1,0,1)==-1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_enemy_sounds_set(s,1,0,1)==1);
            CHECK(ssa_coop_session_enemy_sounds_set(s,0,0,0)==-1 && ssa_coop_session_enemy_sounds_set(s,1,1,0)==-1 && ssa_coop_session_enemy_sounds_set(s,1,0,2)==-1);guard_count+=4;
            memset(m,0,sizeof *m);CHECK(ssa_audio_init(m,rom,rn,rate)==1);ssa_audio_set_xm(m,NULL,1,1);
            for(unsigned i=0;i<count;++i)if(i!=1){place(g,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);place(quiet,i,offset+128+(int)(i%4)*128,offset+128+(int)(i/4)*128,0);}
            place(g,1,offset+1880,offset+512,49152);place(quiet,1,offset+1880,offset+512,49152);place(single,0,offset+1880,offset+512,49152);
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);single->projectiles.particle_rules=NULL;single->projectile_ops.particle=ignore_particle;
            Capture c={0};c.game=single;SsaNativeAudioOps ops={0};ops.play=ignore;ops.stop=ignore;ops.play_at=ignore_at;ops.source=source;ops.context=&c;CHECK(ssa_native_game_bind_audio(single,&ops)==1);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;
            unsigned enabled=1,mask[64]={0},limit=g->custom.boss_actor?5400:1100,type=g->custom.actors[0].type;
            SsaAudioPoint points[64]={{0}};
            for(unsigned tick=0;tick<limit;++tick){
                if(!g->custom.boss_actor){targets(g);targets(quiet);targets(single);}
                g->players[1].inventory.health=g->players[1].entity_health=200;quiet->players[1].inventory.health=quiet->players[1].entity_health=200;single->players[0].inventory.health=single->players[0].entity_health=200;
                g->players[1].motion.movement.impulse=quiet->players[1].motion.movement.impulse=single->players[0].motion.movement.impulse=0;
                /* Direct damage is a controlled pain/death fixture; its own
                 * damage sound callback is outside this consumer. */
                kill(g,1,tick);kill(quiet,1,tick);kill(single,0,tick);c.count=0;
                if(tick==60 || tick==300){enabled=0;CHECK(ssa_coop_session_enemy_sounds_set(s,1,tick,0)==1);for(unsigned i=0;i<64;++i)CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,enemy_token+i,NULL)>=0);}
                if(tick==95 || tick==340){enabled=1;CHECK(ssa_coop_session_enemy_sounds_set(s,1,tick,1)==1);}
                if(tick==80){uint32_t h=ranged_state(g);SsaCoopSoundInfo before=info(s);cmd[count-1].weapon=11;
                    CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==-1 && ranged_state(g)==h && !g->coop_enemy_sounds);cmd[count-1].weapon=0;
                    g->frame_game.flags|=1;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==0 && !g->coop_enemy_sounds);g->frame_game.flags&=~1u;
                    CHECK(ranged_state(g)==h && info(s).enemy_sounds_emitted==before.enemy_sounds_emitted);guard_count+=2;
                }
                CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==1 && ssa_coop_preview_traverse(quiet,tick,cmd,count)==1 && ssa_native_game_tick(single)==1);
                CHECK(ranged_state(g)==ranged_state(quiet) && !g->sound_serial && !g->coop_enemy_sounds && !info(s).enemy_sounds_error);
                for(unsigned i=0;i<g->custom.count;++i)compare_actor(&g->spawn.actors[g->custom.first_slot+i],&single->spawn.actors[single->custom.first_slot+i],tick,type);
                listen(m,g);
                for(unsigned j=0;j<c.count;++j){Cue *q=&c.cues[j];unsigned bit=0;for(unsigned k=0;k<5;++k)if(q->song==loops[k])bit=1u<<k;
                    if(q->command==SSA_AUDIO_SOURCE_ENEMY_LOOP){mask[q->actor]|=bit;++looped;}
                    if(q->command==SSA_AUDIO_SOURCE_STOP)mask[q->actor]&=~bit;
                    if(q->command==SSA_AUDIO_SOURCE_MOVE)points[q->actor]=q->point;
                    if(q->command==SSA_AUDIO_SOURCE_RETIRE){mask[q->actor]=0;++retired;
                        if(enabled)for(unsigned k=0;k<5;++k)CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,loops[k],enemy_token+q->actor,NULL)>=0);
                    }else if(enabled){CHECK(ssa_audio_source(m,q->command,q->song,enemy_token+q->actor,&q->point)>=0);played+=q->command==SSA_AUDIO_SOURCE_ENEMY_PLAY;}
                }
                /* Retain the independent native event history while muted. */
                if(tick==95 || tick==340)for(unsigned i=0;i<64;++i)for(unsigned k=0;k<5;++k)if(mask[i]&(1u<<k))CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_ENEMY_LOOP,loops[k],enemy_token+i,&points[i])>=0);
                int16_t a[128],b[128];CHECK(ssa_coop_session_music_render(s,1,tick+1,a,64)==1 && ssa_audio_render(m,b,64)==1);
                if(memcmp(a,b,sizeof a)){fprintf(stderr,"PCM type%u observer%u tick%u native cues%u submissions%llu\n",type,observer,tick,c.count,(unsigned long long)info(s).enemy_sounds_emitted);CHECK(0);}++steps;
                if(tick==500){uint32_t h=ranged_state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(ranged_state(g)==h);
                }
            }
            /* Original D0/D5 have no controller attack/pain/death sound cues. */
            if((type!=7 && type!=6 && !info(s).enemy_sounds_emitted) || (g->spawn.actors[g->custom.first_slot].owned && !g->coop_actor_retired[0]))fprintf(stderr,"end type%u observer%u cues%llu state%u health%d timer%u\n",type,observer,(unsigned long long)info(s).enemy_sounds_emitted,g->spawn.actors[g->custom.first_slot].activation.state,g->spawn.actors[g->custom.first_slot].activation.health,g->spawn.actors[g->custom.first_slot].activation.timer);
            CHECK(((type==7 || type==6)?!info(s).enemy_sounds_emitted:info(s).enemy_sounds_emitted!=0) && (g->coop_actor_retired[0] || !g->spawn.actors[g->custom.first_slot].owned));
            place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,1,limit,cmd,count)==1 && ssa_coop_session_at_exit(s));
            uint64_t old=info(s).enemy_sounds_emitted;SsaLoadControl ctl={cancel,s};CHECK(ssa_coop_session_advance(s,1,limit+1,&ctl)==-1 && info(s).enemy_sounds_emitted==old);
            CHECK(ssa_coop_session_advance(s,1,limit+1,NULL)==1 && info(s).enemy_sounds_enabled && !info(s).enemy_sounds_error && !info(s).enemy_sounds_emitted);
            g=ssa_coop_session_game(s);g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);for(unsigned i=0;i<g->map.sector_count;++i)g->map.data[g->map.sectors+20*i+10]=255;
            CHECK(ssa_coop_session_step(s,2,0,cmd,count)==SSA_COOP_TRAVERSE_FATAL && !info(s).enemy_sounds_emitted && !g->coop_enemy_sounds);
            int16_t silence[128];CHECK(ssa_coop_session_music_render(s,2,1,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);
            CHECK(ssa_coop_session_retry(s,2,1,&ctl)==-1 && ssa_coop_session_retry(s,2,1,NULL)==1 && info(s).enemy_sounds_enabled && !info(s).enemy_sounds_error && !info(s).enemy_sounds_emitted);
            g=ssa_coop_session_game(s);place(g,1,offset+1880,offset+512,49152);
            unsigned flooded=0;uint64_t submitted=0;
            if(!g->custom.boss_actor){
                flood_game=g;original_visibility=g->queries.ops.visibility;g->queries.ops.visibility=flood_visibility;
                while(flooded<100 && !info(s).enemy_sounds_error){submitted=info(s).enemy_sounds_emitted;CHECK(ssa_coop_session_step(s,3,flooded++,cmd,count)==1);}
                g->queries.ops.visibility=original_visibility;flood_game=NULL;
                CHECK(!g->error_line && !g->coop_enemy_sounds && info(s).enemy_sounds_error && info(s).enemy_sounds_emitted==submitted && ssa_coop_session_enemy_sounds_set(s,3,flooded,1)==-1);
            }
            place(g,0,offset+3500,offset+512,0);CHECK(ssa_coop_session_step(s,3,flooded++,cmd,count)==1 && ssa_coop_session_at_exit(s));
            CHECK(ssa_coop_session_advance(s,3,flooded,NULL)==2 && ssa_coop_session_music_render(s,4,flooded,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);
            CHECK(ssa_coop_session_music_stop(s,4,flooded)==1 && !info(s).enemy_sounds_enabled && ssa_coop_session_close(&s)==1);ssa_native_game_free(single);ssa_native_game_free(quiet);++cases;
        }
        ssa_coop_preview_free(preview);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    ssa_pc_renderer_free(&renderer);free(m);free(single);free(quiet);free(preview);free(rom);
    CHECK(played && looped && retired);printf("PASS enemy sounds: %u observer cases, %u PCM/quiet comparisons, %u one-shots, %u loop observations, %u retirements, %u guards, %u cancellations\n",cases,steps,played,looped,retired,guard_count,cancel_calls);return 0;
}
