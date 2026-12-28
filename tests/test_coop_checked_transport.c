/* Actual checked owner, agreement, command codec, verifier and UDP sockets.
 * Only the native session boundary and descriptor source are substituted. */
#include "net_test_relay.h"
#include "ssa/coop_checked.h"
#include "../src/coop_agreement_internal.h"
#include "../src/coop_transition_internal.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"checked transport line%d: %s\n",__LINE__,#x);exit(1);}}while(0)

struct SsaCoopSession {SsaNativeGame game;SsaCoopSessionInfo info;unsigned rate;uint64_t frames;};
static unsigned fault,opens,closed,steps,rounds,rejects,terminal;
static unsigned staging_fault,prepared,published,discarded;
struct SsaCoopTransition {SsaCoopSession *owner;};
int ssa_coop_session_at_exit(const SsaCoopSession *s){(void)s;return 0;}
int ssa_coop_prepare(SsaCoopSession *s,uint32_t gen,uint32_t tick,unsigned advance,
                     const SsaLoadControl *control,SsaCoopTransition **out,SsaCoopDigest *digest){
    CHECK(!advance && !*out && s->info.status==SSA_COOP_SESSION_FATAL && gen==2 && tick==3);
    if(!ssa_load_continue(control) || (staging_fault==1 && s->info.observer))return -1;
    *out=calloc(1,sizeof **out);CHECK(*out);(*out)->owner=s;++prepared;
    memset(digest,0,sizeof *digest);digest->value[1]=SSA_COOP_SESSION_ACTIVE;
    if(staging_fault==2 && s->info.observer)digest->value[2]=1;
    return 1;
}
void ssa_coop_discard(SsaCoopTransition **handle){
    if(*handle){free(*handle);*handle=NULL;++discarded;}
}
int ssa_coop_publish(SsaCoopSession *s,SsaCoopTransition **handle){
    CHECK(*handle && (*handle)->owner==s && s->info.generation==2 && s->info.tick==3);
    s->info.generation=3;s->info.tick=0;s->info.status=SSA_COOP_SESSION_ACTIVE;
    free(*handle);*handle=NULL;++published;return 1;
}
static SsaCoopAgreementDescriptor descriptor(unsigned n){
    SsaCoopAgreementDescriptor d={{0}};
    memcpy(d.bytes,"SSACNET1",8);
    for(unsigned i=0;i<4;++i)d.bytes[8+i]=(uint8_t)(SSA_COOP_NET_PROTOCOL>>(8*i));
    d.bytes[12]=(uint8_t)n;d.bytes[17]=1;d.bytes[20]=2;d.bytes[24]=d.bytes[56]=1;
    return d;
}
int ssa_coop_session_open(SsaCoopSession **out,const void *data,size_t size,unsigned map,unsigned observer,
                          const uint8_t *rom,size_t rn,const SsaLoadControl *control){
    (void)control;(void)rom;(void)rn;(void)size;
    SsaCoopSession *s=calloc(1,sizeof *s);CHECK(s);++opens;
    s->info.generation=1;s->info.map=map;s->info.observer=observer;s->info.status=SSA_COOP_SESSION_ACTIVE;
    s->info.players=*(const uint8_t *)data;
    for(unsigned i=0;i<s->info.players;++i)s->game.players[i].inventory.health=100;
    *out=s;return 1;
}
int ssa_coop_session_close(SsaCoopSession **p){if(*p){free(*p);*p=NULL;++closed;}return 1;}
int ssa_coop_session_info(const SsaCoopSession *s,SsaCoopSessionInfo *out){*out=s->info;return 1;}
int ssa_coop_session_music_info(const SsaCoopSession *s,SsaCoopMusicInfo *out){
    memset(out,0,sizeof *out);out->suspended=s->info.status!=SSA_COOP_SESSION_ACTIVE;
    out->generation=s->info.generation;out->tick=s->info.tick;out->frames=s->frames;
    out->enabled=!!s->rate;out->sample_rate=s->rate;return 1;
}
int ssa_coop_session_gameplay_music_start(SsaCoopSession *s,uint32_t g,uint32_t t,unsigned rate,const SsaLoadControl *control){
    CHECK(g==s->info.generation && t==s->info.tick && !control && !s->rate);s->rate=rate;return 1;
}
int ssa_coop_session_levels(SsaCoopSession *s,unsigned music,unsigned sounds){
    return s->rate && !s->frames && music<=100 && sounds<=100?1:-1;
}
int ssa_coop_session_music_stop(SsaCoopSession *s,uint32_t g,uint32_t t){
    CHECK(g==s->info.generation && t==s->info.tick);s->rate=0;return 1;
}
int ssa_coop_session_music_render(SsaCoopSession *s,uint32_t g,uint32_t t,int16_t *pcm,size_t frames){
    CHECK(g==s->info.generation && t==s->info.tick && s->rate==8000 && s->info.status==SSA_COOP_SESSION_ACTIVE);
    memset(pcm,0,frames*2*sizeof *pcm);s->frames+=frames;return 1;
}
int ssa_coop_session_sounds_info(const SsaCoopSession *s,SsaCoopSoundInfo *out){
    memset(out,0,sizeof *out);out->enabled=!!s->rate;return 1;
}
#define CONSUMER(name) int ssa_coop_session_##name##_set(SsaCoopSession *s,uint32_t g,uint32_t t,unsigned enabled){ \
    CHECK(s->rate && g==s->info.generation && t==s->info.tick && enabled);return 1;}
