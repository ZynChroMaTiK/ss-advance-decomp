/* Local-only audit, compiled separately; no traffic leaves loopback. */
#include "../src/net.c"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) {fprintf(stderr,"audit failed at %d\n",__LINE__);return 1;} } while(0)
static int bounded_challenges(void){
    SsaNet *host=ssa_net_host(0,0x5353410f,0);SsaNetEvent event_data;
    SOCKET senders[CHALLENGES];struct sockaddr_in to;uint8_t packet[32]={0};
    unsigned i,count=0;Challenge challenge;
    CHECK(host);memset(&to,0,sizeof to);to.sin_family=AF_INET;to.sin_port=htons(ssa_net_port(host));
    CHECK(inet_pton(AF_INET,"127.0.0.1",&to.sin_addr)==1);
    memcpy(packet,"SSAN",4);packet[4]=1;packet[5]=HELLO;put(packet+28,0x5353410f,4);
    for(i=0;i<CHALLENGES;++i){senders[i]=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);CHECK(senders[i]!=INVALID_SOCKET);
        put(packet+8,i+1,8);CHECK(sendto(senders[i],(const char *)packet,sizeof packet,0,(struct sockaddr *)&to,sizeof to)==sizeof packet);}
    for(i=0;i<20;++i){CHECK(ssa_net_poll(host,0,&event_data)==0);Sleep(1);}
    for(i=0;i<CHALLENGES;++i)count+=host->challenges[i].nonce!=0;
    CHECK(count==CHALLENGE_BURST && host->challenge_budget==0);
    for(i=0;i<SSA_NET_PEERS;++i)CHECK(!host->peers[i].state);
    challenge=host->challenges[0];CHECK(challenge.nonce && challenge.nonce<=CHALLENGES);
    packet[5]=READY;put(packet+8,challenge.nonce,8);put(packet+16,challenge.token^1,8);
    CHECK(sendto(senders[challenge.nonce-1],(const char *)packet,sizeof packet,0,(struct sockaddr *)&to,sizeof to)==sizeof packet);
    for(i=0;i<5;++i){CHECK(ssa_net_poll(host,20,&event_data)==0);Sleep(1);}
    for(i=0;i<SSA_NET_PEERS;++i)CHECK(!host->peers[i].state);
    /* A genuine token is useless after expiry, and pending expiry emits no
     * player departure. Same-IP clients had independent challenges above. */
    CHECK(ssa_net_poll(host,10000,&event_data)==0);put(packet+16,challenge.token,8);
    CHECK(sendto(senders[challenge.nonce-1],(const char *)packet,sizeof packet,0,(struct sockaddr *)&to,sizeof to)==sizeof packet);
    for(i=0;i<5;++i){CHECK(ssa_net_poll(host,10001,&event_data)==0);Sleep(1);}
    for(i=0;i<SSA_NET_PEERS;++i)CHECK(!host->peers[i].state);
    for(i=0;i<CHALLENGES;++i){CHECK(!host->challenges[i].nonce);closesocket(senders[i]);}
    ssa_net_close(host);return 0;
}
int main(void) {
    SsaNet *host=ssa_net_host(0,0x5353410f,0), *guest;
    SsaNetEvent event_data;SOCKET sender;struct sockaddr_in to;
    uint8_t hello[32]={0};unsigned i,pending=0,connected=0;int result;
    CHECK(host);sender=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);CHECK(sender!=INVALID_SOCKET);
    memset(&to,0,sizeof to);to.sin_family=AF_INET;to.sin_port=htons(ssa_net_port(host));
    CHECK(inet_pton(AF_INET,"127.0.0.1",&to.sin_addr)==1);
    memcpy(hello,"SSAN",4);hello[4]=1;hello[5]=HELLO;put(hello+28,0x5353410f,4);
    for(i=0;i<SSA_NET_PEERS;++i) {
        put(hello+8,i+1,8);
        CHECK(sendto(sender,(const char *)hello,sizeof hello,0,(struct sockaddr *)&to,sizeof to)==sizeof hello);
    }
    for(i=0;i<20;++i){CHECK(ssa_net_poll(host,i,&event_data)==0);Sleep(1);}
    for(i=0;i<SSA_NET_PEERS;++i)pending+=host->peers[i].state==1;
    CHECK(pending==0);
    {unsigned challenges=0;for(i=0;i<CHALLENGES;++i)challenges+=host->challenges[i].nonce!=0;CHECK(challenges==1);}
    guest=ssa_net_join("127.0.0.1",ssa_net_port(host),0x5353410f,20);CHECK(guest);
    for(i=20;i<1000 && !connected;i+=5) {
        while((result=ssa_net_poll(host,i,&event_data))>0)if(event_data.type==SSA_NET_CONNECTED)connected=1;
        CHECK(result==0);CHECK(ssa_net_poll(guest,i,&event_data)>=0);Sleep(1);
    }
    CHECK(connected);
    printf("{\"pending_player_slots\":%u,\"sender_sockets\":1,\"legitimate_join_blocked\":false,\"connected_before_timeout\":true}\n",pending);
    ssa_net_close(guest);ssa_net_close(host);closesocket(sender);
    CHECK(bounded_challenges()==0);puts("challenge burst limit / forged READY / expired READY / shared-IP endpoints: pass");return 0;
}
