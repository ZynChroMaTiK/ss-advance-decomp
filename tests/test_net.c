#ifdef NDEBUG
#undef NDEBUG
#endif
#include "ssa/net.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "net_test_relay.h"
static void ping_test(void){
    SsaNet *h=ssa_net_host(0,1234,0),*c[3];SsaNetEvent e;unsigned ms;
    assert(h);for(unsigned i=0;i<3;++i){c[i]=ssa_net_join("127.0.0.1",ssa_net_port(h),1234,0);assert(c[i]);}
    assert(ssa_net_ping(h,0,&ms)==1 && !ms && !ssa_net_ping(h,1,&ms));
    for(uint64_t t=0;t<4000;t+=10){
        int r;while((r=ssa_net_poll(h,t,&e))>0){assert(e.type==SSA_NET_CONNECTED);ssa_net_player(h,e.peer,3-e.peer);}assert(!r);
        for(unsigned i=0;i<3;++i){while((r=ssa_net_poll(c[i],t+5,&e))>0)assert(e.type==SSA_NET_CONNECTED);assert(!r);}
    }
    for(unsigned player=1;player<=3;++player){assert(ssa_net_ping(h,player,&ms)==1 && ms==10);
        for(unsigned i=0;i<3;++i)assert(ssa_net_ping(c[i],player,&ms)==1 && ms==10);}
    assert(!ssa_net_ping(h,4,&ms) && !ssa_net_ping(c[0],16,&ms));
    /* Stop polling the host: cached guest diagnostics expire before its10s timeout. */
    for(uint64_t t=4005;t<9500;t+=10)for(unsigned i=0;i<3;++i){int r;while((r=ssa_net_poll(c[i],t,&e))>0){}assert(!r);}
    for(unsigned i=0;i<3;++i){assert(!ssa_net_ping(c[i],1,&ms));ssa_net_close(c[i]);}ssa_net_close(h);
    puts("PASS optional ping: three canonical player mappings,10ms RTT, host reports and stale expiry");
}
int main(void){
    ping_test();
    SsaNet *host=ssa_net_host(0,0x10203040,0),*client;SsaNetEvent e;Relay relay;
    unsigned hc=0,cc=0,received=0,echoed=0,sent=0;uint64_t t;int result;uint16_t port;
    assert(host);port=relay_open(&relay,ssa_net_port(host));client=ssa_net_join("127.0.0.1",port,0x10203040,0);assert(client);
    for(t=0;t<9000 && echoed<40;t+=5){
        relay_pump(&relay);
        while((result=ssa_net_poll(host,t,&e))>0){
            if(e.type==SSA_NET_CONNECTED)++hc;
            else {assert(e.type==SSA_NET_MESSAGE_RECEIVED && e.size==4);assert(e.data[0]==received);++received;assert(ssa_net_send(host,e.peer,e.data,e.size)==1);}
        }assert(result==0);
        relay_pump(&relay);
        while((result=ssa_net_poll(client,t,&e))>0){
            if(e.type==SSA_NET_CONNECTED)++cc;
            else {assert(e.type==SSA_NET_MESSAGE_RECEIVED && e.size==4);assert(e.data[0]==echoed);++echoed;}
        }assert(result==0);
        if(cc && sent==echoed && sent<40){uint8_t data[4]={(uint8_t)sent,1,2,3};result=ssa_net_send(client,0,data,sizeof(data));assert(result>=0);if(result){++sent;assert(ssa_net_send(client,0,data,sizeof(data))==0);}}
    }
    assert(hc==1 && cc==1 && received==40 && echoed==40);
    assert((relay.dropped&62)==62 && relay.duplicates>=80);
    assert(ssa_net_poll(host,t-10,&e)==-1);
    ssa_net_close(client);relay_pump(&relay);assert(ssa_net_poll(host,t,&e)==1 && e.type==SSA_NET_DISCONNECTED && e.disconnect_reason==SSA_NET_LEFT);
    CLOSE(relay.socket);
    {SsaNet *clients[3];unsigned connected=0,i;for(i=0;i<3;++i){clients[i]=ssa_net_join("127.0.0.1",ssa_net_port(host),0x10203040,t);assert(clients[i]);}
        for(;t<10000 && connected<3;t+=5){while((result=ssa_net_poll(host,t,&e))>0){assert(e.type==SSA_NET_CONNECTED);++connected;}assert(result==0);
            for(i=0;i<3;++i){result=ssa_net_poll(clients[i],t,&e);assert(result>=0);}}
        assert(connected==3);for(i=0;i<3;++i)ssa_net_close(clients[i]);while(ssa_net_poll(host,t,&e)>0){} }
    client=ssa_net_join("127.0.0.1",ssa_net_port(host),0xdeadbeef,t);assert(client);
    {uint64_t end=t+1000;for(;t<end;t+=5){assert(ssa_net_poll(host,t,&e)==0);assert(ssa_net_poll(client,t,&e)==0);}}
    assert(ssa_net_poll(client,t+10000,&e)==1 && e.type==SSA_NET_DISCONNECTED && e.disconnect_reason==SSA_NET_TIMED_OUT);
    ssa_net_close(client);ssa_net_close(host);
    puts("PASS UDP loopback: handshake/data/ACK loss, duplicate suppression, ordered echo, backpressure, 3 peers, compatibility rejection, timeout and disconnect");return 0;
}