CONSUMER(sounds)
CONSUMER(footsteps)
CONSUMER(player_sounds)
CONSUMER(enemy_sounds)
CONSUMER(mover_sounds)
CONSUMER(damage_sounds)
CONSUMER(effect_sounds)
#undef CONSUMER
typedef struct TestAudio {SsaCoopChecked *owner;unsigned blocks,resets,closed;} TestAudio;
static int sink_ready(void *v,unsigned i){(void)v;(void)i;return 0;}
static int sink_write(void *v,unsigned i,const int16_t *p,unsigned n){
    TestAudio *a=v;
    CHECK(!ssa_coop_checked_game(a->owner) && ssa_coop_checked_close(&a->owner)==-1);
    CHECK(p && n==80 && i==a->blocks);++a->blocks;return 1;
}
static int sink_reset(void *v){TestAudio *a=v;++a->resets;return 1;}
static int sink_close(void *v){TestAudio *a=v;++a->closed;return 1;}
int ssa_coop_session_lifecycle_start(SsaCoopSession *s,uint32_t g,uint32_t t){
    CHECK(g==1 && !t);s->info.player_lifecycle=1;++s->info.generation;return 1;
}
int ssa_coop_session_friendly_fire_set(SsaCoopSession *s,uint32_t g,uint32_t t,unsigned ff){
    CHECK(g==s->info.generation && !t && !ff);return 1;
}
int ssa_coop_agreement_describe(SsaCoopSession *s,SsaCoopAgreementDescriptor *d){*d=descriptor(s->info.players);return 1;}
SsaNativeGame *ssa_coop_session_game(SsaCoopSession *s){return &s->game;}
int ssa_coop_session_digest(const SsaCoopSession *s,uint32_t gen,uint32_t tick,SsaCoopDigest *out){
    CHECK(gen==s->info.generation && tick==s->info.tick);
    if(fault==3 && tick==1)return -1;
    memset(out,0,sizeof *out);out->value[0]=(uint8_t)tick;out->value[1]=(uint8_t)s->info.status;
    if(fault==2 && tick==3 && s->info.observer==1)out->value[2]=1;
    return 1;
}
int ssa_coop_session_respawn(SsaCoopSession *s,uint32_t gen,uint32_t tick,unsigned slot){
    (void)s;(void)gen;(void)tick;(void)slot;CHECK(0);return -1;
}
int ssa_coop_session_step(SsaCoopSession *s,uint32_t gen,uint32_t tick,const SsaCoopMoveCommand *batch,unsigned count){
    CHECK(gen==2 && tick==s->info.tick && count==s->info.players);
    for(unsigned i=0;i<count;++i)CHECK(batch[i].yaw_delta==(int32_t)(tick+i));
    ++steps;++s->info.tick;
    if(fault==1 && tick==2){s->info.status=SSA_COOP_SESSION_FATAL;return SSA_COOP_TRAVERSE_FATAL;}
    return 1;
}
static SsaCoopCheckedInfo info(SsaCoopChecked *p){SsaCoopCheckedInfo i;CHECK(ssa_coop_checked_info(p,&i)==1);return i;}
static SsaCoopChecked *start(unsigned n,unsigned i,uint16_t port){
    uint8_t source=(uint8_t)n;SsaCoopChecked *c=NULL;
    SsaCoopConnectionConfig cfg={&source,1,&source,0x800000,0,i,0};
    CHECK(ssa_coop_checked_open(&c,&cfg,i?"127.0.0.1":NULL,port,0,NULL)==1);return c;
}
static void run(unsigned n,unsigned mode){
    fault=mode;SsaCoopChecked *p[16];Relay wire[15];
    p[0]=start(n,0,0);
    TestAudio audio={p[0],0,0,0};
    SsaCoopAudioSink sink={&audio,sink_ready,sink_write,sink_reset,sink_close};
    CHECK(ssa_coop_checked_audio_open(p[0],2,0,8000,100,&sink)==1);
    for(unsigned i=n-1;i;--i)p[i]=start(n,i,relay_open(&wire[i-1],ssa_coop_checked_port(p[0])));
    unsigned done=0,loss=0;
    for(uint64_t now=0;now<25000 && done<n;now+=5){
        done=0;for(unsigned i=1;i<n;++i)relay_pump(&wire[i-1]);
        for(unsigned j=n;j;--j){
            unsigned i=j-1;
            SsaCoopCheckedInfo a=info(p[i]);
            if(mode==3 && a.state==SSA_CHECKED_FAILED){++done;continue;}
            int r=ssa_coop_checked_poll(p[i],now);a=info(p[i]);
            if(r<0){CHECK(mode==3 && (a.failure==SSA_CHECKED_LOCAL || a.failure==SSA_CHECKED_NETWORK));++done;continue;}
            if(r==1){CHECK(a.current.tick==3 && a.state==(mode==1?SSA_CHECKED_FATAL:SSA_CHECKED_DIVERGED));
                CHECK(a.verification.mismatches==(mode==2?2u:0u));++done;continue;}
            if(a.state!=SSA_CHECKED_INPUT)continue;
            unsigned tick=a.current.tick;
            if(!mode && tick==12){++done;continue;}
            CHECK(tick<(mode?3u:12u));
            SsaCoopMoveCommand cmd={0};cmd.yaw_delta=(int32_t)(tick+i);
            CHECK(ssa_coop_checked_submit(p[i],2,tick,&cmd,now)>=0);
            if(!i && now<1500)continue;
            CHECK(ssa_coop_checked_step(p[i],2,tick,now)>=0);
        }
        if(!loss && info(p[0]).current.tick==2){
            for(unsigned i=1;i<n;++i)wire[i-1].dropped&=~((1u<<4)|(1u<<5));
            loss=1;
        }
    }
    CHECK(done==n);++rounds;
    CHECK(audio.blocks==3 && audio.resets==!!mode && !audio.closed);
    for(unsigned i=0;i<n;++i){if(mode)++terminal;CHECK(ssa_coop_checked_close(&p[i])==1);if(i)CLOSE(wire[i-1].socket);}
    CHECK(audio.closed==1);
}
static void malformed(unsigned kind){
    fault=0;SsaCoopChecked *host=start(2,0,0);
    SsaCoopAgreementDescriptor d=descriptor(2);
    SsaCoopAgreement *guest=ssa_coop_checked_stream("127.0.0.1",ssa_coop_checked_port(host),&d,1,0);CHECK(guest);
    uint64_t now=0;SsaNetEvent e;
    for(;now<2000 && ssa_coop_agreement_info(guest).state!=SSA_COOP_AGREEMENT_AGREED;now+=5){
        CHECK(!ssa_coop_checked_poll(host,now));CHECK(!ssa_coop_stream_poll(guest,now,&e));
    }
    CHECK(now<2000 && info(host).state==SSA_CHECKED_VERIFYING);
    uint8_t packet[52]={0};memcpy(packet,"SSACHS01",8);
    packet[8]=2;packet[16]=1;packet[17]=2;packet[18]=1;
    size_t length=52;
    if(kind==0){memcpy(packet,"SSACMD01",8);length=28;}
    else if(kind==1)packet[12]=1;
    else if(kind==2)packet[18]=0;
    else if(kind==3)packet[16]=3;
    else if(kind==4)length=51;
    else if(kind==5)packet[8]=3;
    else if(kind==6)packet[19]=1;
    else if(kind==7)packet[17]=4;
    else if(kind==8)packet[20]=1;
    else if(kind>=9){
        /* Complete a real digest round before injecting invalid input. */
        packet[21]=SSA_COOP_SESSION_ACTIVE;
        CHECK(ssa_coop_stream_send(guest,0,packet,52)==1);
        for(;now<3000;now+=5){
            CHECK(!ssa_coop_checked_poll(host,now));
            int r=ssa_coop_stream_poll(guest,now,&e);CHECK(r>=0);
            if(!r)continue;
            if(e.data[16]==4)break;
            CHECK(e.data[16]==2);
            packet[16]=3;
            CHECK(ssa_coop_stream_send(guest,0,packet,20)==1);
        }
        CHECK(now<3000 && info(host).state==SSA_CHECKED_INPUT);
        memcpy(packet,"SSACMD01",8);packet[16]=1;packet[21]=0;length=28;
        packet[26]=kind==9?16:32; /* living request or reserved flag */
        if(kind==11)memcpy(packet,"SSACTR01",8); /* transition before a wipe/exit */
    }
    unsigned sent=0;
    for(;now<4000;now+=5){
        CHECK(ssa_coop_stream_poll(guest,now,&e)>=0);
        if(sent<(kind==8?2u:1u)){
            int r=ssa_coop_stream_send(guest,0,packet,length);CHECK(r>=0);sent+=(unsigned)r;
        }
        if(ssa_coop_checked_poll(host,now)<0)break;
    }
    SsaCoopCheckedInfo a=info(host);CHECK(now<4000 && a.failure==SSA_CHECKED_PROTOCOL && !a.current.tick);
    if(kind==8){uint8_t table[2][32];CHECK(ssa_coop_checked_table(host,table,2)==1 && table[1][0]==1 && a.verification.mismatches==2);}
    CHECK(ssa_coop_checked_close(&host)==1);ssa_coop_agreement_close(guest);++rejects;
}
/* A valid neutral command must still be rejected if a host adds or drops
 * the guest's own v3 request bit. Use the real verifier on the sending side. */
