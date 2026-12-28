#define SSA_COOP_SELECTION_MAIN selection_unused
#include "test_coop_selection.c"
#include "../src/coop_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"mover sounds line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "coop_audio_oracle.inc"
static const uint64_t token=UINT64_C(0xF353440000000000);
typedef struct Cue {SsaAudioSourceCommand command;unsigned song,index;SsaAudioPoint point;} Cue;
typedef struct Capture {unsigned count;Cue cues[1024];} Capture;
static void source(void *v,SsaAudioSourceCommand command,unsigned song,uint64_t id,const SsaAudioPoint *p){
    Capture *c=v;if(id<2 || id>26)return;
    CHECK(c->count<1024);c->cues[c->count++]=(Cue){command,song,(unsigned)id-2,p?*p:(SsaAudioPoint){0,0,0}};
}
static void ignore(void *v,unsigned id){(void)v;(void)id;}
static SsaCoopSoundInfo info(SsaCoopSession *s){SsaCoopSoundInfo i;CHECK(ssa_coop_session_sounds_info(s,&i)==1);return i;}
static void listen(SsaAudio *m,SsaNativeGame *g){const SsaPlayerSpawn *p=&g->players[g->local_player];int32_t sn,cs;
    ssa_sincos(&g->math,p->motion.movement.heading,&sn,&cs);SsaAudioListener l={{p->entity.body.x,p->entity.body.y,g->player.camera.eye_z},cs,-sn};CHECK(ssa_audio_listen(m,&l)==1);}
static unsigned cancels;
static int cancel(void *v){SsaCoopSession *s=v;SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(s,&i)==1);
    CHECK(ssa_coop_session_mover_sounds_set(s,i.generation,i.tick,0)==-1);++cancels;return 0;}
static void lethal_floor(SsaNativeGame *g){g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
    for(unsigned i=0;i<g->map.sector_count;++i)g->map.data[g->map.sectors+20*i+10]=255;}
