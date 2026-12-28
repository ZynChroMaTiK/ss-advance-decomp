#include "ssa/arena_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "net_test_relay.h"
#ifndef SSA_TEST_ARENA_MAP
#define SSA_TEST_ARENA_MAP 15
#endif
#define CHECK(x) do{if(!(x)){fprintf(stderr,"session line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static const int32_t pitch_inputs[]={INT32_MAX,INT32_MIN,32768,-32769,32767,-32768,1,-1,0,65536,-65536};
static const int32_t pitch_outputs[]={32767,-32768,32767,-32768,32767,-32768,1,-1,0,32767,-32768};
static int32_t test_pitch(unsigned tick,int wire){
    return tick<sizeof pitch_inputs/sizeof *pitch_inputs?(wire?pitch_outputs[tick]:pitch_inputs[tick]):-(int32_t)tick;
}
static void run(unsigned count){
    SsaArenaSession *s[SSA_MAX_PLAYERS];Relay relay[SSA_NET_PEERS];
    unsigned i,j,completed[SSA_MAX_PLAYERS]={0},submitted[SSA_MAX_PLAYERS]={0};uint64_t now;
    s[0]=ssa_arena_host(0,0x1234,count,15,20,0);CHECK(s[0]);
    for(i=1;i<count;++i){uint16_t port=relay_open(&relay[i-1],ssa_arena_port(s[0]));relay[i-1].chaos=1;
        s[i]=ssa_arena_join("127.0.0.1",port,0x1234,0);CHECK(s[i]);}
    for(i=0;i<count;++i){char name[25];snprintf(name,sizeof name,"Sam %u",i+1);CHECK(ssa_arena_set_name(s[i],name)==1);CHECK(ssa_arena_set_color(s[i],i?i:16)==1);CHECK(ssa_arena_set_color(s[i],17)==-1);
        CHECK(ssa_arena_set_name(s[i],"bad\nname")==-1);CHECK(ssa_arena_set_name(s[i],"1234567890123456789012345")==-1);}
    for(now=0;now<80000;now+=5){unsigned done=0;
        for(i=0;i+1<count;++i)relay_pump(&relay[i]);
        for(i=0;i<count;++i){SsaArenaInfo info;SsaArenaCommand out[SSA_MAX_PLAYERS];int result;
            CHECK(ssa_arena_poll(s[i],now)==0);info=ssa_arena_info(s[i]);
            if(info.state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(s[i])==1);
            if(info.state!=SSA_ARENA_RUNNING)continue;
            CHECK(info.local==i && info.map==SSA_TEST_ARENA_MAP && info.players==count && info.frag_limit==20);
            for(j=0;j<count;++j){char name[25];snprintf(name,sizeof name,"Sam %u",j+1);CHECK(!strcmp(ssa_arena_name(s[i],j),name));CHECK(ssa_arena_color(s[i],j)==(j?j:16));}
            if(submitted[i]<600 && ssa_arena_can_submit(s[i])){SsaArenaCommand c={0};c.input.enabled=1;c.input.keys=(submitted[i]&1)?0x10040:0x200;
                c.input.yaw_delta=(int32_t)(submitted[i]+i);c.input.pitch_delta=test_pitch(submitted[i],0);c.weapon=(uint8_t)(i%10+1);c.variant=(uint8_t)(submitted[i]&1);c.free_aim=(uint8_t)((submitted[i]>>1)&1);c.input.reload_pressed=(uint8_t)((submitted[i]>>2)&1);
                CHECK(ssa_arena_submit(s[i],&c)==1);CHECK(c.input.pitch_delta==test_pitch(submitted[i],0));++submitted[i];}
            while((result=ssa_arena_next(s[i],out))>0){for(j=0;j<count;++j){CHECK(out[j].input.yaw_delta==(int32_t)(completed[i]+j));CHECK(out[j].input.pitch_delta==test_pitch(completed[i],1));CHECK(out[j].weapon==j%10+1);CHECK(out[j].variant==(completed[i]&1) && out[j].free_aim==((completed[i]>>1)&1) && out[j].input.reload_pressed==((completed[i]>>2)&1));CHECK(out[j].input.keys==((completed[i]&1)?0x10040u:0x200u));}++completed[i];CHECK(ssa_arena_verify(s[i],completed[i]*17)==0);}CHECK(result==0);
            if(completed[i]==600)++done;
        }
        if(done==count)break;
    }
    for(i=0;i<count;++i){if(completed[i]!=600)fprintf(stderr,"count%u player%u completed%u state%u\n",count,i,completed[i],ssa_arena_info(s[i]).state);CHECK(completed[i]==600);}
    if(count>1){unsigned failed=0;uint64_t end=now+2000;CHECK(ssa_arena_verify(s[count-1],123456)==0);
        for(;now<end && !failed;now+=5){for(i=0;i+1<count;++i)relay_pump(&relay[i]);
            for(i=0;i<count;++i)if(ssa_arena_poll(s[i],now)<0){
                CHECK(ssa_arena_info(s[i]).failure==SSA_ARENA_FAILURE_DESYNC);
                CHECK(!strcmp(ssa_arena_failure_message(s[i]),"Game out of sync. Use the same build."));
                CHECK(ssa_arena_poll(s[i],now+1)==-1 && ssa_arena_info(s[i]).failure==SSA_ARENA_FAILURE_DESYNC);
                failed=1;}}CHECK(failed);}
    for(i=0;i<count;++i)ssa_arena_close(s[i]);
    for(i=0;i+1<count;++i){CHECK(relay[i].lost && relay[i].reordered);CLOSE(relay[i].socket);}
}
static void countdown(void){SsaArenaSession *s[3];uint64_t now;unsigned i,ticks[2]={0},submitted[2]={0};
    s[0]=ssa_arena_host_lobby(0,456,4,13,30,0);CHECK(s[0]);
    CHECK(ssa_arena_min_players(s[0],0)==-1 && ssa_arena_min_players(s[0],5)==-1);
    CHECK(ssa_arena_min_players(s[0],3)==1 && ssa_arena_set_rules(s[0],SSA_ARENA_RULES_ALL)==1);
    CHECK(ssa_arena_start(s[0])==0);
    for(i=1;i<3;++i){s[i]=ssa_arena_join("127.0.0.1",ssa_arena_port(s[0]),456,0);CHECK(s[i]);}
    CHECK(ssa_arena_set_name(s[2],"Survivor")==1 && ssa_arena_set_color(s[2],15)==1);
    CHECK(ssa_arena_min_players(s[2],1)==-1 && ssa_arena_start(s[2])==-1);
    for(now=0;now<12000;now+=10)for(i=0;i<3;++i)CHECK(ssa_arena_poll(s[i],now)==0);
    for(i=0;i<3;++i){SsaArenaInfo info=ssa_arena_info(s[i]);
        CHECK(info.connected==3 && info.players==4 && info.min_players==3 && info.can_start && !info.countdown && info.rules==SSA_ARENA_RULES_ALL);}
    for(i=0;i<3;++i){SsaArenaLobbyPlayer row;
        CHECK(ssa_arena_lobby_player(s[i],2,&row)==1 && !strcmp(row.name,"Survivor") && row.color==15);
        CHECK(!ssa_arena_lobby_player(s[i],3,&row));}
    CHECK(ssa_arena_start(s[0])==1 && ssa_arena_info(s[0]).countdown==10 && ssa_arena_start(s[0])==0);
    for(;now<14000;now+=10)for(i=0;i<3;++i)CHECK(ssa_arena_poll(s[i],now)==0);
    CHECK(ssa_arena_info(s[2]).countdown==8 && !ssa_arena_info(s[2]).can_start);
    ssa_arena_close(s[1]);s[1]=NULL;
    for(;now<14500;now+=10){CHECK(ssa_arena_poll(s[0],now)==0 && ssa_arena_poll(s[2],now)==0);}
    CHECK(!ssa_arena_info(s[0]).countdown && !ssa_arena_info(s[0]).can_start && ssa_arena_start(s[0])==0);
    for(i=0;i<3;i+=2){SsaArenaLobbyPlayer row;CHECK(ssa_arena_lobby_player(s[i],1,&row)==1 && !strcmp(row.name,"Survivor") && row.color==15);
        CHECK(!ssa_arena_lobby_player(s[i],2,&row));}
    /* Lower minimum and retain a vacant network slot: no automatic restart. */
    CHECK(ssa_arena_min_players(s[0],2)==1);
    for(;now<26000;now+=10){CHECK(ssa_arena_poll(s[0],now)==0 && ssa_arena_poll(s[2],now)==0);}
    CHECK(ssa_arena_info(s[2]).can_start && !ssa_arena_info(s[2]).countdown && ssa_arena_info(s[2]).state==SSA_ARENA_WAITING);
    CHECK(ssa_arena_start(s[0])==1);
    for(;now<35990;now+=10){CHECK(ssa_arena_poll(s[0],now)==0 && ssa_arena_poll(s[2],now)==0);CHECK(ssa_arena_info(s[0]).state==SSA_ARENA_WAITING);}
    for(;now<37000;now+=10)for(i=0;i<3;i+=2){CHECK(ssa_arena_poll(s[i],now)==0);
        if(ssa_arena_info(s[i]).state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(s[i])==1);}
    for(i=0;i<3;i+=2){SsaArenaInfo info=ssa_arena_info(s[i]);CHECK(info.state==SSA_ARENA_RUNNING && info.players==2 && info.local==i/2);
        CHECK(info.rules==SSA_ARENA_RULES_ALL && !strcmp(ssa_arena_name(s[i],1),"Survivor") && ssa_arena_color(s[i],1)==15);}
    CHECK(ssa_arena_set_rules(s[0],0)==-1 && ssa_arena_min_players(s[0],1)==-1);
    for(;now<43000 && (ticks[0]<60 || ticks[1]<60);now+=10)for(i=0;i<2;++i){SsaArenaCommand out[SSA_MAX_PLAYERS];int result;SsaArenaSession *peer=s[i*2];
        CHECK(ssa_arena_poll(peer,now)==0);
        if(submitted[i]<60 && ssa_arena_can_submit(peer)){SsaArenaCommand in={0};in.input.yaw_delta=(int32_t)(submitted[i]+100*i);
            CHECK(ssa_arena_submit(peer,&in)==1);++submitted[i];}
        while((result=ssa_arena_next(peer,out))>0){CHECK(out[0].input.yaw_delta==(int32_t)ticks[i] && out[1].input.yaw_delta==(int32_t)(ticks[i]+100));
            ++ticks[i];CHECK(ssa_arena_verify(peer,ticks[i])==0);}CHECK(result==0);
    }
    CHECK(ticks[0]==60 && ticks[1]==60);ssa_arena_close(s[2]);ssa_arena_close(s[0]);
    s[0]=ssa_arena_host_lobby(0,123,16,12,20,0);CHECK(s[0] && ssa_arena_min_players(s[0],1)==1);
    CHECK(ssa_arena_start(s[0])==1 && ssa_arena_info(s[0]).state==SSA_ARENA_WAITING);
    CHECK(ssa_arena_poll(s[0],9999)==0 && ssa_arena_info(s[0]).countdown==1);
    CHECK(ssa_arena_poll(s[0],10000)==0 && ssa_arena_info(s[0]).state==SSA_ARENA_LOADING && ssa_arena_info(s[0]).players==1);
    CHECK(ssa_arena_ready(s[0])==1 && ssa_arena_poll(s[0],10001)==0 && ssa_arena_info(s[0]).state==SSA_ARENA_RUNNING);ssa_arena_close(s[0]);
}
static void full_countdown(void){SsaArenaSession *h,*g;uint64_t now;
    h=ssa_arena_host_lobby(0,432,2,12,20,0);CHECK(h && ssa_arena_min_players(h,1)==1);
    g=ssa_arena_join("127.0.0.1",ssa_arena_port(h),432,0);CHECK(g);
    for(now=0;now<2000;now+=10)CHECK(ssa_arena_poll(h,now)==0 && ssa_arena_poll(g,now)==0);
    CHECK(ssa_arena_info(h).countdown>0 && ssa_arena_info(h).countdown<10 && !ssa_arena_info(h).can_start);
    CHECK(ssa_arena_info(g).countdown==ssa_arena_info(h).countdown);
    ssa_arena_close(g);
    for(;now<14000;now+=10)CHECK(ssa_arena_poll(h,now)==0);
    CHECK(ssa_arena_info(h).can_start && !ssa_arena_info(h).countdown && ssa_arena_info(h).state==SSA_ARENA_WAITING);
    g=ssa_arena_join("127.0.0.1",ssa_arena_port(h),432,now);CHECK(g);
    for(;now<15000;now+=10)CHECK(ssa_arena_poll(h,now)==0 && ssa_arena_poll(g,now)==0);
    CHECK(ssa_arena_info(h).countdown>=9 && !ssa_arena_info(h).can_start);
    for(;now<25000;now+=10){CHECK(ssa_arena_poll(h,now)==0 && ssa_arena_poll(g,now)==0);
        if(ssa_arena_info(h).state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(h)==1);
        if(ssa_arena_info(g).state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(g)==1);}
    CHECK(ssa_arena_info(h).state==SSA_ARENA_RUNNING && ssa_arena_info(g).state==SSA_ARENA_RUNNING);
    ssa_arena_close(g);ssa_arena_close(h);
    h=ssa_arena_host_lobby(0,432,1,12,20,0);CHECK(h && ssa_arena_poll(h,0)==0 && ssa_arena_info(h).countdown==10);
    CHECK(ssa_arena_poll(h,5000)==0 && ssa_arena_info(h).countdown==5);
    CHECK(ssa_arena_poll(h,10000)==0 && ssa_arena_info(h).state==SSA_ARENA_LOADING);ssa_arena_close(h);
    /* Filling a manually started lobby does not reset its existing deadline. */
    h=ssa_arena_host_lobby(0,432,2,12,20,0);CHECK(h && ssa_arena_start(h)==1);
    CHECK(ssa_arena_poll(h,5000)==0);g=ssa_arena_join("127.0.0.1",ssa_arena_port(h),432,5000);CHECK(g);
    for(now=5000;now<6000;now+=10)CHECK(ssa_arena_poll(h,now)==0 && ssa_arena_poll(g,now)==0);
    CHECK(ssa_arena_info(h).countdown<=5);
    for(;now<=10000;now+=10)CHECK(ssa_arena_poll(h,now)==0 && ssa_arena_poll(g,now)==0);
    CHECK(ssa_arena_info(h).state==SSA_ARENA_LOADING);ssa_arena_close(g);ssa_arena_close(h);
}
static void lobby_roster(void){SsaArenaSession *s[16];Relay relay[15];uint64_t now;unsigned i,j;
    s[0]=ssa_arena_host_lobby(0,789,16,12,20,0);CHECK(s[0]);
    for(i=1;i<16;++i){uint16_t port=relay_open(&relay[i-1],ssa_arena_port(s[0]));relay[i-1].chaos=1;
        s[i]=ssa_arena_join("127.0.0.1",port,789,0);CHECK(s[i]);}
    for(i=0;i<16;++i){char name[25];snprintf(name,sizeof name,"Lobby Sam %u",i);CHECK(ssa_arena_set_name(s[i],name)==1 && ssa_arena_set_color(s[i],i?i:16)==1);}
    for(now=0;now<5000;now+=5){for(i=0;i<15;++i)relay_pump(&relay[i]);for(i=0;i<16;++i)CHECK(ssa_arena_poll(s[i],now)==0);}
    for(i=0;i<16;++i)for(j=0;j<16;++j){SsaArenaLobbyPlayer row;char name[25];snprintf(name,sizeof name,"Lobby Sam %u",j);
        CHECK(ssa_arena_lobby_player(s[i],j,&row)==1 && !strcmp(row.name,name) && row.color==(j?j:16));}
    ssa_arena_close(s[7]);s[7]=NULL;
    for(;now<6000;now+=5){for(i=0;i<15;++i)relay_pump(&relay[i]);for(i=0;i<16;++i)if(s[i])CHECK(ssa_arena_poll(s[i],now)==0);}
    for(i=0;i<16;++i)if(s[i]){SsaArenaLobbyPlayer row;
        CHECK(ssa_arena_lobby_player(s[i],7,&row)==1 && !strcmp(row.name,"Lobby Sam 8") && row.color==8);
        CHECK(!ssa_arena_lobby_player(s[i],15,&row));}
    s[7]=ssa_arena_join("127.0.0.1",ssa_arena_port(s[0]),789,now);CHECK(s[7]);
    CHECK(ssa_arena_set_name(s[7],"Replacement")==1 && ssa_arena_set_color(s[7],0)==1);
    for(;now<9000;now+=5){for(i=0;i<15;++i)relay_pump(&relay[i]);for(i=0;i<16;++i)CHECK(ssa_arena_poll(s[i],now)==0);}
    for(i=0;i<16;++i){SsaArenaLobbyPlayer row;CHECK(ssa_arena_lobby_player(s[i],7,&row)==1 && !strcmp(row.name,"Replacement") && row.color==0);
        CHECK(ssa_arena_lobby_player(s[i],15,&row)==1);ssa_arena_close(s[i]);}
    for(i=0;i<15;++i)CLOSE(relay[i].socket);
}
static void failures(void){unsigned phase,leaver;uint64_t now;int result;
    /* A clean departure and silent connection loss are different failures in
     * both loading and active matches. Lobby guests may still leave safely. */
    for(phase=0;phase<3;++phase)for(leaver=0;leaver<2;++leaver){SsaArenaSession *s[2];
        s[0]=phase?ssa_arena_host(0,654,2,12,20,0):ssa_arena_host_lobby(0,654,3,12,20,0);CHECK(s[0]);
        s[1]=ssa_arena_join("127.0.0.1",ssa_arena_port(s[0]),654,0);CHECK(s[1]);
        for(now=0;now<1000;now+=10)for(unsigned i=0;i<2;++i){CHECK(ssa_arena_poll(s[i],now)==0);
            if(phase==2 && ssa_arena_info(s[i]).state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(s[i])==1);}
        for(unsigned i=0;i<2;++i)CHECK(ssa_arena_info(s[i]).state==phase && !ssa_arena_info(s[i]).failure);
        ssa_arena_close(s[leaver]);s[leaver]=NULL;result=0;
        for(;now<2000 && result==0;now+=10)result=ssa_arena_poll(s[1-leaver],now);
        if(!phase && leaver){CHECK(result==0 && ssa_arena_info(s[0]).state==SSA_ARENA_WAITING);
            CHECK(ssa_arena_info(s[0]).connected==1 && !ssa_arena_info(s[0]).failure);}
        else {const char *message=ssa_arena_failure_message(s[1-leaver]);
            CHECK(result==-1 && ssa_arena_info(s[1-leaver]).failure==SSA_ARENA_FAILURE_LEFT);
            CHECK(!strcmp(message,"A player disconnected."));
            /* Frontend closes the session before drawing its status text. */
            ssa_arena_close(s[1-leaver]);s[1-leaver]=NULL;CHECK(!strcmp(message,"A player disconnected."));}
        ssa_arena_close(s[1-leaver]);
    }
    {SsaArenaSession *h=ssa_arena_host_lobby(0,654,3,12,20,0),*g;CHECK(h);
        g=ssa_arena_join("127.0.0.1",ssa_arena_port(h),999,0);CHECK(g);result=0;
        /* Incompatible peers are intentionally ignored at transport level;
         * without an accepted handshake, report timeout rather than guessing. */
        for(now=0;now<=10000 && result==0;now+=10){CHECK(ssa_arena_poll(h,now)==0);result=ssa_arena_poll(g,now);}
        CHECK(result==-1 && ssa_arena_info(g).failure==SSA_ARENA_FAILURE_TIMEOUT);
        CHECK(!strcmp(ssa_arena_failure_message(g),"Connection timed out."));
        CHECK(!ssa_arena_info(h).failure && ssa_arena_info(h).connected==1);
        ssa_arena_close(g);ssa_arena_close(h);
    }
    {SsaArenaSession *s[2];unsigned failed=0;s[0]=ssa_arena_host(0,654,2,12,20,0);CHECK(s[0]);
        s[1]=ssa_arena_join("127.0.0.1",ssa_arena_port(s[0]),654,0);CHECK(s[1]);
        /* Heartbeats continue but no gameplay commands arrive. */
        for(now=0;now<17000 && failed!=3;now+=10)for(unsigned i=0;i<2;++i)if(!(failed&(1u<<i))){
            result=ssa_arena_poll(s[i],now);
            if(result<0){CHECK(ssa_arena_info(s[i]).failure==SSA_ARENA_FAILURE_STALLED);
                CHECK(!strcmp(ssa_arena_failure_message(s[i]),"Match stalled waiting for input."));failed|=1u<<i;}
            else if(ssa_arena_info(s[i]).state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(s[i])==1);
        }
        CHECK(failed==3);ssa_arena_close(s[1]);ssa_arena_close(s[0]);
    }
    {SsaArenaSession *h=ssa_arena_host_lobby(0,654,3,12,20,0);SsaNet *bad;SsaNetEvent event;unsigned sent=0;
        CHECK(h);bad=ssa_net_join("127.0.0.1",ssa_arena_port(h),654,0);CHECK(bad);result=0;
        for(now=0;now<1000 && result==0;now+=10){int n;
            while((n=ssa_net_poll(bad,now,&event))>0)if(event.type==SSA_NET_CONNECTED){CHECK(ssa_net_send(bad,0,"?",1)==1);sent=1;}
            CHECK(n==0);result=ssa_arena_poll(h,now);
        }
        CHECK(sent && result==-1 && ssa_arena_info(h).failure==SSA_ARENA_FAILURE_PROTOCOL);
        CHECK(!strcmp(ssa_arena_failure_message(h),"Invalid multiplayer data."));
        CHECK(ssa_arena_poll(h,now)==-1 && ssa_arena_info(h).failure==SSA_ARENA_FAILURE_PROTOCOL);
        ssa_net_close(bad);ssa_arena_close(h);
    }
}
static void reject_extra_join(SsaArenaSession **s,uint64_t *now){
    unsigned state=ssa_arena_info(s[0]).state,i;int result=0;uint64_t end=*now+500;
    SsaArenaSession *extra=ssa_arena_join("127.0.0.1",ssa_arena_port(s[0]),321,*now);CHECK(extra);
    for(;*now<end;*now+=10){
        for(i=0;i<2;++i){CHECK(ssa_arena_poll(s[i],*now)==0);
            CHECK(ssa_arena_info(s[i]).state==state && ssa_arena_info(s[i]).connected==2);}
        if(!result)result=ssa_arena_poll(extra,*now);
    }
    CHECK(result==-1 && ssa_arena_info(extra).failure==SSA_ARENA_FAILURE_LEFT);
    ssa_arena_close(extra);
}
static void incomplete_join(void){
    SsaArenaSession *s[2];SsaNet *unfinished;uint64_t now;unsigned i,ticks[2]={0},submitted[2]={0};
    s[0]=ssa_arena_host_lobby(0,321,2,12,20,0);CHECK(s[0]);
    CHECK(ssa_arena_min_players(s[0],2)==1);
    /* HELLO creates only a bounded challenge; this peer never receives
     * WELCOME or sends READY and must not occupy a transport/player slot. */
    unfinished=ssa_net_join("127.0.0.1",ssa_arena_port(s[0]),321,0);CHECK(unfinished);
    CHECK(ssa_arena_poll(s[0],0)==0 && ssa_arena_info(s[0]).connected==1);
    s[1]=ssa_arena_join("127.0.0.1",ssa_arena_port(s[0]),321,1);CHECK(s[1]);
    CHECK(ssa_arena_set_name(s[1],"Actual guest")==1 && ssa_arena_set_color(s[1],15)==1);
    for(now=1;now<1000;now+=10)for(i=0;i<2;++i)CHECK(ssa_arena_poll(s[i],now)==0);
    for(i=0;i<2;++i){SsaArenaLobbyPlayer row;
        CHECK(ssa_arena_info(s[i]).connected==2 && ssa_arena_info(s[i]).countdown);
        CHECK(ssa_arena_lobby_player(s[i],1,&row)==1 && !strcmp(row.name,"Actual guest") && row.color==15);
        CHECK(!ssa_arena_lobby_player(s[i],2,&row));}
    reject_extra_join(s,&now); /* Full lobby, despite unused transport slots. */
    /* The incomplete handshake expires during the countdown; it must not
     * cancel it or remove the accepted guest. */
    for(;now<12000;now+=10)for(i=0;i<2;++i){CHECK(ssa_arena_poll(s[i],now)==0);
        if(ssa_arena_info(s[i]).state==SSA_ARENA_LOADING)CHECK(ssa_arena_ready(s[i])==1);}
    for(i=0;i<2;++i){CHECK(ssa_arena_info(s[i]).state==SSA_ARENA_RUNNING && ssa_arena_info(s[i]).local==i);
        CHECK(!strcmp(ssa_arena_name(s[i],1),"Actual guest") && ssa_arena_color(s[i],1)==15);}
    reject_extra_join(s,&now); /* Running match. */
    for(;now<16000 && (ticks[0]<60 || ticks[1]<60);now+=10)for(i=0;i<2;++i){SsaArenaCommand out[SSA_MAX_PLAYERS];int result;
        CHECK(ssa_arena_poll(s[i],now)==0);
        if(submitted[i]<60 && ssa_arena_can_submit(s[i])){SsaArenaCommand in={0};in.input.yaw_delta=(int32_t)(submitted[i]+100*i);
            CHECK(ssa_arena_submit(s[i],&in)==1);++submitted[i];}
        while((result=ssa_arena_next(s[i],out))>0){CHECK(out[0].input.yaw_delta==(int32_t)ticks[i] && out[1].input.yaw_delta==(int32_t)(ticks[i]+100));
            ++ticks[i];CHECK(ssa_arena_verify(s[i],ticks[i])==0);}CHECK(result==0);}
    CHECK(ticks[0]==60 && ticks[1]==60);
    ssa_net_close(unfinished);ssa_arena_close(s[1]);ssa_arena_close(s[0]);
}
int main(void){incomplete_join();failures();full_countdown();lobby_roster();countdown();CHECK(!ssa_arena_host(0,1,0,12,20,0));CHECK(!ssa_arena_host(0,1,17,12,20,0));
    run(1);run(4);run(16);
    puts("PASS ordered UDP arena: 1/4/16 players, 600 frames each, synchronized usernames, loss/reordering, ready/start and desync detection");return 0;}
