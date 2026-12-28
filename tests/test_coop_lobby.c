#include "ssa/coop_lobby.h"
#include "../src/coop_agreement_internal.h"
#include "../src/coop_lobby_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,teams;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"lobby line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void pump(SsaCoopLobby **s,unsigned n,uint64_t *now,unsigned rounds){
    for(unsigned r=0;r<rounds;++r){*now+=5;for(unsigned j=0;j<n;++j)if(s[j])CHECK(ssa_coop_lobby_poll(s[j],*now)>=0);}
}
static void team(unsigned n,unsigned ff,unsigned minimum){
    SsaCoopLobby *s[SSA_MAX_PLAYERS]={0};SsaCoopAgreement *stream[SSA_MAX_PLAYERS]={0};
    SsaCoopLobbyConfig cfg={0};cfg.players=n;cfg.maps=3;cfg.friendly_fire=ff;strcpy(cfg.title,"Host campaign");
    memset(cfg.identity,17,32);uint8_t wrong[32]={1};uint64_t now=1;
    s[0]=minimum?ssa_coop_lobby_host_range(0,&cfg,minimum,"Host",ff?16:2,now):ssa_coop_lobby_host(0,&cfg,"Host",ff?16:2,now);
    CHECK(s[0]);uint16_t port=ssa_coop_lobby_port(s[0]);CHECK(port);
    CHECK(ssa_coop_lobby_start(s[0])==0);
    for(unsigned j=1;j<n;++j){char name[25];snprintf(name,sizeof name,"Guest %u",j);
        s[j]=ssa_coop_lobby_join("127.0.0.1",port,name,j%16,now);CHECK(s[j]);
        pump(s,j+1,&now,40);CHECK(ssa_coop_lobby_info(s[j]).local==j);
        CHECK(ssa_coop_lobby_start(s[j])==-1);CHECK(ssa_coop_lobby_content(s[j],wrong)==0);
    }
    pump(s,n,&now,100);CHECK(!ssa_coop_lobby_info(s[0]).can_start);
    /* More than the old admission timeout may elapse while choosing files. */
    pump(s,n,&now,6400);CHECK(ssa_coop_lobby_info(s[0]).state==SSA_COOP_LOBBY_WAITING);
    for(unsigned j=1;j<n;++j)CHECK(ssa_coop_lobby_content(s[j],cfg.identity)==1);
    pump(s,n,&now,100);CHECK(ssa_coop_lobby_info(s[0]).can_start);
    /* A departed guest disables Start. Its replacement gets the free slot. */
    ssa_coop_lobby_close(s[n-1]);s[n-1]=NULL;pump(s,n,&now,50);
    CHECK(ssa_coop_lobby_info(s[0]).connected==n-1 && ssa_coop_lobby_start(s[0])==0);
    s[n-1]=ssa_coop_lobby_join("127.0.0.1",port,"Replacement",7,now);CHECK(s[n-1]);
    pump(s,n,&now,100);CHECK(ssa_coop_lobby_info(s[n-1]).local==n-1);
    CHECK(ssa_coop_lobby_content(s[n-1],cfg.identity)==1);pump(s,n,&now,100);
    for(unsigned j=0;j<n;++j){SsaCoopLobbyInfo i=ssa_coop_lobby_info(s[j]);
        CHECK(i.state==SSA_COOP_LOBBY_WAITING && i.config.players==n && i.config.friendly_fire==ff);
        CHECK(i.ready==(1u<<n)-1 && i.connected==n && !memcmp(i.config.identity,cfg.identity,32));
        CHECK(!strcmp(i.names[n-1],"Replacement") && i.colors[n-1]==7 && i.colors[0]==(ff?16:2));
    }
    SsaCoopAgreementDescriptor d={0};memcpy(d.bytes,"SSACNET1",8);
    for(unsigned j=0;j<4;++j)d.bytes[8+j]=(uint8_t)(SSA_COOP_NET_PROTOCOL>>(8*j));
    d.bytes[12]=(uint8_t)n;d.bytes[16]=(uint8_t)ff;d.bytes[17]=1;d.bytes[20]=(uint8_t)(2+ff);
    memcpy(d.bytes+24,cfg.identity,32);memset(d.bytes+56,2,32);
    CHECK(!ssa_coop_checked_stream_lobby(s[0],&d,now));CHECK(ssa_coop_lobby_start(s[0])==1);
    SsaCoopAgreementDescriptor bad=d;bad.bytes[24]^=1;
    CHECK(!ssa_coop_checked_stream_lobby(s[0],&bad,now));CHECK(ssa_coop_lobby_port(s[0])==port);
    stream[0]=ssa_coop_checked_stream_lobby(s[0],&d,now);CHECK(stream[0] && ssa_coop_agreement_port(stream[0])==port);
    ssa_coop_lobby_close(s[0]);s[0]=NULL;
    unsigned complete=0;
    for(unsigned r=0;r<3000 && complete<n;++r){now+=5;complete=0;
        for(unsigned j=0;j<n;++j){
            /* Stagger guests to force reliable retransmissions through handoff. */
            if(r<100 && j%2)continue;
            if(s[j]){int result=ssa_coop_lobby_poll(s[j],now);CHECK(result>=0);
                if(result==1){stream[j]=ssa_coop_checked_stream_lobby(s[j],&d,now);CHECK(stream[j]);ssa_coop_lobby_close(s[j]);s[j]=NULL;}}
            if(stream[j]){SsaNetEvent e;CHECK(ssa_coop_stream_poll(stream[j],now,&e)==0);
                SsaCoopAgreementInfo info=ssa_coop_agreement_info(stream[j]);
                CHECK(info.local==j && info.players==n);complete+=info.state==SSA_COOP_AGREEMENT_AGREED;}
        }
    }
    CHECK(complete==n);
    for(unsigned j=0;j<n;++j)ssa_coop_agreement_close(stream[j]);
    ++teams;
}
static void rejects(void){
    SsaCoopLobbyConfig c={0};c.players=2;c.maps=1;strcpy(c.title,"Host settings");c.identity[0]=1;
    CHECK(!ssa_coop_lobby_host(0,&c,"Bad name\n",0,0));
    c.friendly_fire=2;CHECK(!ssa_coop_lobby_host(0,&c,"Host",0,0));c.friendly_fire=0;
    SsaCoopLobby *s=ssa_coop_lobby_host(0,&c,"Host",0,100);CHECK(s);
    CHECK(ssa_coop_lobby_poll(s,99)==-1);ssa_coop_lobby_close(s);
    for(unsigned bad=0;bad<3;++bad){
        uint64_t now=1;s=ssa_coop_lobby_host(0,&c,"Host",0,now);CHECK(s);
        SsaNet *guest=ssa_net_join("127.0.0.1",ssa_coop_lobby_port(s),SSA_COOP_LOBBY_PROTOCOL,now);CHECK(guest);
        unsigned configured=0;SsaNetEvent e;
        for(unsigned r=0;r<100 && !configured;++r){now+=5;CHECK(ssa_coop_lobby_poll(s,now)==0);
            int result;while((result=ssa_net_poll(guest,now,&e))>0)if(e.type==SSA_NET_MESSAGE_RECEIVED && e.data[0]=='C')configured=1;
            CHECK(result>=0);
        }
        CHECK(configured);
        uint8_t p[36+SSA_PLAYER_NAME_BYTES]={0};p[0]='P';p[1]=1;p[4]=1;memcpy(p+36,"Guest",6);
        if(bad==0)p[0]='G'; /* Guests cannot start. */
        if(bad==1)p[4]=2;   /* Wrong content cannot claim ready. */
        if(bad==2)p[2]=17;  /* Invalid profile. */
        CHECK(ssa_net_send(guest,0,p,sizeof p)==1);
        for(unsigned r=0;r<100;++r){now+=5;CHECK(ssa_coop_lobby_poll(s,now)==0);while(ssa_net_poll(guest,now,&e)>0){}}
        SsaCoopLobbyInfo i=ssa_coop_lobby_info(s);CHECK(i.connected==1 && i.ready==1 && !i.can_start && !i.config.friendly_fire);
        ssa_net_close(guest);ssa_coop_lobby_close(s);
    }
}
static void bound_slots(void){
    SsaCoopLobby *l[4]={0};SsaCoopLobbyConfig c={0};c.players=4;c.maps=1;c.identity[0]=1;strcpy(c.title,"Assigned slots");
    uint64_t now=1;l[0]=ssa_coop_lobby_host(0,&c,"Host",0,now);CHECK(l[0]);
    for(unsigned j=1;j<4;++j){l[j]=ssa_coop_lobby_join("127.0.0.1",ssa_coop_lobby_port(l[0]),"Guest",j,now);CHECK(l[j]);
        pump(l,j+1,&now,40);CHECK(ssa_coop_lobby_content(l[j],c.identity)==1);}
    pump(l,4,&now,100);CHECK(ssa_coop_lobby_start(l[0])==1);
    SsaCoopAgreementDescriptor d={0};memcpy(d.bytes,"SSACNET1",8);
    for(unsigned j=0;j<4;++j)d.bytes[8+j]=(uint8_t)(SSA_COOP_NET_PROTOCOL>>(8*j));
    d.bytes[12]=4;d.bytes[17]=1;d.bytes[20]=2;d.bytes[24]=1;d.bytes[56]=1;
    SsaCoopAgreement *host=ssa_coop_checked_stream_lobby(l[0],&d,now);CHECK(host);
    SsaNet *guest=NULL;SsaNetEvent e;unsigned mask=0,slots[SSA_NET_PEERS];
    for(unsigned r=0;r<100 && !guest;++r){now+=5;CHECK(ssa_coop_stream_poll(host,now,&e)==0);
        for(unsigned j=1;j<4;++j){int result=ssa_coop_lobby_poll(l[j],now);CHECK(result>=0);
            if(j==1 && result==1)guest=ssa_coop_lobby_take(l[j],&mask,slots);}}
    CHECK(guest && mask==1);
    uint8_t wire[98]={0};wire[0]='D';wire[1]=2; /* Slot 1 was assigned. Slot 2 is otherwise valid. */
    memcpy(wire+2,d.bytes,96);memcpy(wire+2,"SSACNET4",8);
    for(unsigned j=0;j<4;++j)wire[10+j]=(uint8_t)(SSA_COOP_CHECKED_PROTOCOL>>(8*j));
    unsigned sent=0,stopped=0;
    for(unsigned r=0;r<100 && !stopped;++r){now+=5;while(ssa_net_poll(guest,now,&e)>0){}
        if(!sent){int result=ssa_net_send(guest,0,wire,sizeof wire);CHECK(result>=0);sent=result==1;}
        stopped=ssa_coop_stream_poll(host,now,&e)<0;
    }
    CHECK(sent && stopped && ssa_coop_agreement_info(host).failure==SSA_COOP_AGREEMENT_SLOT);
    ssa_net_close(guest);ssa_coop_agreement_close(host);for(unsigned j=0;j<4;++j)ssa_coop_lobby_close(l[j]);
}
#include "test_coop_lobby_range.inc"
static void solo(unsigned maximum){
    SsaCoopLobbyConfig cfg={0};cfg.players=maximum;cfg.maps=1;cfg.identity[0]=1;strcpy(cfg.title,"Solo host");
    SsaCoopLobby *s=ssa_coop_lobby_host_range(0,&cfg,1,"Host",0,1);CHECK(s);
    CHECK(ssa_coop_lobby_poll(s,2)==0 && ssa_coop_lobby_info(s).can_start);
    CHECK(ssa_coop_lobby_info(s).state==SSA_COOP_LOBBY_WAITING);
    if(maximum>1){uint8_t id[32]={2};CHECK(ssa_coop_lobby_start(s)==0);
        CHECK(ssa_coop_lobby_finalize(s,1,id)==1 && ssa_coop_lobby_poll(s,3)==1);cfg.identity[0]=2;
    }else CHECK(ssa_coop_lobby_start(s)==1);
    SsaCoopAgreementDescriptor d={0};memcpy(d.bytes,"SSACNET1",8);
    for(unsigned j=0;j<4;++j)d.bytes[8+j]=(uint8_t)(SSA_COOP_NET_PROTOCOL>>(8*j));
    d.bytes[12]=1;d.bytes[17]=1;d.bytes[20]=2;memcpy(d.bytes+24,cfg.identity,32);d.bytes[56]=1;
    SsaCoopAgreement *stream=ssa_coop_checked_stream_lobby(s,&d,4);CHECK(stream);SsaNetEvent e;
    CHECK(ssa_coop_stream_poll(stream,5,&e)==0 && ssa_coop_agreement_info(stream).state==SSA_COOP_AGREEMENT_AGREED);
    ssa_coop_agreement_close(stream);ssa_coop_lobby_close(s);++teams;
}
static void countdown(unsigned capacity,unsigned players,int depart){
    SsaCoopLobbyConfig cfg={0};cfg.players=capacity;cfg.maps=1;cfg.identity[0]=1;strcpy(cfg.title,"Countdown");
    SsaCoopLobby *l[2]={0};uint64_t now=1;
    l[0]=ssa_coop_lobby_host_range(0,&cfg,1,"Host",0,now);CHECK(l[0]);
    CHECK(ssa_coop_lobby_countdown(l[0],11)==-1 && ssa_coop_lobby_countdown(l[0],10)==1);
    if(players==2){l[1]=ssa_coop_lobby_join("127.0.0.1",ssa_coop_lobby_port(l[0]),"Guest",1,now);CHECK(l[1]);
        pump(l,2,&now,100);CHECK(ssa_coop_lobby_content(l[1],cfg.identity)==1);pump(l,2,&now,100);
        CHECK(ssa_coop_lobby_countdown(l[1],1)==-1 && ssa_coop_lobby_start(l[1])==-1);
    }else CHECK(ssa_coop_lobby_poll(l[0],now)==0);
    CHECK(ssa_coop_lobby_info(l[0]).can_start && !ssa_coop_lobby_info(l[0]).countdown);
    if(capacity>players){uint8_t id[32]={2};CHECK(ssa_coop_lobby_finalize(l[0],(1u<<players)-1,id)==1);
        for(unsigned n=0;n<200 && !ssa_coop_lobby_info(l[0]).countdown;++n){now+=5;
            CHECK(ssa_coop_lobby_poll(l[0],now)==0);
            if(players==2){CHECK(ssa_coop_lobby_poll(l[1],now)==0);
                if(ssa_coop_lobby_info(l[1]).sealing)CHECK(ssa_coop_lobby_content(l[1],id)==1);}
        }
    }else CHECK(ssa_coop_lobby_start(l[0])==1);
    CHECK(ssa_coop_lobby_info(l[0]).countdown==10 && !ssa_coop_lobby_info(l[0]).can_start);
    CHECK(ssa_coop_lobby_start(l[0])==-1 && ssa_coop_lobby_countdown(l[0],0)==-1);
    uint64_t start=now;unsigned seen=0,failed=0;
    for(unsigned n=0;n<2000;++n){
        now=start+n*5;int result=ssa_coop_lobby_poll(l[0],now);
        if(depart && result<0){failed=1;break;}
        CHECK(result==0 && ssa_coop_lobby_info(l[0]).state==SSA_COOP_LOBBY_WAITING);
        CHECK(ssa_coop_lobby_info(l[0]).countdown==10-n/200);
        if(l[1]){CHECK(ssa_coop_lobby_poll(l[1],now)==0);unsigned seconds=ssa_coop_lobby_info(l[1]).countdown;
            if(seconds)seen|=1u<<seconds;}
        if(depart && n==20){ssa_coop_lobby_close(l[1]);l[1]=NULL;}
    }
    if(depart)CHECK(failed);
    else{CHECK(ssa_coop_lobby_poll(l[0],start+10000)==1 && !ssa_coop_lobby_info(l[0]).countdown);
        if(players==2)CHECK(seen==2046);}
    for(unsigned i=0;i<2;++i)ssa_coop_lobby_close(l[i]);
}
int main(void){countdown(1,1,0);countdown(2,2,0);countdown(16,2,0);countdown(16,1,0);countdown(2,2,1);rejects();bound_slots();for(unsigned ff=0;ff<2;++ff){team(2,ff,0);team(4,ff,0);team(16,ff,0);}
    solo(1);solo(2);solo(16);
    team(4,1,2);range_team(4,2);range_team(16,4);range_team(16,15);range_departure();
    printf("PASS co-op lobby: %u teams, %u checks; host authority, content, slots, departure/rejoin, waiting and same-port handoff\n",teams,checks);return 0;}