int main(int argc,PathChar **argv){CHECK(argc==8);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);unsigned cases=0,steps=0,ends=0,loops=0,guard_count=0,max_batch=0;
    SsaCoopPreview *preview=calloc(1,sizeof *preview);SsaNativeGame *single=calloc(1,sizeof *single),*quiet=calloc(1,sizeof *quiet);SsaAudio *m=calloc(1,sizeof *m);CHECK(preview && single && quiet && m);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count,rate=count==2?8000:count==4?44100:48000;int offset=preview->starts[0][0].x-128;
        for(unsigned map=0;map<2;++map)for(unsigned observer=0;observer<count;++observer){
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,observer,rom,rn,NULL)==1);SsaNativeGame *g=ssa_coop_session_game(s);unsigned crowded=g->custom.mover_count>=8;
            CHECK(ssa_coop_preview_build_entry(preview,map,observer,quiet,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,preview->campaign.maps[map],preview->campaign.map_sizes[map])==1);
            CHECK(ssa_coop_session_mover_sounds_set(s,1,0,1)==-1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_mover_sounds_set(s,1,0,1)==1);
            CHECK(ssa_coop_session_mover_sounds_set(s,0,0,0)==-1 && ssa_coop_session_mover_sounds_set(s,1,1,0)==-1 && ssa_coop_session_mover_sounds_set(s,1,0,2)==-1);guard_count+=4;
            memset(m,0,sizeof *m);CHECK(ssa_audio_init(m,rom,rn,rate)==1);ssa_audio_set_xm(m,NULL,1,1);
            place(single,0,offset+320,offset+128,0);ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            Capture c={0};SsaNativeAudioOps ops={0};ops.play=ignore;ops.stop=ignore;ops.source=source;ops.context=&c;CHECK(ssa_native_game_bind_audio(single,&ops)==1);
            SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;
            unsigned enabled=1,expected=0;
            for(unsigned tick=0;tick<512;++tick){
                if(tick==2 && !crowded){for(unsigned i=0;i<count;++i){place(g,i,offset+1152+192*(i%4),offset+128+192*(i/4),0);place(quiet,i,offset+1152+192*(i%4),offset+128+192*(i/4),0);}place(single,0,offset+1152,offset+128,0);}
                if(tick==40 || tick==200){enabled=0;CHECK(ssa_coop_session_mover_sounds_set(s,1,tick,0)==1);for(unsigned i=0;i<25;++i)CHECK(ssa_audio_source(m,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,token+i,NULL)>=0);}
                if(tick==82 || tick==250){enabled=1;CHECK(ssa_coop_session_mover_sounds_set(s,1,tick,1)==1);}
                if(tick==20 || tick==300){uint32_t h=state(g);SsaCoopSoundInfo old=info(s);cmd[count-1].weapon=11;
                    CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==-1 && state(g)==h && !g->coop_mover_sounds);cmd[count-1].weapon=0;
                    g->frame_game.flags|=1;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==0 && !g->coop_mover_sounds);g->frame_game.flags&=~1u;
                    CHECK(state(g)==h && info(s).mover_sounds_emitted==old.mover_sounds_emitted);guard_count+=2;
                }
                c.count=0;CHECK(ssa_coop_session_step(s,1,tick,cmd,count)==1 && ssa_coop_preview_traverse(quiet,tick,cmd,count)==1 && ssa_native_game_tick(single)==1);
                CHECK(state(g)==state(quiet) && !g->sound_serial && !g->coop_mover_sounds && !info(s).mover_sounds_error);
                CHECK(!memcmp(g->level_runtime.movers.records,single->level_runtime.movers.records,sizeof g->level_runtime.movers.records));
                CHECK(g->map.size==single->map.size && !memcmp(g->map.data,single->map.data,g->map.size));
                if(c.count>max_batch)max_batch=c.count;
                listen(m,g);
                for(unsigned j=0;j<c.count;++j){Cue *q=&c.cues[j];
                    if(enabled){CHECK(ssa_audio_source(m,q->command,q->song,token+q->index,&q->point)>=0);if(q->command==SSA_AUDIO_SOURCE_PLAY){++expected;++ends;}}
                    loops+=q->command==SSA_AUDIO_SOURCE_LOOP;
                }
                CHECK(info(s).mover_sounds_emitted==expected);
                int16_t a[128],b[128];CHECK(ssa_coop_session_music_render(s,1,tick+1,a,64)==1 && ssa_audio_render(m,b,64)==1);
                if(memcmp(a,b,sizeof a)){fprintf(stderr,"PCM movers%u map%u observer%u tick%u cues%u\n",g->custom.mover_count,map,observer,tick,c.count);CHECK(0);}++steps;
                if(tick==120 || tick==511){uint32_t h=state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==h);
                }
            }
            CHECK(expected);lethal_floor(g);uint64_t previous=info(s).mover_sounds_emitted;
            CHECK(ssa_coop_session_step(s,1,512,cmd,count)==SSA_COOP_TRAVERSE_FATAL && info(s).mover_sounds_emitted==previous && !g->coop_mover_sounds);
            int16_t silence[128];CHECK(ssa_coop_session_music_render(s,1,513,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);
            SsaLoadControl ctl={cancel,s};CHECK(ssa_coop_session_retry(s,1,513,&ctl)==-1 && info(s).mover_sounds_emitted==previous);
            CHECK(ssa_coop_session_retry(s,1,513,NULL)==1 && info(s).mover_sounds_enabled && !info(s).mover_sounds_error && !info(s).mover_sounds_emitted);
            g=ssa_coop_session_game(s);place(g,0,offset+(crowded?4160:3500),offset+512,0);CHECK(ssa_coop_session_step(s,2,0,cmd,count)==1 && ssa_coop_session_at_exit(s));
            CHECK(ssa_coop_session_advance(s,2,1,&ctl)==-1);CHECK(ssa_coop_session_advance(s,2,1,NULL)==(map?2:1));
            if(!map)CHECK(info(s).mover_sounds_enabled && !info(s).mover_sounds_error && !info(s).mover_sounds_emitted);
            else {CHECK(ssa_coop_session_music_render(s,3,1,silence,64)==1);for(unsigned i=0;i<128;++i)CHECK(!silence[i]);}
            SsaCoopSessionInfo current;CHECK(ssa_coop_session_info(s,&current)==1 && ssa_coop_session_music_stop(s,current.generation,current.tick)==1 && !info(s).mover_sounds_enabled);
            CHECK(ssa_coop_session_close(&s)==1);ssa_native_game_free(single);ssa_native_game_free(quiet);++cases;
        }
        ssa_coop_preview_free(preview);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    CHECK(max_batch>100 && ends && loops);ssa_pc_renderer_free(&renderer);free(m);free(single);free(quiet);free(preview);free(rom);
    printf("PASS mover sounds: %u observer/map cases, %u PCM/quiet comparisons, %u endpoints, %u loop observations, %u guards, %u cancellations, %u maximum native commands\n",cases,steps,ends,loops,guard_count,cancels,max_batch);return 0;
}
