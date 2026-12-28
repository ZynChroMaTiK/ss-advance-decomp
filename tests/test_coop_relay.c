#define main relay_prior_agreement_main
#include "test_coop_agreement.c"
#undef main
#include "ssa/coop_relay.h"
#include "../src/coop_agreement_internal.h"
#undef CHECK
#define CHECK(x) do{if(!(x)){fprintf(stderr,"relay line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned relay_cases,relay_batches,relay_ahead,relay_duplicates;
static SsaCoopMoveCommand relay_input(unsigned slot,uint32_t tick){SsaCoopMoveCommand c={0};unsigned v=slot+tick;
    c.keys=((v&63)<<4)|((v&64)?0x10000:0);c.yaw_delta=(int32_t)((v*997)%65536)-32768;c.jump_down=v&1;c.controls_enabled=(v>>1)&1;
    c.weapon=v%11;c.fire_held=(v>>2)&1;c.fire_pressed=(v>>3)&1;return c;}
static void relay_equal(const SsaCoopMoveCommand *a,const SsaCoopMoveCommand *b){CHECK(a->keys==b->keys && a->yaw_delta==b->yaw_delta &&
    a->jump_down==b->jump_down && a->controls_enabled==b->controls_enabled && a->weapon==b->weapon && a->fire_held==b->fire_held && a->fire_pressed==b->fire_pressed);}
typedef struct RelayTeam {SsaCoopRelay *s[16];Relay wire[15];unsigned players;uint64_t now,admitted[16];} RelayTeam;
static void team_poll(RelayTeam *t){
    for(unsigned i=1;i<t->players;++i)relay_pump(&t->wire[i-1]);
    for(unsigned i=0;i<t->players;++i)if(t->s[i]){CHECK(ssa_coop_relay_poll(t->s[i],t->now)==0);
        if(!t->admitted[i] && ssa_coop_relay_info(t->s[i]).agreement.state==SSA_COOP_AGREEMENT_AGREED)t->admitted[i]=t->now;}
}
static void team_open(RelayTeam *t,unsigned players,unsigned ff){memset(t,0,sizeof *t);t->players=players;SsaCoopAgreementDescriptor d=descriptor(players,ff);
    t->s[0]=ssa_coop_relay_host(0,&d,0);CHECK(t->s[0]);
    for(unsigned slot=players-1;slot;--slot){uint16_t p=relay_open(&t->wire[slot-1],ssa_coop_relay_port(t->s[0]));t->s[slot]=ssa_coop_relay_join("127.0.0.1",p,&d,slot,0);CHECK(t->s[slot]);}
    memset(&d,0,sizeof d);
    SsaCoopMoveCommand c={0};CHECK(ssa_coop_relay_submit(t->s[0],2+ff,0,&c)==0);
    for(t->now=5;t->now<29000;t->now+=5){team_poll(t);unsigned all=0;for(unsigned i=0;i<players;++i)all+=t->admitted[i]!=0;if(all==players)break;}CHECK(t->now<29000);
}
static void team_close(RelayTeam *t){for(unsigned i=0;i<t->players;++i)ssa_coop_relay_close(t->s[i]);
    for(unsigned i=1;i<t->players;++i){relay_duplicates+=t->wire[i-1].duplicates;CHECK(t->wire[i-1].duplicates);CLOSE(t->wire[i-1].socket);}++relay_cases;}
