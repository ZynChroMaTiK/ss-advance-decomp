#include "ssa/coop_audio_device.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"audio queue line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
/* Deliberately detached session double: queue ownership/fault tests do not claim
 * gameplay execution. The Windows integration gate uses real native sessions. */
struct SsaCoopSession {SsaCoopSessionInfo si;SsaCoopMusicInfo mi;unsigned bad,render_fail;};
int ssa_coop_session_info(const SsaCoopSession *s,SsaCoopSessionInfo *out){if(!s || s->bad)return -1;*out=s->si;return 1;}
int ssa_coop_session_music_info(const SsaCoopSession *s,SsaCoopMusicInfo *out){if(!s || s->bad)return -1;*out=s->mi;return 1;}
static int16_t sample(uint64_t frame,unsigned channel){return (int16_t)((int)((frame*37+channel*103)%60001)-30000);}
int ssa_coop_session_music_render(SsaCoopSession *s,uint32_t gen,uint32_t tick,int16_t *out,size_t frames){
    CHECK(gen==s->si.generation && tick==s->si.tick && !s->mi.suspended && s->mi.enabled);
    if(s->render_fail)return -1;
    for(size_t i=0;i<frames;++i)for(unsigned c=0;c<2;++c)out[i*2+c]=sample(s->mi.frames+i,c);
    s->mi.frames+=frames;return 1;
}
typedef struct Sink {SsaCoopAudioDevice *device;SsaCoopSession *session;const int16_t *borrow[3];
    int16_t saved[3][960];unsigned count[3],done[3],fault,writes,resets,closes,reenter;
    uint64_t compared;} Sink;
static void intact(Sink *b){for(unsigned i=0;i<3;++i)if(b->borrow[i])CHECK(!memcmp(b->borrow[i],b->saved[i],b->count[i]*2*sizeof(int16_t)));}
static void reenter(Sink *b){if(!b->device)return;SsaCoopAudioDevice *d=b->device;
    CHECK(ssa_coop_audio_device_gain(d,0)==-1 && ssa_coop_audio_device_close(&d)==-1 && d==b->device);
    CHECK(ssa_coop_audio_device_pump(d,b->session,b->session->si.generation,b->session->si.tick)==-1);++b->reenter;
}
static int ready(void *v,unsigned slot){Sink *b=v;intact(b);reenter(b);if(b->fault==1)return -1;
    if(b->done[slot]){b->borrow[slot]=NULL;return 1;}return 0;}
static int write_pcm(void *v,unsigned slot,const int16_t *p,unsigned frames){Sink *b=v;SsaCoopAudioDeviceInfo info;
    intact(b);reenter(b);CHECK(!b->borrow[slot] && frames<=480 && ssa_coop_audio_device_info(b->device,&info)==1);
    for(unsigned i=0;i<frames;++i)for(unsigned c=0;c<2;++c)CHECK(p[i*2+c]==sample(b->session->mi.frames-frames+i,c)*(int)info.gain/100);
    b->borrow[slot]=p;b->count[slot]=frames;b->done[slot]=0;memcpy(b->saved[slot],p,frames*2*sizeof(*p));++b->writes;b->compared+=frames;
    return b->fault==2?-1:1;
}
static int reset_sink(void *v){Sink *b=v;intact(b);reenter(b);++b->resets;if(b->fault==3)return -1;
    memset(b->borrow,0,sizeof b->borrow);memset(b->done,0,sizeof b->done);return 1;}
static int close_sink(void *v){Sink *b=v;intact(b);reenter(b);++b->closes;if(b->fault==4)return -1;
    memset(b->borrow,0,sizeof b->borrow);return 1;}
