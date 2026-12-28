#ifndef SSA_NET_TEST_RELAY_H
#define SSA_NET_TEST_RELAY_H
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Socket;
#define CLOSE closesocket
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
typedef int Socket;
#define CLOSE close
#endif
typedef struct Relay {Socket socket;struct sockaddr_in host,client;unsigned dropped,duplicates;
    unsigned chaos,datagrams,lost,reordered;int delayed_size;uint8_t delayed[1100];struct sockaddr_in delayed_to;
} Relay;
static uint16_t relay_open(Relay *r,uint16_t host){struct sockaddr_in a;
#ifdef _WIN32
    int len=sizeof(a);u_long mode=1;
#else
    socklen_t len=sizeof(a);
#endif
    memset(r,0,sizeof(*r));r->socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    memset(&a,0,sizeof(a));a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(bind(r->socket,(struct sockaddr *)&a,sizeof(a))==0);assert(getsockname(r->socket,(struct sockaddr *)&a,&len)==0);
    r->host=a;r->host.sin_port=htons(host);
#ifdef _WIN32
    assert(ioctlsocket(r->socket,FIONBIO,&mode)==0);
#else
    assert(fcntl(r->socket,F_SETFL,O_NONBLOCK)==0);
#endif
    return ntohs(a.sin_port);
}
static void relay_pump(Relay *r){unsigned budget=64;while(budget--){uint8_t data[1100];struct sockaddr_in from,*to;int n;
#ifdef _WIN32
    int len=sizeof(from);
#else
    socklen_t len=sizeof(from);
#endif
    n=(int)recvfrom(r->socket,(char *)data,sizeof(data),0,(struct sockaddr *)&from,&len);if(n<0)return;
    if(from.sin_port==r->host.sin_port)to=&r->client;else{r->client=from;to=&r->host;}
    if(n>=32 && data[5]<=5 && !(r->dropped&(1u<<data[5]))){r->dropped|=1u<<data[5];continue;}
    if(r->chaos && n>=32 && data[5]==8){++r->datagrams;
        if(r->datagrams%7==0){++r->lost;continue;}
        if(r->datagrams%5==0 && !r->delayed_size){memcpy(r->delayed,data,(size_t)n);r->delayed_size=n;r->delayed_to=*to;continue;}
    }
    assert(sendto(r->socket,(const char *)data,n,0,(struct sockaddr *)to,sizeof(*to))==n);
    if(r->delayed_size){assert(sendto(r->socket,(const char *)r->delayed,r->delayed_size,0,(struct sockaddr *)&r->delayed_to,sizeof(r->delayed_to))==r->delayed_size);r->delayed_size=0;++r->reordered;}
    if(n>=32 && data[5]==4){assert(sendto(r->socket,(const char *)data,n,0,(struct sockaddr *)to,sizeof(*to))==n);++r->duplicates;}
}}

#endif