static void exchange(unsigned players,unsigned ff){RelayTeam t;team_open(&t,players,ff);uint64_t start=t.now,hold_until=start+300;
    unsigned max_ahead=0,loss=0;for(;t.now<start+20000;t.now+=5){team_poll(&t);unsigned done=0;
        for(unsigned j=players;j;--j){unsigned i=j-1;SsaCoopRelayInfo info=ssa_coop_relay_info(t.s[i]);uint32_t tick=info.commands.tick;
            if(tick>=64){++done;continue;}
            SsaCoopMoveCommand c=relay_input(i,tick),batch[16];CHECK(ssa_coop_relay_submit(t.s[i],2+ff,tick,&c)>=0);
            CHECK(ssa_coop_relay_submit(t.s[i],3+ff,tick,&c)==-1);
            if(!i && t.now<hold_until)continue;
            int result=ssa_coop_relay_take(t.s[i],batch,players);CHECK(result>=0);if(!result)continue;
            for(unsigned p=0;p<players;++p){SsaCoopMoveCommand expected=relay_input(p,tick);relay_equal(&batch[p],&expected);}
            CHECK(ssa_coop_relay_commit(t.s[i],2+ff,tick+1)==-1 && ssa_coop_relay_commit(t.s[i],2+ff,tick)==1);++relay_batches;
            if(i && ssa_coop_relay_info(t.s[0]).commands.tick<tick+1)++max_ahead;
        }
        if(!loss && ssa_coop_relay_info(t.s[0]).commands.tick>=16){for(unsigned i=1;i<players;++i)t.wire[i-1].dropped&=~((1u<<4)|(1u<<5));loss=1;hold_until=t.now+300;}
        if(done==players)break;
    }CHECK(t.now<start+20000 && max_ahead && loss);relay_ahead+=max_ahead;
    /* Later extra joins cannot displace an admitted canonical slot. */
    SsaCoopAgreementDescriptor d=descriptor(players,ff);SsaCoopRelay *extra=ssa_coop_relay_join("127.0.0.1",ssa_coop_relay_port(t.s[0]),&d,1,t.now);CHECK(extra);
    uint64_t end=t.now+500;for(;t.now<end;t.now+=5){team_poll(&t);(void)ssa_coop_relay_poll(extra,t.now);}ssa_coop_relay_close(extra);
    ssa_coop_relay_close(t.s[players-1]);t.s[players-1]=NULL;
    for(end=t.now+3000;t.now<end && !ssa_coop_relay_info(t.s[0]).failure;t.now+=5){for(unsigned i=1;i<players;++i)relay_pump(&t.wire[i-1]);
        for(unsigned i=0;i+1<players;++i)(void)ssa_coop_relay_poll(t.s[i],t.now);}
    CHECK(ssa_coop_relay_info(t.s[0]).failure==SSA_COOP_RELAY_NETWORK && ssa_coop_relay_info(t.s[0]).agreement.failure==SSA_COOP_AGREEMENT_LEFT);team_close(&t);
}
static void deadlines(void){
    for(unsigned taken=0;taken<2;++taken){RelayTeam t;team_open(&t,2,0);
        if(taken){SsaCoopMoveCommand c={0},batch[16];for(unsigned i=0;i<2;++i)CHECK(ssa_coop_relay_submit(t.s[i],2,0,&c)==1);
            for(unsigned i=0;i<1000 && ssa_coop_relay_info(t.s[0]).commands.state!=SSA_COOP_COMMAND_READY;++i,t.now+=5)team_poll(&t);
            CHECK(ssa_coop_relay_take(t.s[0],batch,2)==1);}
        uint64_t deadline=t.admitted[0]+30000;
        for(;t.now<deadline-1;t.now+=5)team_poll(&t);
        CHECK(ssa_coop_relay_poll(t.s[0],deadline)==-1 && ssa_coop_relay_info(t.s[0]).failure==SSA_COOP_RELAY_STALLED);
        ssa_coop_relay_fail(t.s[0]);CHECK(ssa_coop_relay_poll(t.s[0],0)==-1 && ssa_coop_relay_info(t.s[0]).failure==SSA_COOP_RELAY_STALLED);team_close(&t);
    }
    RelayTeam t;team_open(&t,2,1);CHECK(ssa_coop_relay_poll(t.s[1],t.now-1)==-1 && ssa_coop_relay_info(t.s[1]).failure==SSA_COOP_RELAY_CLOCK);team_close(&t);
}
typedef struct StreamRaw {SsaCoopRelay *s;SsaNet *peer;uint64_t now;unsigned guest,connected,d,c,r,start,input;uint8_t command[148];size_t size;SsaCoopAgreementDescriptor descriptor;} StreamRaw;
static int stream_raw_poll(StreamRaw *r){SsaNetEvent e;int result;
    while((result=ssa_net_poll(r->peer,r->now,&e))>0){if(e.type==SSA_NET_CONNECTED)r->connected=1;
        if(e.type==SSA_NET_MESSAGE_RECEIVED){if(e.size>=20 && !memcmp(e.data,"SSACMD01",8)){memcpy(r->command,e.data,e.size);r->size=e.size;r->input=1;}
            else{r->d+=e.data[0]=='D';r->c+=e.data[0]=='C';r->r+=e.data[0]=='R';r->start+=e.data[0]=='S';}}}
    CHECK(result==0);return ssa_coop_relay_poll(r->s,r->now);
}
static void stream_raw_send(StreamRaw *r,const void *p,size_t n,unsigned datagram){int result=0;
    for(unsigned i=0;i<100 && !result;++i,r->now+=5){result=datagram?ssa_net_send_datagram(r->peer,0,p,n):ssa_net_send(r->peer,0,p,n);CHECK(result>=0);if(!result)CHECK(stream_raw_poll(r)==0);}CHECK(result==1);
}
static StreamRaw stream_raw_open(unsigned guest){StreamRaw r={0};r.guest=guest;r.descriptor=descriptor(2,0);
    if(guest){r.peer=ssa_net_host(0,SSA_COOP_STREAM_PROTOCOL,0);CHECK(r.peer);r.s=ssa_coop_relay_join("127.0.0.1",ssa_net_port(r.peer),&r.descriptor,1,0);}
    else{r.s=ssa_coop_relay_host(0,&r.descriptor,0);CHECK(r.s);r.peer=ssa_net_join("127.0.0.1",ssa_coop_relay_port(r.s),SSA_COOP_STREAM_PROTOCOL,0);}
    CHECK(r.s && r.peer);for(;r.now<3000 && !r.d;r.now+=5)CHECK(stream_raw_poll(&r)==0);CHECK(r.connected && r.d);return r;
}
static void stream_raw_descriptor(StreamRaw *r,uint8_t p[98]){p[0]='D';p[1]=(uint8_t)!r->guest;memcpy(p+2,r->descriptor.bytes,96);memcpy(p+2,"SSACNET2",8);
    for(unsigned i=0;i<4;++i)p[10+i]=(uint8_t)(SSA_COOP_STREAM_PROTOCOL>>(8*i));}
