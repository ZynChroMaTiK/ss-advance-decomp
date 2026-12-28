#define SSA_COOP_SELECTION_MAIN selection_unused
#include "test_coop_selection.c"
#include "../src/coop_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"player sounds line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
#include "coop_audio_oracle.inc"
static const uint64_t token=UINT64_C(0xF353420000000000);
typedef struct Capture {SsaNativeGame *game;SsaAudioPoint points[128];SsaAudioSourceCommand commands[128];unsigned songs[128],count,enabled,all;} Capture;
static void source(void *v,SsaAudioSourceCommand command,unsigned song,uint64_t identity,const SsaAudioPoint *point){
    Capture *c=v;(void)point;
    /* Ordinary native single-player weapon source. Enemy/particle/HUD/hurt
     * channels are deliberately outside this player-SFX milestone. */
    if(!c->enabled || identity!=1 || (c->all?(song!=13 && song!=14 && song!=17 && song!=0x35 && song!=41):(song<0x12 || song>0x21)))return;
    if(c->all && (song==13 || song==14) && c->game->player.updating)return; /* Separate camera-footstep consumer. */
    CHECK(c->count<128);const SsaBody *body=&c->game->players[0].entity.body;c->points[c->count]=point?*point:(SsaAudioPoint){body->x,body->y,body->z};c->commands[c->count]=command;c->songs[c->count++]=song;
}
static void play(void *v,unsigned song){source(v,SSA_AUDIO_SOURCE_PLAY,song,1,NULL);}
static void stop(void *v,unsigned song){source(v,SSA_AUDIO_SOURCE_STOP,song,1,NULL);}
static void play_at(void *v,unsigned song,const SsaAudioPoint *p){(void)v;(void)song;(void)p;}
static SsaCoopSoundInfo si(SsaCoopSession *s){SsaCoopSoundInfo out;CHECK(ssa_coop_session_sounds_info(s,&out)==1);return out;}
static SsaPlayerRuntime *pr(SsaNativeGame *g,unsigned i){return i==g->local_player?&g->player:&g->remote_players[i];}
static void listen(SsaAudio *m,SsaNativeGame *g){const SsaPlayerSpawn *p=&g->players[g->local_player];int32_t sine,cosine;
    ssa_sincos(&g->math,p->motion.movement.heading,&sine,&cosine);SsaAudioListener l={{p->entity.body.x,p->entity.body.y,g->player.camera.eye_z},cosine,-sine};CHECK(ssa_audio_listen(m,&l)==1);}
static void pcm(SsaCoopSession *s,SsaAudio *m,unsigned id,unsigned observer,unsigned tick){int16_t a[128],b[128];SsaCoopSessionInfo info;
    CHECK(ssa_coop_session_info(s,&info)==1 && ssa_coop_session_music_render(s,info.generation,info.tick,a,64)==1 && ssa_audio_render(m,b,64)==1);
    if(memcmp(a,b,sizeof a)){fprintf(stderr,"PCM id%u observer%u tick%u cues%llu\n",id,observer,tick,(unsigned long long)si(s).player_sounds_emitted);CHECK(0);}}
#include "test_coop_player_sounds_events.inc"
int main(int argc,PathChar **argv){CHECK(argc==11);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);unsigned cases=0,steps=0,guards=0;
    SsaCoopPreview *preview=calloc(1,sizeof *preview);SsaNativeGame *single=calloc(1,sizeof *single),*quiet=calloc(1,sizeof *quiet);SsaAudio *reference=calloc(1,sizeof *reference);CHECK(preview && single && quiet && reference);
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);
#ifdef _WIN32
    SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