static void init(SsaCoopSession *s,unsigned rate){memset(s,0,sizeof *s);s->si.generation=s->mi.generation=1;s->mi.enabled=1;s->mi.sample_rate=rate;}
static void tick(SsaCoopSession *s){++s->si.tick;s->mi.tick=s->si.tick;}
static int pump(Sink *b){return ssa_coop_audio_device_pump(b->device,b->session,b->session->si.generation,b->session->si.tick);}
#include "coop_audio_cadence.inc"
int main(void){uint64_t compared=0;unsigned reentries=0,cases=0;
    cadence_checks();
    const unsigned rates[]={8000,44100,48000};
    for(unsigned r=0;r<3;++r){SsaCoopSession s,other;init(&s,rates[r]);init(&other,rates[r]);Sink b={0};b.session=&s;
        SsaCoopAudioSink ops={&b,ready,write_pcm,reset_sink,close_sink};SsaCoopAudioDeviceInfo info,old;
        CHECK(ssa_coop_audio_device_open(&b.device,&s,&ops,101)==-1 && !b.device && !b.writes);
        CHECK(ssa_coop_audio_device_open(&b.device,&s,&ops,100)==1 && !s.mi.frames && !b.writes);
        CHECK(pump(&b)==1 && b.writes==3 && s.mi.frames==3*(rates[r]/100));
        CHECK(ssa_coop_audio_device_info(b.device,&old)==1);
        CHECK(ssa_coop_audio_device_pump(b.device,&s,0,0)==-1 && ssa_coop_audio_device_pump(b.device,&other,1,0)==-1);
        s.bad=1;CHECK(pump(&b)==-1);s.bad=0;CHECK(ssa_coop_audio_device_gain(b.device,101)==-1);
        CHECK(ssa_coop_audio_device_info(b.device,&info)==1 && !memcmp(&info,&old,sizeof info));
        for(unsigned n=0;n<2000;++n){tick(&s);b.done[n%3]=1;
            if(n%41==0){s.mi.suspended=1;uint64_t frames=s.mi.frames;CHECK(pump(&b)==0 && s.mi.frames==frames);unsigned resets=b.resets;
                CHECK(pump(&b)==0 && b.resets==resets);s.mi.suspended=0;}
            if(n%47==0){++s.si.generation;s.mi.generation=s.si.generation;s.mi.frames=0;}
            if(n%53==0){s.mi.enabled=0;s.mi.sample_rate=0;CHECK(pump(&b)==0);s.mi.enabled=1;s.mi.sample_rate=rates[r];s.mi.frames=0;}
            if(n%59==0)CHECK(ssa_coop_audio_device_gain(b.device,(n/59)%2?0:43)==1);
            CHECK(pump(&b)==1);intact(&b);
        }
        CHECK(ssa_coop_audio_device_gain(b.device,0)==1 && pump(&b)==1);
        b.fault=4;CHECK(ssa_coop_audio_device_close(&b.device)==-1 && b.device);intact(&b);b.fault=0;
        CHECK(ssa_coop_audio_device_close(&b.device)==1 && !b.device && ssa_coop_audio_device_close(&b.device)==1);
        compared+=b.compared;reentries+=b.reenter;++cases;
        for(unsigned fault=1;fault<=10;++fault){init(&s,rates[r]);memset(&b,0,sizeof b);b.session=&s;
            CHECK(ssa_coop_audio_device_open(&b.device,&s,&ops,100)==1 && pump(&b)==1);
            if(fault<=3)b.fault=fault;
            else if(fault==4)s.render_fail=1;
            else if(fault==5)s.mi.sample_rate=12345;
            else if(fault==6)++s.mi.frames;
            else if(fault==7){s.mi.enabled=0;s.mi.sample_rate=0;CHECK(pump(&b)==0);s.mi.enabled=1;s.mi.sample_rate=rates[(r+1)%3];}
            else if(fault==8){++s.mi.frames;s.mi.suspended=1;}
            else if(fault==9){++s.mi.frames;++s.si.generation;s.mi.generation=s.si.generation;}
            else --s.mi.frames;
            if(fault==3)s.mi.suspended=1;
            if(fault==2 || fault==4)b.done[0]=1;
            CHECK(pump(&b)==-1 && ssa_coop_audio_device_info(b.device,&info)==1 && info.error);
            uint64_t frames=s.mi.frames;CHECK(pump(&b)==-1 && s.mi.frames==frames);
            intact(&b);b.fault=0;CHECK(ssa_coop_audio_device_close(&b.device)==1);compared+=b.compared;reentries+=b.reenter;++cases;
        }
    }
    printf("PASS audio queue: %u cases, 6000 pump cycles, %llu compared frames, %u rejected reentries; retained buffers, gain, epochs, detach, pause and injected failures\n",cases,(unsigned long long)compared,reentries);return 0;
}
