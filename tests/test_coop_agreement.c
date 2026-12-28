#include "ssa/coop_agreement.h"
#include "ssa/net.h"
#include "net_test_relay.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"agreement line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned cases,matched_players,retransmissions;
static SsaCoopAgreementDescriptor descriptor(unsigned players,unsigned ff){
    SsaCoopAgreementDescriptor d={{0}};memcpy(d.bytes,"SSACNET1",8);
    for(unsigned i=0;i<4;++i)d.bytes[8+i]=(uint8_t)(SSA_COOP_NET_PROTOCOL>>(8*i));
    d.bytes[12]=(uint8_t)players;d.bytes[16]=(uint8_t)ff;d.bytes[17]=1;d.bytes[20]=(uint8_t)(2+ff);
    for(unsigned i=0;i<64;++i)d.bytes[24+i]=(uint8_t)(i+1);
    return d;
}
static void match(unsigned players,unsigned ff){
    SsaCoopAgreementDescriptor d=descriptor(players,ff),copy=d;SsaCoopAgreement *s[16]={0};Relay relay[15];uint64_t now;
    s[0]=ssa_coop_agreement_host(0,&d,0);CHECK(s[0]);
    for(unsigned i=1;i<players;++i){unsigned slot=players-i;uint16_t port=relay_open(&relay[i-1],ssa_coop_agreement_port(s[0]));
        s[i]=ssa_coop_agreement_join("127.0.0.1",port,&d,slot,0);CHECK(s[i]);}
    memset(&d,0,sizeof d); /* Every participant owns its descriptor snapshot. */
    for(now=0;now<29000;now+=5){unsigned agreed=0;
        for(unsigned i=1;i<players;++i)relay_pump(&relay[i-1]);
        for(unsigned i=0;i<players;++i){CHECK(ssa_coop_agreement_poll(s[i],now)==0);SsaCoopAgreementInfo info=ssa_coop_agreement_info(s[i]);
            CHECK(info.local==(i?players-i:0) && info.players==players && !info.failure);
            if(info.state==SSA_COOP_AGREEMENT_AGREED){CHECK(info.matched==players && info.connected==players);++agreed;}}
        if(agreed==players)break;
    }
    CHECK(now<29000);matched_players+=players;
    /* Extra guests cannot displace any admitted authored slot. */
    SsaCoopAgreement *extra=ssa_coop_agreement_join("127.0.0.1",ssa_coop_agreement_port(s[0]),&copy,1,now);CHECK(extra);
    uint64_t end=now+1500;for(;now<end;now+=5){for(unsigned i=1;i<players;++i)relay_pump(&relay[i-1]);
        for(unsigned i=0;i<players;++i)CHECK(ssa_coop_agreement_poll(s[i],now)==0);
        (void)ssa_coop_agreement_poll(extra,now);}
    ssa_coop_agreement_close(extra);
    ssa_coop_agreement_close(s[players-1]);s[players-1]=NULL;
    end=now+2000;for(;now<end && ssa_coop_agreement_info(s[0]).state!=SSA_COOP_AGREEMENT_FAILED;now+=5){
        for(unsigned i=1;i<players;++i)relay_pump(&relay[i-1]);
        for(unsigned i=0;i+1<players;++i)(void)ssa_coop_agreement_poll(s[i],now);}
    CHECK(ssa_coop_agreement_info(s[0]).failure==SSA_COOP_AGREEMENT_LEFT);
    CHECK(ssa_coop_agreement_poll(s[0],now)==-1 && ssa_coop_agreement_info(s[0]).failure==SSA_COOP_AGREEMENT_LEFT);
    for(unsigned i=0;i+1<players;++i)ssa_coop_agreement_close(s[i]);
    for(unsigned i=1;i<players;++i){CHECK(relay[i-1].duplicates && (relay[i-1].dropped&0x3e)==0x3e);retransmissions+=relay[i-1].duplicates;CLOSE(relay[i-1].socket);}
    ++cases;
}
static void mismatch(unsigned offset){SsaCoopAgreementDescriptor a=descriptor(2,0),b=a;b.bytes[offset]^=1;
    SsaCoopAgreement *host=ssa_coop_agreement_host(0,&a,0),*guest=ssa_coop_agreement_join("127.0.0.1",ssa_coop_agreement_port(host),&b,1,0);CHECK(host);
    if(guest){for(uint64_t now=0;now<5000 && ssa_coop_agreement_info(host).state!=SSA_COOP_AGREEMENT_FAILED;now+=5){(void)ssa_coop_agreement_poll(host,now);(void)ssa_coop_agreement_poll(guest,now);}
        CHECK(ssa_coop_agreement_info(host).state==SSA_COOP_AGREEMENT_FAILED && ssa_coop_agreement_info(guest).state!=SSA_COOP_AGREEMENT_AGREED);}
    ssa_coop_agreement_close(host);ssa_coop_agreement_close(guest);++cases;
}
typedef struct Raw {SsaCoopAgreement *admission;SsaNet *peer;uint64_t now;unsigned connected,seen_d,seen_c,seen_s;SsaCoopAgreementDescriptor descriptor;} Raw;
static int raw_poll(Raw *r){SsaNetEvent e;int result;
    while((result=ssa_net_poll(r->peer,r->now,&e))>0){if(e.type==SSA_NET_CONNECTED)r->connected=1;
        if(e.type==SSA_NET_MESSAGE_RECEIVED){r->seen_d+=e.data[0]=='D';r->seen_c+=e.data[0]=='C';r->seen_s+=e.data[0]=='S';}}
    CHECK(result==0);return ssa_coop_agreement_poll(r->admission,r->now);
}
static Raw raw_open(unsigned guest,unsigned players){Raw r={0};r.descriptor=descriptor(players,0);
    if(guest){r.peer=ssa_net_host(0,SSA_COOP_NET_PROTOCOL,0);CHECK(r.peer);r.admission=ssa_coop_agreement_join("127.0.0.1",ssa_net_port(r.peer),&r.descriptor,1,0);}
    else{r.admission=ssa_coop_agreement_host(0,&r.descriptor,0);CHECK(r.admission);r.peer=ssa_net_join("127.0.0.1",ssa_coop_agreement_port(r.admission),SSA_COOP_NET_PROTOCOL,0);}
    CHECK(r.peer && r.admission);for(;r.now<3000 && !r.seen_d;r.now+=5)CHECK(raw_poll(&r)==0);CHECK(r.seen_d && r.connected);return r;
}
static void raw_send(Raw *r,const void *p,size_t n,unsigned datagram){
    uint64_t end=r->now+3000;int sent=0;for(;r->now<end && !sent;r->now+=5){CHECK(raw_poll(r)==0);sent=datagram?ssa_net_send_datagram(r->peer,0,p,n):ssa_net_send(r->peer,0,p,n);CHECK(sent>=0);}CHECK(sent==1);
}
static void raw_descriptor(Raw *r,unsigned slot){uint8_t p[98];p[0]='D';p[1]=(uint8_t)slot;memcpy(p+2,r->descriptor.bytes,96);raw_send(r,p,sizeof p,0);}
static void raw_close(Raw *r){ssa_coop_agreement_close(r->admission);ssa_net_close(r->peer);++cases;}
static void raw_failure(Raw *r,unsigned reason){uint64_t end=r->now+3000;
    for(;r->now<end && ssa_coop_agreement_info(r->admission).state!=SSA_COOP_AGREEMENT_FAILED;r->now+=5)(void)raw_poll(r);
    CHECK(ssa_coop_agreement_info(r->admission).failure==reason);CHECK(ssa_coop_agreement_poll(r->admission,r->now)==-1);raw_close(r);
}
static void malformed(void){
    for(unsigned guest=0;guest<2;++guest)for(unsigned offset=0;offset<96;++offset){
        Raw r=raw_open(guest,2);uint8_t p[98];p[0]='D';p[1]=(uint8_t)!guest;
        memcpy(p+2,r.descriptor.bytes,96);p[2+offset]^=1;raw_send(&r,p,sizeof p,0);
        raw_failure(&r,SSA_COOP_AGREEMENT_CONTENT);
    }
    for(unsigned guest=0;guest<2;++guest)for(unsigned mode=0;mode<10;++mode){Raw r=raw_open(guest,2);uint8_t p[99]={0};p[0]='D';p[1]=(uint8_t)!guest;memcpy(p+2,r.descriptor.bytes,96);
        unsigned reason=SSA_COOP_AGREEMENT_PROTOCOL;size_t n=98;
        switch(mode){case 0:n=1;break;case 1:n=97;break;case 2:n=99;break;case 3:p[0]='S';break;
        case 4:p[2+24]^=1;reason=SSA_COOP_AGREEMENT_CONTENT;break;
        case 5:p[2+95]=1;reason=SSA_COOP_AGREEMENT_CONTENT;break;
        case 6:p[1]=guest?1:0;reason=SSA_COOP_AGREEMENT_SLOT;break;
        case 7:p[1]=16;reason=SSA_COOP_AGREEMENT_SLOT;break;
        case 8:p[2+17]=0;reason=SSA_COOP_AGREEMENT_CONTENT;break;default:break;}
        raw_send(&r,p,n,mode==9);raw_failure(&r,reason);
    }
    /* After descriptor matching, a duplicate or a premature ready/start fails. */
    for(unsigned guest=0;guest<2;++guest)for(unsigned mode=0;mode<3;++mode){Raw r=raw_open(guest,guest?2:3);raw_descriptor(&r,!guest);
        for(unsigned i=0;i<10;++i,r.now+=5)CHECK(raw_poll(&r)==0);
        if(mode==0)raw_descriptor(&r,!guest);
        else{uint8_t p[2]={(uint8_t)(mode==1?(guest?'S':'R'):'C'),16};raw_send(&r,p,mode==1?1:2,0);}
        raw_failure(&r,SSA_COOP_AGREEMENT_PROTOCOL);
    }
    Raw r=raw_open(0,2);ssa_net_close(r.peer);r.peer=NULL;
    for(unsigned i=0;i<100 && ssa_coop_agreement_info(r.admission).state!=SSA_COOP_AGREEMENT_FAILED;++i,r.now+=5)(void)ssa_coop_agreement_poll(r.admission,r.now);
    CHECK(ssa_coop_agreement_info(r.admission).failure==SSA_COOP_AGREEMENT_LEFT);raw_close(&r);
    r=raw_open(0,2);for(;r.now<30100 && ssa_coop_agreement_info(r.admission).state!=SSA_COOP_AGREEMENT_FAILED;r.now+=100)(void)raw_poll(&r);
    CHECK(ssa_coop_agreement_info(r.admission).failure==SSA_COOP_AGREEMENT_TIMEOUT);raw_close(&r);
    /* Neither side accepts application messages after the terminal barrier. */
    for(unsigned guest=0;guest<2;++guest){r=raw_open(guest,2);raw_descriptor(&r,!guest);
        for(unsigned i=0;i<20;++i,r.now+=5)CHECK(raw_poll(&r)==0);
        if(guest){uint8_t p[2]={'C',2};raw_send(&r,p,2,0);
            for(unsigned i=0;i<20;++i,r.now+=5)CHECK(raw_poll(&r)==0);
            raw_send(&r,"S",1,0);
        }else{CHECK(r.seen_c);raw_send(&r,"R",1,0);}
        for(unsigned i=0;i<20;++i,r.now+=5)CHECK(raw_poll(&r)==0);
        CHECK(ssa_coop_agreement_info(r.admission).state==SSA_COOP_AGREEMENT_AGREED);
        raw_send(&r,guest?"S":"R",1,0);raw_failure(&r,SSA_COOP_AGREEMENT_PROTOCOL);
    }
}
static void duplicate_slot(void){SsaCoopAgreementDescriptor d=descriptor(3,0);SsaCoopAgreement *s[3];s[0]=ssa_coop_agreement_host(0,&d,0);CHECK(s[0]);
    for(unsigned i=1;i<3;++i){s[i]=ssa_coop_agreement_join("127.0.0.1",ssa_coop_agreement_port(s[0]),&d,1,0);CHECK(s[i]);}
    for(uint64_t now=0;now<3000 && ssa_coop_agreement_info(s[0]).state!=SSA_COOP_AGREEMENT_FAILED;now+=5)for(unsigned i=0;i<3;++i)(void)ssa_coop_agreement_poll(s[i],now);
    CHECK(ssa_coop_agreement_info(s[0]).failure==SSA_COOP_AGREEMENT_SLOT);for(unsigned i=0;i<3;++i)ssa_coop_agreement_close(s[i]);++cases;
}
static void barrier(void){Raw r=raw_open(0,3);raw_descriptor(&r,2);
    SsaCoopAgreement *guest=ssa_coop_agreement_join("127.0.0.1",ssa_coop_agreement_port(r.admission),&r.descriptor,1,r.now);CHECK(guest);
    uint64_t end=r.now+2000;for(;r.now<end;r.now+=5){CHECK(raw_poll(&r)==0 && ssa_coop_agreement_poll(guest,r.now)==0);}
    CHECK(r.seen_c && !r.seen_s && ssa_coop_agreement_info(r.admission).matched==3);
    CHECK(ssa_coop_agreement_info(r.admission).state==SSA_COOP_AGREEMENT_WAITING && ssa_coop_agreement_info(guest).state==SSA_COOP_AGREEMENT_WAITING);
    SsaCoopAgreement *extra=ssa_coop_agreement_join("127.0.0.1",ssa_coop_agreement_port(r.admission),&r.descriptor,2,r.now);CHECK(extra);
    end=r.now+1000;for(;r.now<end;r.now+=5){CHECK(raw_poll(&r)==0 && ssa_coop_agreement_poll(guest,r.now)==0);(void)ssa_coop_agreement_poll(extra,r.now);}
    CHECK(ssa_coop_agreement_info(r.admission).state==SSA_COOP_AGREEMENT_WAITING && ssa_coop_agreement_info(r.admission).matched==3);
    ssa_coop_agreement_close(extra);
    raw_send(&r,"R",1,0);end=r.now+2000;
    for(;r.now<end;r.now+=5){CHECK(raw_poll(&r)==0 && ssa_coop_agreement_poll(guest,r.now)==0);}
    CHECK(r.seen_s && ssa_coop_agreement_info(r.admission).state==SSA_COOP_AGREEMENT_AGREED && ssa_coop_agreement_info(guest).state==SSA_COOP_AGREEMENT_AGREED);
    ssa_coop_agreement_close(guest);raw_close(&r);
}
int main(void){
    for(unsigned ff=0;ff<2;++ff){match(2,ff);match(4,ff);match(16,ff);}
    for(unsigned i=0;i<96;++i)mismatch(i);
    malformed();duplicate_slot();barrier();
    SsaCoopAgreementDescriptor d=descriptor(2,0);SsaCoopAgreement *host=ssa_coop_agreement_host(0,&d,100);CHECK(host);
    CHECK(ssa_coop_agreement_poll(host,99)==-1 && ssa_coop_agreement_info(host).failure==SSA_COOP_AGREEMENT_CLOCK);ssa_coop_agreement_close(host);++cases;
    host=ssa_coop_agreement_host(0,&d,0);CHECK(host);CHECK(ssa_coop_agreement_poll(host,30000)==-1 && ssa_coop_agreement_info(host).failure==SSA_COOP_AGREEMENT_TIMEOUT);ssa_coop_agreement_close(host);++cases;
    CHECK(!ssa_coop_agreement_join("127.0.0.1",1,&d,0,0) && !ssa_coop_agreement_join("127.0.0.1",1,&d,2,0));
    /* Arena transport domains cannot complete the co-op handshake. */
    const uint32_t domains[]={UINT32_C(0x5353410f),UINT32_C(0x5353410f)^UINT32_C(0x4d4f4401),SSA_COOP_NET_PROTOCOL+1};
    for(unsigned domain=0;domain<3;++domain){host=ssa_coop_agreement_host(0,&d,0);CHECK(host);
        SsaNet *other=ssa_net_join("127.0.0.1",ssa_coop_agreement_port(host),domains[domain],0);CHECK(other);
        for(uint64_t now=0;now<11000;now+=100){SsaNetEvent e;CHECK(ssa_coop_agreement_poll(host,now)==0);
            int result;while((result=ssa_net_poll(other,now,&e))>0)CHECK(e.type!=SSA_NET_CONNECTED);CHECK(result==0);}
        CHECK(ssa_coop_agreement_info(host).matched==1 && ssa_coop_agreement_info(host).connected==1);
        ssa_net_close(other);ssa_coop_agreement_close(host);++cases;
        other=ssa_net_host(0,domains[domain],0);CHECK(other);
        SsaCoopAgreement *guest=ssa_coop_agreement_join("127.0.0.1",ssa_net_port(other),&d,1,0);CHECK(guest);
        for(uint64_t now=0;now<11000 && ssa_coop_agreement_info(guest).state!=SSA_COOP_AGREEMENT_FAILED;now+=100){
            SsaNetEvent e;int result;while((result=ssa_net_poll(other,now,&e))>0)CHECK(e.type!=SSA_NET_CONNECTED);
            CHECK(result==0);(void)ssa_coop_agreement_poll(guest,now);}
        CHECK(ssa_coop_agreement_info(guest).failure==SSA_COOP_AGREEMENT_TIMEOUT);
        ssa_coop_agreement_close(guest);ssa_net_close(other);++cases;
    }
    printf("PASS co-op agreement: %u cases, %u matched players, %u duplicated reliable packets; 2/4/16, both Friendly fire rules, full descriptor, malformed stages, disconnects and deadlines\n",cases,matched_players,retransmissions);return 0;
}
