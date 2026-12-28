#include "ssa/net.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <bcrypt.h>
typedef SOCKET NetSocket;
#define BAD_SOCKET INVALID_SOCKET
#define close_socket closesocket
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
typedef int NetSocket;
#define BAD_SOCKET (-1)
#define close_socket close
#endif
enum { HEADER=32, HELLO=1,WELCOME,READY,DATA,ACK,PING,BYE,DATAGRAM,PROBE,ECHO,LATENCY };
enum { CHALLENGES=64, CHALLENGE_BURST=32 };
typedef struct Challenge {
    struct sockaddr_in address;
    uint64_t nonce,token,created,sent;
} Challenge;
typedef struct Peer {
    struct sockaddr_in address;
    uint64_t nonce,token,seen,sent;
    uint32_t tx,rx;
    uint32_t datagram_tx,datagram_rx;
    unsigned state,pending,player;
    uint32_t probe;uint64_t probe_at,sampled_at;unsigned rtt,has_rtt,probe_pending;
    size_t size;
    uint8_t data[SSA_NET_MESSAGE];
} Peer;
struct SsaNet {
    NetSocket socket;
    uint32_t compatibility;
    uint64_t now,latency_at,report_at;
    unsigned report_valid;uint16_t reported[SSA_MAX_PLAYERS];
    uint16_t port;
    unsigned host;
    Challenge challenges[CHALLENGES];
    unsigned challenge_cursor,challenge_budget,challenge_retry_budget,challenge_retry_cursor;
    uint64_t challenge_window;
    Peer peers[SSA_NET_PEERS];
};
static void put(uint8_t *p,uint64_t v,unsigned n){unsigned i;for(i=0;i<n;++i)p[i]=(uint8_t)(v>>(i*8));}
static uint64_t get(const uint8_t *p,unsigned n){uint64_t v=0;unsigned i;for(i=0;i<n;++i)v|=(uint64_t)p[i]<<(i*8);return v;}
static int random_id(uint64_t *v){
#ifdef _WIN32
    if(BCryptGenRandom(NULL,(PUCHAR)v,sizeof(*v),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return -1;
#else
    FILE *f=fopen("/dev/urandom","rb");size_t n;if(!f)return -1;n=fread(v,1,sizeof(*v),f);fclose(f);if(n!=sizeof(*v))return -1;
#endif
    return *v?0:-1;
}
static int blocked(void){
#ifdef _WIN32
    return WSAGetLastError()==WSAEWOULDBLOCK;
#else
    return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR;
#endif
}
static int emit(SsaNet *n,Peer *p,unsigned type,uint32_t seq,const void *data,size_t size){
    uint8_t packet[HEADER+SSA_NET_MESSAGE];int result;
    memcpy(packet,"SSAN",4);packet[4]=1;packet[5]=(uint8_t)type;
    put(packet+6,size,2);put(packet+8,p->nonce,8);put(packet+16,p->token,8);
    put(packet+24,seq,4);put(packet+28,n->compatibility,4);
    if(size)memcpy(packet+HEADER,data,size);
    result=(int)sendto(n->socket,(const char *)packet,(int)(HEADER+size),0,
        (const struct sockaddr *)&p->address,sizeof(p->address));
    return result==(int)(HEADER+size)?0:blocked()?0:-1;
}
static int same_address(const struct sockaddr_in *a,const struct sockaddr_in *b){
    return a->sin_addr.s_addr==b->sin_addr.s_addr && a->sin_port==b->sin_port;
}
static int challenge_send(SsaNet *n,Challenge *c){Peer reply={0};
    if(!n->challenge_budget)return 0;
    --n->challenge_budget;c->sent=n->now;
    reply.address=c->address;reply.nonce=c->nonce;reply.token=c->token;
    return emit(n,&reply,WELCOME,0,NULL,0);
}
static SsaNet *open_socket(uint16_t port,uint32_t compatibility,uint64_t now){
    SsaNet *n;struct sockaddr_in address;
#ifdef _WIN32
    WSADATA w;u_long mode=1;int length=sizeof(address);
    if(WSAStartup(MAKEWORD(2,2),&w))return NULL;
#else
    socklen_t length=sizeof(address);
#endif
    n=(SsaNet *)calloc(1,sizeof(*n));if(!n){
#ifdef _WIN32
        WSACleanup();
#endif
        return NULL;
    }
    n->socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);n->now=now;n->compatibility=compatibility;
    n->challenge_window=now;n->challenge_budget=CHALLENGE_BURST;n->challenge_retry_budget=CHALLENGE_BURST/2;
    if(n->socket==BAD_SOCKET)goto fail;
#ifdef _WIN32
    if(ioctlsocket(n->socket,FIONBIO,&mode))goto fail;
#else
    if(fcntl(n->socket,F_SETFL,O_NONBLOCK)<0)goto fail;
#endif
    memset(&address,0,sizeof(address));address.sin_family=AF_INET;address.sin_port=htons(port);address.sin_addr.s_addr=htonl(INADDR_ANY);
    if(bind(n->socket,(struct sockaddr *)&address,sizeof(address)) || getsockname(n->socket,(struct sockaddr *)&address,&length))goto fail;
    n->port=ntohs(address.sin_port);return n;
fail: ssa_net_close(n);return NULL;
}
SsaNet *ssa_net_host(uint16_t port,uint32_t compatibility,uint64_t now){SsaNet *n=open_socket(port,compatibility,now);if(n)n->host=1;return n;}
SsaNet *ssa_net_join(const char *host,uint16_t port,uint32_t compatibility,uint64_t now){
    SsaNet *n;Peer *p;if(!host || !port)return NULL;
    n=open_socket(0,compatibility,now);if(!n)return NULL;p=&n->peers[0];
    p->address.sin_family=AF_INET;p->address.sin_port=htons(port);
    if(inet_pton(AF_INET,host,&p->address.sin_addr)!=1 || random_id(&p->nonce)<0){ssa_net_close(n);return NULL;}
    p->state=1;p->seen=now;p->tx=p->rx=1;
    if(emit(n,p,HELLO,0,NULL,0)<0){ssa_net_close(n);return NULL;}p->sent=now;return n;
}
uint16_t ssa_net_port(const SsaNet *n){return n?n->port:0;}
void ssa_net_player(SsaNet *n,unsigned peer,unsigned player){
    if(n && n->host && peer<SSA_NET_PEERS && player>0 && player<SSA_MAX_PLAYERS)n->peers[peer].player=player;
}
int ssa_net_ping(const SsaNet *n,unsigned player,unsigned *ms){
    if(!n || !ms || player>=SSA_MAX_PLAYERS)return 0;
    if(!player){*ms=0;return 1;}
    if(n->host){for(unsigned i=0;i<SSA_NET_PEERS;++i){const Peer *p=&n->peers[i];
        if(p->state==2 && p->player==player && p->has_rtt && n->now-p->sampled_at<=5000){*ms=p->rtt;return 1;}}}
    else if(n->report_valid && n->now-n->report_at<=5000 && n->reported[player]!=UINT16_MAX){*ms=n->reported[player];return 1;}
    return 0;
}
/* Old peers ignore these new optional packet types. Never surfaced as game
 * messages, retransmitted, or counted as connection liveness. */
static void latency_send(SsaNet *n){
    if(!n->host || n->now-n->latency_at<1000)return;n->latency_at=n->now;
    uint8_t report[34]={1,SSA_MAX_PLAYERS};
    for(unsigned i=0;i<SSA_MAX_PLAYERS;++i){unsigned ms;put(report+2+2*i,ssa_net_ping(n,i,&ms)?ms:UINT16_MAX,2);}
    for(unsigned i=0;i<SSA_NET_PEERS;++i){Peer *p=&n->peers[i];if(p->state!=2)continue;
        if(!p->probe_pending || n->now-p->probe_at>5000){
            if(!++p->probe)++p->probe;p->probe_at=n->now;p->probe_pending=1;
            (void)emit(n,p,PROBE,p->probe,NULL,0);
        }
        if(n->host)(void)emit(n,p,LATENCY,0,report,sizeof report);
    }
}
int ssa_net_send(SsaNet *n,unsigned peer,const void *data,size_t size){
    Peer *p;if(!n || peer>=SSA_NET_PEERS || !data || !size || size>SSA_NET_MESSAGE)return -1;
    p=&n->peers[peer];if(p->state!=2 || p->pending || !p->tx)return 0;
    memcpy(p->data,data,size);p->size=size;p->pending=1;
    if(emit(n,p,DATA,p->tx,data,size)<0){p->pending=0;return -1;}p->sent=n->now;return 1;
}
static int event(SsaNetEvent *e,unsigned type,unsigned peer){memset(e,0,sizeof(*e));e->type=type;e->peer=peer;return 1;}
int ssa_net_send_datagram(SsaNet *n,unsigned peer,const void *data,size_t size){
    Peer *p;if(!n || peer>=SSA_NET_PEERS || !data || !size || size>SSA_NET_MESSAGE)return -1;
    p=&n->peers[peer];if(p->state!=2 || p->datagram_tx==UINT32_MAX)return 0;
    return emit(n,p,DATAGRAM,++p->datagram_tx,data,size)<0?-1:1;
}
int ssa_net_poll(SsaNet *n,uint64_t now,SsaNetEvent *e){
    unsigned i,budget=64;uint8_t packet[HEADER+SSA_NET_MESSAGE+1];
    if(!n || !e || now<n->now)return -1;
    n->now=now;
    /* Incomplete handshakes never reserve connected-player slots. Replies are
     * bounded globally and per endpoint (not per IP, preserving shared NATs). */
    if(now-n->challenge_window>=250){
        n->challenge_window=now;n->challenge_budget=CHALLENGE_BURST;n->challenge_retry_budget=CHALLENGE_BURST/2;}
    if(n->host)for(i=0;i<CHALLENGES;++i){Challenge *c=&n->challenges[i];
        if(!c->nonce)continue;
        if(now-c->created>=10000){memset(c,0,sizeof(*c));continue;}
    }
    if(n->host)for(i=0;i<CHALLENGES && n->challenge_budget && n->challenge_retry_budget;++i){
        Challenge *c=&n->challenges[n->challenge_retry_cursor++%CHALLENGES];
        if(c->nonce && now-c->sent>=250){--n->challenge_retry_budget;if(challenge_send(n,c)<0)return -1;}}
    for(i=0;i<SSA_NET_PEERS;++i){Peer *p=&n->peers[i];if(!p->state)continue;
        if(now-p->seen>=10000){memset(p,0,sizeof(*p));event(e,SSA_NET_DISCONNECTED,i);e->disconnect_reason=SSA_NET_TIMED_OUT;return 1;}
        if(now-p->sent>= (p->state==1?250u:p->pending?100u:1000u)){
            unsigned type=p->state==1?(n->host?WELCOME:HELLO):p->pending?DATA:PING;
            if(emit(n,p,type,p->pending?p->tx:0,p->pending?p->data:NULL,p->pending?p->size:0)<0)return -1;
            p->sent=now;
        }
    }
    latency_send(n);
    while(budget--){struct sockaddr_in from;int length,result;unsigned type,slot=SSA_NET_PEERS;size_t size;uint64_t nonce,token;uint32_t seq;Peer *p;
#ifdef _WIN32
        int from_length=sizeof(from);
#else
        socklen_t from_length=sizeof(from);
#endif
        length=(int)recvfrom(n->socket,(char *)packet,sizeof(packet),0,(struct sockaddr *)&from,&from_length);
        if(length<0){
#ifdef _WIN32
            if(WSAGetLastError()==WSAEMSGSIZE || WSAGetLastError()==WSAECONNRESET)continue;
#endif
            return blocked()?0:-1;
        }
        if(length<HEADER || memcmp(packet,"SSAN",4) || packet[4]!=1 || get(packet+28,4)!=n->compatibility)continue;
        type=packet[5];size=(size_t)get(packet+6,2);nonce=get(packet+8,8);token=get(packet+16,8);seq=(uint32_t)get(packet+24,4);
        if(type<HELLO || type>LATENCY || size>SSA_NET_MESSAGE || (size_t)length!=HEADER+size || !nonce ||
            ((type!=DATA && type!=DATAGRAM && type!=LATENCY) && size) || ((type==DATA || type==DATAGRAM) && !size))continue;
        for(i=0;i<SSA_NET_PEERS;++i)if(n->peers[i].state && n->peers[i].address.sin_addr.s_addr==from.sin_addr.s_addr && n->peers[i].address.sin_port==from.sin_port && n->peers[i].nonce==nonce){slot=i;break;}
        if(n->host && type==HELLO && !token){
            Challenge *c=NULL;
            if(!n->challenge_budget)continue;
            if(slot!=SSA_NET_PEERS){
                p=&n->peers[slot];if(now-p->sent<250)continue;
                --n->challenge_budget;p->sent=now;if(emit(n,p,WELCOME,0,NULL,0)<0)return -1;
                continue;}
            for(i=0;i<CHALLENGES;++i)if(n->challenges[i].nonce && same_address(&n->challenges[i].address,&from)){c=&n->challenges[i];break;}
            if(c && now-c->sent<250)continue;
            if(!c){for(i=0;i<CHALLENGES;++i)if(!n->challenges[i].nonce){c=&n->challenges[i];break;}}
            if(!c)c=&n->challenges[n->challenge_cursor++%CHALLENGES];
            if(c->nonce!=nonce || !same_address(&c->address,&from)){
                memset(c,0,sizeof(*c));if(random_id(&c->token)<0)return -1;
                c->address=from;c->nonce=nonce;c->created=now;}
            if(challenge_send(n,c)<0)return -1;
            continue;
        }
        if(n->host && type==READY && token && slot==SSA_NET_PEERS){
            Challenge *c=NULL;
            for(i=0;i<CHALLENGES;++i)if(n->challenges[i].nonce==nonce && n->challenges[i].token==token &&
                same_address(&n->challenges[i].address,&from)){c=&n->challenges[i];break;}
            if(!c)continue;
            for(i=0;i<SSA_NET_PEERS;++i)if(!n->peers[i].state){slot=i;break;}
            if(slot==SSA_NET_PEERS)continue;
            p=&n->peers[slot];memset(p,0,sizeof(*p));p->address=from;p->nonce=nonce;p->token=token;
            p->state=2;p->seen=p->sent=now;p->tx=p->rx=1;memset(c,0,sizeof(*c));
            return event(e,SSA_NET_CONNECTED,slot);
        }
        if(slot==SSA_NET_PEERS)continue;
        p=&n->peers[slot];
        if(!n->host && type==WELCOME && token && (p->state==1 || p->token==token)){
            unsigned fresh=p->state==1;p->token=token;p->state=2;p->seen=now;
            if(emit(n,p,READY,0,NULL,0)<0)return -1;
            if(fresh)return event(e,SSA_NET_CONNECTED,slot);
            continue;
        }
        if(!token || token!=p->token)continue;
        if(n->host && p->state==1 && type==READY){p->state=2;p->seen=now;return event(e,SSA_NET_CONNECTED,slot);}
        if(p->state!=2)continue;
        if(type>=PROBE){
            if(type==PROBE && seq)(void)emit(n,p,ECHO,seq,NULL,0);
            else if(type==ECHO && seq && seq==p->probe && p->probe_pending && now-p->probe_at<=5000){
                unsigned sample=(unsigned)(now-p->probe_at);
                p->rtt=p->has_rtt?(p->rtt*3+sample+2)/4:sample;
                p->sampled_at=now;p->has_rtt=1;p->probe_pending=0;
            }else if(type==LATENCY && !n->host && !seq && size==34 && packet[HEADER]==1 && packet[HEADER+1]==SSA_MAX_PLAYERS){
                for(unsigned j=0;j<SSA_MAX_PLAYERS;++j)n->reported[j]=(uint16_t)get(packet+HEADER+2+2*j,2);
                n->report_at=now;n->report_valid=1;
            }
            continue;
        }
        p->seen=now;
        if(type==BYE){memset(p,0,sizeof(*p));event(e,SSA_NET_DISCONNECTED,slot);e->disconnect_reason=SSA_NET_LEFT;return 1;}
        if(type==ACK && p->pending && seq==p->tx){p->pending=0;++p->tx;}
        if(type==DATAGRAM && seq>p->datagram_rx){
            p->datagram_rx=seq;event(e,SSA_NET_DATAGRAM_RECEIVED,slot);
            e->size=size;memcpy(e->data,packet+HEADER,size);return 1;
        }
        if(type==DATA && seq && seq<=p->rx){
            result=emit(n,p,ACK,seq,NULL,0);if(result<0)return -1;
            if(seq==p->rx){++p->rx;event(e,SSA_NET_MESSAGE_RECEIVED,slot);e->size=size;memcpy(e->data,packet+HEADER,size);return 1;}
        }
    }
    return 0;
}
void ssa_net_close(SsaNet *n){unsigned i;if(!n)return;
    if(n->socket!=BAD_SOCKET){for(i=0;i<SSA_NET_PEERS;++i)if(n->peers[i].state==2)(void)emit(n,&n->peers[i],BYE,0,NULL,0);close_socket(n->socket);}
    free(n);
#ifdef _WIN32
    WSACleanup();
#endif
}
int ssa_net_disconnect(SsaNet *n,unsigned peer){Peer *p;if(!n || peer>=SSA_NET_PEERS)return -1;
    p=&n->peers[peer];if(p->state==2)(void)emit(n,p,BYE,0,NULL,0);memset(p,0,sizeof(*p));return 0;
}