static void forged_echo(unsigned requested){
    fault=0;
    SsaCoopAgreementDescriptor d=descriptor(2);
    SsaCoopAgreement *host=ssa_coop_checked_stream(NULL,0,&d,0,0);CHECK(host);
    SsaCoopChecked *guest=start(2,1,ssa_coop_agreement_port(host));
    ssa_coop_checked_game(guest)->players[1].inventory.health=0;
    SsaCoopVerify *v=ssa_coop_verify_open(2,0,2,0,0);CHECK(v);
    uint8_t digest[32]={0,SSA_COOP_SESSION_ACTIVE},packet[SSA_COOP_VERIFY_MESSAGE];
    CHECK(!ssa_coop_verify_poll(v,0) && ssa_coop_verify_submit(v,digest)==1);
    unsigned sent=0;
    for(uint64_t now=0;now<4000;now+=5){
        SsaNetEvent e;size_t size;
        CHECK(ssa_coop_verify_poll(v,now)>=0);
        int r=ssa_coop_stream_poll(host,now,&e);CHECK(r>=0);
        if(r && !memcmp(e.data,"SSACMD01",8)){
            CHECK(!sent && e.size==28 && e.data[26]==16*requested);
            memset(packet,0,36);memcpy(packet,"SSACMD01",8);
            packet[8]=2;packet[16]=2;packet[17]=2;packet[34]=(uint8_t)(16*(1-requested));
            CHECK(ssa_coop_stream_send(host,1,packet,36)==1);sent=1;
        }else if(r)CHECK(ssa_coop_verify_receive(v,1,e.data,e.size)==1);
        if(ssa_coop_verify_outgoing(v,1,packet,sizeof packet,&size)==1){
            int queued=ssa_coop_stream_send(host,1,packet,size);CHECK(queued>=0);
            if(queued)CHECK(ssa_coop_verify_sent(v,1)==1);
        }
        if(ssa_coop_checked_poll(guest,now)<0)break;
        SsaCoopCheckedInfo a=info(guest);
        if(a.state==SSA_CHECKED_INPUT && !a.submitted){
            SsaCoopMoveCommand neutral={0};
            CHECK((requested?ssa_coop_checked_respawn(guest,2,0,now):
                   ssa_coop_checked_submit(guest,2,0,&neutral,now))==1);
        }
    }
    SsaCoopCheckedInfo a=info(guest);
    CHECK(sent && a.failure==SSA_CHECKED_PROTOCOL && !a.current.tick && !a.requested && !a.respawned);
    CHECK(ssa_coop_checked_close(&guest)==1);ssa_coop_agreement_close(host);ssa_coop_verify_close(v);++rejects;
}
static void staging(unsigned mode){
    fault=1;staging_fault=mode;
    SsaCoopChecked *p[2];p[0]=start(2,0,0);p[1]=start(2,1,ssa_coop_checked_port(p[0]));
    unsigned done=0;uint64_t now=0;
    for(;now<10000 && done<2;now+=5){
        done=0;
        for(unsigned i=0;i<2;++i){
            CHECK(ssa_coop_checked_poll(p[i],now)>=0);
            SsaCoopCheckedInfo a=info(p[i]);
            if(a.state==SSA_CHECKED_INPUT){
                if(a.current.generation==3){
                    CHECK(mode==1 && !a.current.tick && !a.attempt && !a.voted);++done;continue;
                }
                SsaCoopMoveCommand cmd={0};cmd.yaw_delta=(int32_t)(a.current.tick+i);
                CHECK(ssa_coop_checked_submit(p[i],2,a.current.tick,&cmd,now)>=0);
                CHECK(ssa_coop_checked_step(p[i],2,a.current.tick,now)>=0);
            }else if(a.state==SSA_CHECKED_FATAL){
                CHECK(a.current.generation==2 && a.current.tick==3 && a.attempt);
                if(mode>=3){++done;continue;}
                if(a.attempt==2){CHECK(mode==1 && a.rejected==2);staging_fault=0;}
                if(!a.voted)CHECK(ssa_coop_checked_transition(p[i],2,3,a.attempt,1,now,NULL)==
                                  ((mode==1 && a.attempt==1 && i)?2:1));
            }else if(a.state==SSA_CHECKED_DIVERGED){
                CHECK(mode==2 && a.current.generation==2 && a.current.tick==3 && a.verification.mismatches==2);
                uint8_t table[2][32];CHECK(ssa_coop_checked_table(p[i],table,2)==1 && table[1][2]==1);
                ++done;
            }
        }
    }
    CHECK(done==2);
    if(mode>=3){
        CHECK(ssa_coop_checked_transition(p[0],2,3,1,1,now,NULL)==1);
        if(mode==3){
            CHECK(ssa_coop_checked_poll(p[0],now+30000)==-1 && info(p[0]).failure==SSA_CHECKED_TIMEOUT);
        }else{
            CHECK(ssa_coop_checked_close(&p[1])==1);
            for(;now<20000 && ssa_coop_checked_poll(p[0],now)>=0;now+=5){}
            CHECK(info(p[0]).failure==SSA_CHECKED_NETWORK);
        }
        CHECK(info(p[0]).current.generation==2 && info(p[0]).current.tick==3);
    }
    for(unsigned i=0;i<2;++i)CHECK(ssa_coop_checked_close(&p[i])==1);
}
int main(void){
    for(unsigned n=2;n<=16;++n)for(unsigned mode=0;mode<4;++mode)run(n,mode);
    for(unsigned k=0;k<12;++k)malformed(k);
    forged_echo(0);forged_echo(1);
    for(unsigned mode=1;mode<=4;++mode)staging(mode);
    CHECK(prepared==7 && published==2 && discarded==5);
    printf("PASS transition faults: %u prepared, %u published, %u discarded\n",prepared,published,discarded);
    CHECK(opens==closed);
    printf("PASS checked transport: %u teams, %u synthetic steps, %u terminal peers, %u protocol rejects, %u closed worlds\n",rounds+4,steps,terminal,rejects,closed);
    return 0;
}