static void stream_raw_admit(StreamRaw *r){uint8_t p[98];stream_raw_descriptor(r,p);stream_raw_send(r,p,sizeof p,0);
    if(r->guest){uint8_t count[2]={'C',2};stream_raw_send(r,count,2,0);for(unsigned i=0;i<1000 && !r->r;++i,r->now+=5)CHECK(stream_raw_poll(r)==0);CHECK(r->r);stream_raw_send(r,"S",1,0);}
    else{for(unsigned i=0;i<1000 && !r->c;++i,r->now+=5)CHECK(stream_raw_poll(r)==0);CHECK(r->c);stream_raw_send(r,"R",1,0);}
    for(unsigned i=0;i<1000 && ssa_coop_relay_info(r->s).agreement.state!=SSA_COOP_AGREEMENT_AGREED;++i,r->now+=5)CHECK(stream_raw_poll(r)==0);
    CHECK(ssa_coop_relay_info(r->s).agreement.state==SSA_COOP_AGREEMENT_AGREED);
}
static void stream_raw_failure(StreamRaw *r){uint64_t end=r->now+3000;
    for(;r->now<end && !ssa_coop_relay_info(r->s).failure;r->now+=5)(void)stream_raw_poll(r);
    SsaCoopRelayInfo i=ssa_coop_relay_info(r->s);CHECK(i.failure && i.agreement.state==SSA_COOP_AGREEMENT_FAILED && !i.commands.tick);
    CHECK(i.failure==SSA_COOP_RELAY_PROTOCOL || (i.failure==SSA_COOP_RELAY_NETWORK &&
        (i.agreement.failure==SSA_COOP_AGREEMENT_PROTOCOL || i.agreement.failure==SSA_COOP_AGREEMENT_CONTENT)));
    ssa_coop_relay_fail(r->s);CHECK(ssa_coop_relay_info(r->s).failure==i.failure);
    ssa_coop_relay_close(r->s);ssa_net_close(r->peer);++relay_cases;
}
static size_t stream_packet(StreamRaw *r,uint8_t *p){
    SsaCoopMoveCommand own=relay_input(r->guest,0);CHECK(ssa_coop_relay_submit(r->s,2,0,&own)==1);
    SsaCoopCommands *c=ssa_coop_commands_open(2,!r->guest,2,0);CHECK(c);SsaCoopMoveCommand other=relay_input(!r->guest,0);CHECK(ssa_coop_commands_submit(c,&other)==1);
    if(r->guest){for(unsigned i=0;i<1000 && !r->input;++i,r->now+=5)CHECK(stream_raw_poll(r)==0);CHECK(r->input && ssa_coop_commands_receive(c,1,r->command,r->size)==1);}
    size_t n=0;CHECK(ssa_coop_commands_outgoing(c,r->guest,p,148,&n)==1);ssa_coop_commands_close(c);return n;
}
static void stream_malformed(void){
    for(unsigned guest=0;guest<2;++guest){
        for(unsigned offset=0;offset<96;++offset){StreamRaw r=stream_raw_open(guest);uint8_t p[98];stream_raw_descriptor(&r,p);p[2+offset]^=1;stream_raw_send(&r,p,sizeof p,0);stream_raw_failure(&r);}
        for(unsigned mode=0;mode<176;++mode){StreamRaw r=stream_raw_open(guest);stream_raw_admit(&r);uint8_t p[150]={0};size_t n=stream_packet(&r,p);
            if(mode<150){if(!mode || mode==n){ssa_coop_relay_close(r.s);ssa_net_close(r.peer);continue;}n=mode;}
            else if(mode<170)p[mode-150]^=0x80;
            else if(mode==170)p[20]=1;
            else if(mode==171)p[26]=0x80;
            else if(mode==172)p[n-1]=11;
            else if(mode==173){if(guest)p[32]^=1;else p[18]=0;}
            else if(mode==175){stream_raw_send(&r,p,n,0);}
            stream_raw_send(&r,p,n,mode==174);stream_raw_failure(&r);
        }
        /* A command before the admission barrier is never interpreted as input. */
        StreamRaw r=stream_raw_open(guest);uint8_t p[28]={0};memcpy(p,"SSACMD01",8);stream_raw_send(&r,p,sizeof p,0);stream_raw_failure(&r);
    }
}
static void stream_domains(void){const uint32_t domains[]={SSA_COOP_NET_PROTOCOL,UINT32_C(0x5353410f),UINT32_C(0x5353410f)^UINT32_C(0x4d4f4401)};
    for(unsigned k=0;k<3;++k){SsaCoopAgreementDescriptor d=descriptor(2,0);SsaCoopRelay *s=ssa_coop_relay_host(0,&d,0);CHECK(s);
        SsaNet *p=ssa_net_join("127.0.0.1",ssa_coop_relay_port(s),domains[k],0);CHECK(p);
        for(uint64_t now=0;now<11000;now+=100){SsaNetEvent e;CHECK(ssa_coop_relay_poll(s,now)==0);int r;while((r=ssa_net_poll(p,now,&e))>0)CHECK(e.type!=SSA_NET_CONNECTED);CHECK(r==0);}
        CHECK(ssa_coop_relay_info(s).agreement.matched==1);ssa_net_close(p);ssa_coop_relay_close(s);++relay_cases;
    }
}
static void stream_future(void){
    for(unsigned mode=0;mode<5;++mode){StreamRaw r=stream_raw_open(0);stream_raw_admit(&r);uint8_t p[148];size_t n=stream_packet(&r,p);
        if(mode!=4){stream_raw_send(&r,p,n,0);for(unsigned i=0;i<1000 && !r.input;++i,r.now+=5)CHECK(stream_raw_poll(&r)==0);CHECK(r.input);}
        SsaCoopCommands *c=ssa_coop_commands_open(2,1,2,1);SsaCoopMoveCommand input=relay_input(1,1);CHECK(c && ssa_coop_commands_submit(c,&input)==1);
        CHECK(ssa_coop_commands_outgoing(c,0,p,sizeof p,&n)==1);ssa_coop_commands_close(c);
        if(mode==0)stream_raw_send(&r,p,n,0); /* duplicate buffered future input */
        else if(mode==1)p[26]=0x80;
        else if(mode==2)p[18]=0;
        else if(mode==3)p[12]=2;
        stream_raw_send(&r,p,n,0);stream_raw_failure(&r);
    }
}
int main(void){for(unsigned ff=0;ff<2;++ff){exchange(2,ff);exchange(4,ff);exchange(16,ff);}deadlines();stream_malformed();stream_domains();stream_future();
    printf("PASS co-op relay: %u cases, %u canonical UDP batches, %u guest-ahead observations, %u duplicated reliable packets; roster/epoch binding, bounded lookahead, deadlines, malformed messages and legacy isolation\n",relay_cases,relay_batches,relay_ahead,relay_duplicates);return 0;}