#endif
    for(int file=2;file<5;++file){uint8_t *data=readfile(argv[file],&n);CHECK(ssa_coop_preview_load(preview,data,n)==1);unsigned count=preview->player_count;int offset=preview->starts[0][0].x-128;
        unsigned rate=count==2?8000:count==4?44100:48000;
        for(unsigned id=1;id<=10;++id)for(unsigned observer=0;observer<count;++observer){unsigned map=id==9;
            SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,map,observer,rom,rn,NULL)==1);
            SsaNativeGame *g=ssa_coop_session_game(s);
            CHECK(ssa_coop_preview_build_entry(preview,map,observer,quiet,rom,rn)==1 && ssa_native_game_init_room(single,rom,rn,preview->campaign.maps[map],preview->campaign.map_sizes[map])==1);
            CHECK(ssa_coop_session_player_sounds_set(s,1,0,1)==-1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_player_sounds_set(s,1,0,1)==1);
            CHECK(ssa_coop_session_player_sounds_set(s,0,0,0)==-1 && ssa_coop_session_player_sounds_set(s,1,0,2)==-1);guards+=2;
            memset(reference,0,sizeof *reference);CHECK(ssa_audio_init(reference,rom,rn,rate)==1);ssa_audio_set_xm(reference,NULL,1,1);
            place(g,1,offset+1536,offset+256,0);place(quiet,1,offset+1536,offset+256,0);place(single,0,offset+1536,offset+256,0);
            g->damage.god_mode=quiet->damage.god_mode=single->damage.god_mode=1;
            ssa_pc_input_runtime_focus(&single->input_runtime,1);ssa_pc_input_runtime_enable(&single->input_runtime,1);
            CHECK(ssa_native_game_select_weapon(single,id)==1);
            Capture c={0};c.game=single;c.enabled=1;SsaNativeAudioOps ops={0};ops.play=play;ops.stop=stop;ops.play_at=play_at;ops.source=source;ops.context=&c;CHECK(ssa_native_game_bind_audio(single,&ops)==1);
            SsaCoopMoveCommand commands[16]={0};for(unsigned i=0;i<count;++i)commands[i].controls_enabled=1;
            for(unsigned tick=0;tick<240;++tick){
                if(tick==80){CHECK(ssa_coop_session_player_sounds_set(s,1,tick,0)==1);CHECK(ssa_audio_source(reference,SSA_AUDIO_SOURCE_STOP,SSA_AUDIO_SONGS,token+1,NULL)>=0);c.enabled=0;}
                if(tick==110){CHECK(ssa_native_game_bind_audio(single,NULL)==1 && ssa_native_game_bind_audio(single,&ops)==1);c.enabled=1;CHECK(ssa_coop_session_player_sounds_set(s,1,tick,1)==1);}
                unsigned fire=(tick>=40 && tick<130) || (tick>=160 && tick<205);
                commands[1].weapon=tick?0:id;commands[1].fire_pressed=fire && !commands[1].fire_held;commands[1].fire_held=fire;
                if(tick==95){SsaCoopSoundInfo before=si(s);uint32_t h=state(g);commands[count-1].weapon=11;
                    CHECK(ssa_coop_session_step(s,1,tick,commands,count)==-1 && state(g)==h && si(s).player_sounds_emitted==before.player_sounds_emitted);commands[count-1].weapon=0;
                    g->frame_game.flags|=1;CHECK(ssa_coop_session_step(s,1,tick,commands,count)==0 && si(s).player_sounds_emitted==before.player_sounds_emitted);g->frame_game.flags&=~1u;guards+=2;
                }
                c.count=0;CHECK(ssa_pc_input_runtime_button(&single->input_runtime,1,fire)==1);
                CHECK(ssa_coop_session_step(s,1,tick,commands,count)==1 && ssa_coop_preview_traverse(quiet,tick,commands,count)==1 && ssa_native_game_tick(single)==1);
                CHECK(state(g)==state(quiet) && !g->sound_serial && !g->coop_player_sounds && !si(s).player_sounds_error);
                listen(reference,g);
                for(unsigned j=0;j<c.count;++j){SsaAudioSourceCommand command=c.commands[j];
                    if(observer!=1){if(command==SSA_AUDIO_SOURCE_PLAY)command=SSA_AUDIO_SOURCE_ENEMY_PLAY;if(command==SSA_AUDIO_SOURCE_LOOP)command=SSA_AUDIO_SOURCE_ENEMY_LOOP;}
                    CHECK(ssa_audio_source(reference,command,c.songs[j],token+1,observer==1?NULL:&c.points[j])>=0);
                }
                pcm(s,reference,id,observer,tick);++steps;
                if(tick==220){uint32_t h=state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);
#ifdef _WIN32
                    renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;
#endif
                    CHECK(state(g)==h);
                }
            }
            CHECK(si(s).player_sounds_emitted>0);CHECK(ssa_coop_session_music_stop(s,1,240)==1 && !si(s).player_sounds_enabled);
            CHECK(ssa_coop_session_close(&s)==1);ssa_native_game_free(single);ssa_native_game_free(quiet);++cases;
        }
        ssa_coop_preview_free(preview);free(data);
    }
#ifdef _WIN32
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);
#endif
    for(int file=5;file<11;++file){uint8_t *data=readfile(argv[file],&n);event_cases(data,n,rom,rn,file>=8);free(data);}
    ssa_pc_renderer_free(&renderer);free(reference);free(single);free(quiet);free(preview);free(rom);
    printf("PASS player sounds: %u original weapon/observer cases, %u PCM/quiet comparisons, %u guards, %u event cases, %u lifecycle cancellations, %u overflow guards\n",cases,steps,guards,event_views,event_cancels,event_overflows);return 0;
}
