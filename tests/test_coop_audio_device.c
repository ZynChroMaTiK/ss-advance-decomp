#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#define SSA_COOP_RANGED_MAIN ranged_unused
#include "test_coop_ranged.c"
#include "coop_audio_win32.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"audio device line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct DeviceSink {SsaCoopAudioDevice *output;SsaCoopSession *reference;
    const int16_t *borrow[3];int16_t copy[3][960];unsigned frames[3],done[3];uint64_t compared;} DeviceSink;
static void device_intact(DeviceSink *d){for(unsigned i=0;i<3;++i)if(d->borrow[i])CHECK(!memcmp(d->borrow[i],d->copy[i],d->frames[i]*2*sizeof(int16_t)));}
static int device_ready(void *v,unsigned i){DeviceSink *d=v;device_intact(d);if(d->done[i]){d->borrow[i]=NULL;return 1;}return 0;}
static int device_write(void *v,unsigned i,const int16_t *p,unsigned frames){DeviceSink *d=v;int16_t expected[960];SsaCoopSessionInfo s;SsaCoopAudioDeviceInfo a;
    device_intact(d);CHECK(!d->borrow[i] && frames<=480 && ssa_coop_session_info(d->reference,&s)==1 && ssa_coop_audio_device_info(d->output,&a)==1);
    CHECK(ssa_coop_session_music_render(d->reference,s.generation,s.tick,expected,frames)==1);
    for(unsigned j=0;j<2*frames;++j)CHECK(p[j]==expected[j]*(int)a.gain/100);
    d->borrow[i]=p;d->frames[i]=frames;d->done[i]=0;memcpy(d->copy[i],p,2*frames*sizeof(*p));d->compared+=frames;return 1;
}
static int device_reset(void *v){DeviceSink *d=v;device_intact(d);for(unsigned i=0;i<3;++i)d->borrow[i]=NULL;memset(d->done,0,sizeof d->done);return 1;}
static void device_enable(SsaCoopSession *s){SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(s,&i)==1);
    CHECK(ssa_coop_session_sounds_set(s,i.generation,i.tick,1)==1 && ssa_coop_session_footsteps_set(s,i.generation,i.tick,1)==1 &&
        ssa_coop_session_player_sounds_set(s,i.generation,i.tick,1)==1 && ssa_coop_session_enemy_sounds_set(s,i.generation,i.tick,1)==1 &&
        ssa_coop_session_mover_sounds_set(s,i.generation,i.tick,1)==1 && ssa_coop_session_damage_sounds_set(s,i.generation,i.tick,1)==1 &&
        ssa_coop_session_effect_sounds_set(s,i.generation,i.tick,1)==1);
}
static SsaCoopSessionInfo device_si(SsaCoopSession *s){SsaCoopSessionInfo i;CHECK(ssa_coop_session_info(s,&i)==1);return i;}
static SsaCoopAudioDeviceInfo device_info(SsaCoopAudioDevice *d){SsaCoopAudioDeviceInfo i;CHECK(ssa_coop_audio_device_info(d,&i)==1);return i;}
static int device_pump(DeviceSink *d,SsaCoopSession *s){SsaCoopSessionInfo i=device_si(s);SsaNativeGame *g=ssa_coop_session_game(s);uint32_t h=ranged_state(g);
    int result=ssa_coop_audio_device_pump(d->output,s,i.generation,i.tick);CHECK(ranged_state(g)==h);return result;
}
static void device_step(SsaCoopSession *s,SsaCoopSession *q,SsaCoopMoveCommand *cmd,int result){SsaCoopSessionInfo i=device_si(s);
    CHECK(ssa_coop_session_step(s,i.generation,i.tick,cmd,i.players)==result && ssa_coop_session_step(q,i.generation,i.tick,cmd,i.players)==result);
    CHECK(ranged_state(ssa_coop_session_game(s))==ranged_state(ssa_coop_session_game(q)));
}
static int device_cancel(void *v){(void)v;return 0;}
static void device_void(SsaNativeGame *g){g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);for(unsigned i=0;i<g->map.sector_count;++i)g->map.data[g->map.sectors+20*i+10]=255;}
static unsigned device_real_cases;
static DWORD WINAPI device_wrong_thread(void *p){SsaCoopWin32Audio *a=p,*same=a;SsaCoopAudioDeviceInfo i;unsigned error;
    CHECK(ssa_coop_win32_audio_gain(a,100)==-1 && ssa_coop_win32_audio_pump(a,NULL,0,0)==-1 &&
        ssa_coop_win32_audio_info(a,&i,&error)==-1 && ssa_coop_win32_audio_close(&same)==-1 && same==a);return 0;
}
static void device_real(const uint8_t *data,size_t n,const uint8_t *rom,size_t rn,unsigned rate){SsaCoopSession *s=NULL;SsaCoopWin32Audio *a=NULL;
    CHECK(ssa_coop_session_open(&s,data,n,0,0,rom,rn,NULL)==1 && ssa_coop_session_music_start(s,1,0,rate,NULL)==1);device_enable(s);
    CHECK(ssa_coop_win32_audio_open(&a,s,0)==1);SsaCoopMoveCommand cmd[16]={0};SsaNativeGame *g=ssa_coop_session_game(s);
    for(unsigned i=0;i<g->player_count;++i){cmd[i].controls_enabled=1;cmd[i].keys=0x40;}
    HANDLE thread=CreateThread(NULL,0,device_wrong_thread,a,0,NULL);CHECK(thread && WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);CloseHandle(thread);
    for(unsigned poll=0;poll<240;++poll){SsaCoopSessionInfo i=device_si(s);
        if(poll==80)g->frame_game.flags|=1;
        if(poll==90)g->frame_game.flags&=~1u;
        if(poll==160){CHECK(ssa_coop_session_music_stop(s,i.generation,i.tick)==1 && ssa_coop_win32_audio_pump(a,s,i.generation,i.tick)==0);
            CHECK(ssa_coop_session_music_start(s,i.generation,i.tick,rate,NULL)==1);device_enable(s);}
        if(poll==200)CHECK(ssa_coop_session_friendly_fire_set(s,i.generation,i.tick,1)==1);
        i=device_si(s);if(poll%3==0 && !(g->frame_game.flags&1))CHECK(ssa_coop_session_step(s,i.generation,i.tick,cmd,i.players)==1);
        i=device_si(s);CHECK(ssa_coop_win32_audio_pump(a,s,i.generation,i.tick)==((g->frame_game.flags&1)?0:1));Sleep(5);
    }
    SsaCoopAudioDeviceInfo i;unsigned error;CHECK(ssa_coop_win32_audio_info(a,&i,&error)==1 && !error && !i.error && !i.gain && i.peak && i.recycled>6 && i.submitted>9);
    CHECK(ssa_coop_win32_audio_close(&a)==1 && !a && ssa_coop_win32_audio_close(&a)==1 && ssa_coop_session_close(&s)==1);++device_real_cases;
}
int main(int argc,PathChar **argv){CHECK(argc==38);size_t rn,n;uint8_t *rom=readfile(argv[1],&rn);unsigned total=0,steps=0,guards=0;uint64_t compared=0,cues[7]={0};
    SsaPcRenderer renderer={0};CHECK(ssa_pc_renderer_resize(&renderer,320,240)==1);SsaVulkanRenderer *vk=ssa_vulkan_open();CHECK(vk);
    for(int file=2;file<argc;++file){uint8_t *data=readfile(argv[file],&n);unsigned kind=((unsigned)file-2)%12/3;
        SsaCoopSession *first=NULL;CHECK(ssa_coop_session_open(&first,data,n,0,0,rom,rn,NULL)==1);unsigned count=device_si(first).players;CHECK(ssa_coop_session_close(&first)==1);
        unsigned rate=count==2?8000:count==4?44100:48000;
        for(unsigned observer=0;observer<count;++observer){SsaCoopSession *s=NULL,*q=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1 && ssa_coop_session_open(&q,data,n,0,observer,rom,rn,NULL)==1);
            CHECK(ssa_coop_session_music_start(s,1,0,rate,NULL)==1 && ssa_coop_session_music_start(q,1,0,rate,NULL)==1);device_enable(s);device_enable(q);
            DeviceSink d={0};d.reference=q;SsaCoopAudioSink sink={&d,device_ready,device_write,device_reset,device_reset};CHECK(ssa_coop_audio_device_open(&d.output,s,&sink,100)==1 && device_pump(&d,s)==1);
            SsaNativeGame *g=ssa_coop_session_game(s),*other=ssa_coop_session_game(q);int offset=g->plan.player_starts[0].x-128;SsaCoopMoveCommand cmd[16]={0};
            for(unsigned t=0;t<96;++t){for(unsigned i=0;i<count;++i){cmd[i].controls_enabled=1;g->players[i].inventory.health=g->players[i].entity_health=other->players[i].inventory.health=other->players[i].entity_health=30000;}
                if(!kind)for(unsigned i=0;i<count;++i)cmd[i].keys=(t/16)%2?0x40:0x80;
                if(kind==3 && t==2)for(unsigned i=0;i<count;++i){place(g,i,offset+1152+192*(i%4),offset+128+192*(i/4),0);place(other,i,offset+1152+192*(i%4),offset+128+192*(i/4),0);}
                if(kind==2){targets(g);targets(other);place(g,1,offset+(t?1600:1880),offset+512,49152);place(other,1,offset+(t?1600:1880),offset+512,49152);}
                cmd[1].weapon=t?0:3;unsigned fire=t>=20 && t<60;cmd[1].fire_pressed=fire && !cmd[1].fire_held;cmd[1].fire_held=fire;
                device_step(s,q,cmd,1);++steps;SsaCoopSessionInfo now=device_si(s);d.done[t%3]=1;
                if(t==24){g->frame_game.flags|=1;other->frame_game.flags|=1;uint64_t before=device_info(d.output).frames;CHECK(device_pump(&d,s)==0 && device_info(d.output).frames==before && !device_info(d.output).queued);g->frame_game.flags&=~1u;other->frame_game.flags&=~1u;++guards;}
                if(t==25){g->error_line=other->error_line=1;uint64_t before=device_info(d.output).frames;CHECK(device_pump(&d,s)==0 && device_info(d.output).frames==before && !device_info(d.output).queued);g->error_line=other->error_line=0;++guards;}
                if(t==30){SsaCoopAudioDeviceInfo before=device_info(d.output);CHECK(ssa_coop_audio_device_pump(d.output,s,now.generation-1,now.tick)==-1 && device_info(d.output).submitted==before.submitted);++guards;}
                if(t==40 || t==50 || t==60)CHECK(ssa_coop_audio_device_gain(d.output,t==40?43:t==50?0:100)==1);
                if(t==64){CHECK(ssa_coop_session_music_stop(s,now.generation,now.tick)==1 && ssa_coop_session_music_stop(q,now.generation,now.tick)==1 && device_pump(&d,s)==0);
                    CHECK(ssa_coop_session_music_start(s,now.generation,now.tick,rate,NULL)==1 && ssa_coop_session_music_start(q,now.generation,now.tick,rate,NULL)==1);device_enable(s);device_enable(q);}
                if(t==72)CHECK(ssa_coop_session_friendly_fire_set(s,now.generation,now.tick,1)==1 && ssa_coop_session_friendly_fire_set(q,now.generation,now.tick,1)==1);
                CHECK(device_pump(&d,s)==1);device_intact(&d);
            }
            SsaCoopSoundInfo sounds;CHECK(ssa_coop_session_sounds_info(s,&sounds)==1 && !sounds.error && !sounds.footsteps_error && !sounds.player_sounds_error && !sounds.enemy_sounds_error && !sounds.mover_sounds_error && !sounds.damage_sounds_error && !sounds.effect_sounds_error);
            cues[0]+=sounds.events_seen!=0;cues[1]+=sounds.footsteps_emitted;cues[2]+=sounds.player_sounds_emitted;cues[3]+=sounds.enemy_sounds_emitted;cues[4]+=sounds.mover_sounds_emitted;cues[5]+=sounds.damage_sounds_emitted;cues[6]+=sounds.effect_sounds_emitted;
            uint32_t h=ranged_state(g);CHECK(ssa_native_game_draw(g)==1 && ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=ssa_vulkan_backend(vk);CHECK(ssa_pc_scene_draw(&renderer,g)==1);renderer.hardware=NULL;CHECK(h==ranged_state(g));
            memset(cmd,0,sizeof cmd);for(unsigned i=0;i<count;++i)cmd[i].controls_enabled=1;device_void(g);device_void(other);device_step(s,q,cmd,SSA_COOP_TRAVERSE_FATAL);CHECK(device_pump(&d,s)==0 && !device_info(d.output).queued);
            SsaLoadControl cancel={device_cancel,NULL};SsaCoopSessionInfo now=device_si(s);CHECK(ssa_coop_session_retry(s,now.generation,now.tick,&cancel)==-1 && device_pump(&d,s)==0);
            CHECK(ssa_coop_session_retry(s,now.generation,now.tick,NULL)==1 && ssa_coop_session_retry(q,now.generation,now.tick,NULL)==1 && device_pump(&d,s)==1);
            now=device_si(s);int16_t external[2];CHECK(ssa_coop_session_music_render(s,now.generation,now.tick,external,1)==1 && ssa_coop_session_music_render(q,now.generation,now.tick,external,1)==1);
            CHECK(device_pump(&d,s)==-1 && device_info(d.output).error==SSA_COOP_AUDIO_READER_ERROR && device_si(s).status==SSA_COOP_SESSION_ACTIVE && !ssa_coop_session_game(s)->error_line);
            CHECK(ssa_coop_audio_device_close(&d.output)==1 && ssa_coop_audio_device_open(&d.output,s,&sink,100)==1 && device_pump(&d,s)==1);
            for(unsigned map=0;map<2;++map){g=ssa_coop_session_game(s);other=ssa_coop_session_game(q);int x=offset+(!kind?1536:3500);place(g,0,x,offset+512,0);place(other,0,x,offset+512,0);device_step(s,q,cmd,1);CHECK(ssa_coop_session_at_exit(s));
                now=device_si(s);SsaCoopAudioDeviceInfo before=device_info(d.output);CHECK(ssa_coop_session_advance(s,now.generation,now.tick,&cancel)==-1 && device_info(d.output).submitted==before.submitted && device_info(d.output).resets==before.resets);
                CHECK(ssa_coop_session_advance(s,now.generation,now.tick,NULL)==(map?2:1) && ssa_coop_session_advance(q,now.generation,now.tick,NULL)==(map?2:1));CHECK(device_pump(&d,s)==(map?0:1));}
            compared+=d.compared;CHECK(ssa_coop_audio_device_close(&d.output)==1 && ssa_coop_session_close(&s)==1 && ssa_coop_session_close(&q)==1);++total;
        }
        if(!kind)device_real(data,n,rom,rn,rate);free(data);
    }
    for(unsigned i=0;i<7;++i){printf("consumer%u=%llu ",i,(unsigned long long)cues[i]);CHECK(cues[i]);}puts("");
    CHECK(!ssa_vulkan_validation_errors(vk));ssa_vulkan_close(vk);ssa_pc_renderer_free(&renderer);free(rom);
    printf("PASS co-op audio device: %u observer cases, %u unchanged steps, %llu matched PCM frames, %u guards, %u muted real-device runs; retry/advance/cancel/detach, all consumers and three renderers\n",total,steps,(unsigned long long)compared,guards,device_real_cases);return 0;
}
