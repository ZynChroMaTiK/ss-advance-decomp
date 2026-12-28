#include "ssa/coop_agreement.h"
#include "ssa/net.h"
#include "coop_agreement_internal.h"
#include "coop_lobby_internal.h"
#include <stdlib.h>
#include <string.h>
struct SsaCoopAgreement {
    SsaNet *net;SsaCoopAgreementDescriptor descriptor;SsaCoopAgreementInfo info;
    unsigned host,transport,sent,matched,configured,ready,committed,slots;
    uint64_t created,now;
    unsigned lobby_bound,lobby_begin,stream,peer_slots[SSA_NET_PEERS];
};
static uint32_t get(const uint8_t *p,unsigned n){uint32_t v=0;for(unsigned i=0;i<n;++i)v|=(uint32_t)p[i]<<(i*8);return v;}
static int valid(const SsaCoopAgreementDescriptor *d,unsigned stream){
    if(!d)return 0;
    const uint8_t *p=d->bytes;unsigned identity=0,rom=0,players=get(p+12,2);
    const char *magic=stream==2?"SSACNET4":stream?"SSACNET2":"SSACNET1";
    uint32_t protocol=stream==2?SSA_COOP_CHECKED_PROTOCOL:stream?SSA_COOP_STREAM_PROTOCOL:SSA_COOP_NET_PROTOCOL;
    if(memcmp(p,magic,8) || get(p+8,4)!=protocol || players<1 || players>SSA_MAX_PLAYERS ||
       get(p+14,2)>=16 || p[16]>1 || p[17]!=1 || p[18] || p[19] || get(p+20,4)!=2u+p[16])return 0;
    for(unsigned i=0;i<32;++i){identity|=p[24+i];rom|=p[56+i];}
    for(unsigned i=88;i<96;++i)if(p[i])return 0;
    return identity && rom;
}
static unsigned count(unsigned bits){unsigned n=0;while(bits){n+=bits&1;bits>>=1;}return n;}
static int fail(SsaCoopAgreement *s,unsigned reason){
    if(s->info.state!=SSA_COOP_AGREEMENT_FAILED){s->info.failure=reason;s->info.state=SSA_COOP_AGREEMENT_FAILED;
        for(unsigned i=0;i<SSA_NET_PEERS;++i)if(s->transport&(1u<<i))(void)ssa_net_disconnect(s->net,i);}
    return -1;
}
static SsaCoopAgreement *make(SsaNet *net,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){
    if(!net)return NULL;
    SsaCoopAgreement *s=calloc(1,sizeof *s);if(!s){ssa_net_close(net);return NULL;}
    s->net=net;s->descriptor=*d;s->info.players=get(d->bytes+12,2);s->info.local=slot;
    s->info.connected=s->info.matched=1;s->slots=1u<<slot;s->created=s->now=now;return s;
}
SsaCoopAgreement *ssa_coop_agreement_host(uint16_t port,const SsaCoopAgreementDescriptor *d,uint64_t now){
    if(!valid(d,0))return NULL;
    SsaCoopAgreement *s=make(ssa_net_host(port,SSA_COOP_NET_PROTOCOL,now),d,0,now);if(s)s->host=1;return s;
}
SsaCoopAgreement *ssa_coop_agreement_join(const char *ip,uint16_t port,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){
    if(!valid(d,0) || !slot || slot>=get(d->bytes+12,2))return NULL;
    return make(ssa_net_join(ip,port,SSA_COOP_NET_PROTOCOL,now),d,slot,now);
}
uint16_t ssa_coop_agreement_port(const SsaCoopAgreement *s){return s?ssa_net_port(s->net):0;}
SsaCoopAgreementInfo ssa_coop_agreement_info(const SsaCoopAgreement *s){
    SsaCoopAgreementInfo bad={0};bad.state=SSA_COOP_AGREEMENT_FAILED;return s?s->info:bad;
}
static int message(SsaCoopAgreement *s,const SsaNetEvent *e){
    unsigned bit=1u<<e->peer;const uint8_t *p=e->data;
    if(e->type!=SSA_NET_MESSAGE_RECEIVED)return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
    if(!(s->matched&bit)){
        SsaCoopAgreementDescriptor other;
        if(e->size!=98 || p[0]!='D')return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
        memcpy(other.bytes,p+2,sizeof other.bytes);
        if(!valid(&other,s->stream) || memcmp(other.bytes,s->descriptor.bytes,sizeof other.bytes))return fail(s,SSA_COOP_AGREEMENT_CONTENT);
        if(s->lobby_bound && p[1]!=s->peer_slots[e->peer])return fail(s,SSA_COOP_AGREEMENT_SLOT);
        if(s->host){if(!p[1] || p[1]>=s->info.players || (s->slots&(1u<<p[1])))return fail(s,SSA_COOP_AGREEMENT_SLOT);s->slots|=1u<<p[1];}
        else if(p[1])return fail(s,SSA_COOP_AGREEMENT_SLOT);
        s->peer_slots[e->peer]=p[1];s->matched|=bit;s->info.matched=1+count(s->matched);return 0;
    }
    if(s->host){
        if(e->size!=1 || p[0]!='R' || !(s->configured&bit) || (s->ready&bit))return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
        s->ready|=bit;return 0;
    }
    if(e->size==2 && p[0]=='C' && p[1]==s->info.players && !s->configured){
        s->configured=bit;s->info.connected=s->info.matched=s->info.players;return 0;
    }
    if(e->size==1 && p[0]=='S' && s->ready && !s->committed){s->committed=bit;s->info.state=SSA_COOP_AGREEMENT_AGREED;return 0;}
    return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
}
static int send_pending(SsaCoopAgreement *s){
    unsigned full=(1u<<s->info.players)-1;
    for(unsigned i=0;i<SSA_NET_PEERS;++i){unsigned bit=1u<<i;uint8_t p[98];size_t n;unsigned *mask;
        if(!(s->transport&bit))continue;
        if(s->lobby_begin&bit){p[0]='G';n=1;
            int result=ssa_net_send(s->net,i,p,n);
            if(result<0)return fail(s,SSA_COOP_AGREEMENT_NETWORK);
            if(result)s->lobby_begin&=~bit;
            continue;
        }
        if(!(s->sent&bit)){p[0]='D';p[1]=(uint8_t)s->info.local;memcpy(p+2,s->descriptor.bytes,96);n=98;mask=&s->sent;}
        else if(s->host && s->slots==full && !(s->configured&bit)){p[0]='C';p[1]=(uint8_t)s->info.players;n=2;mask=&s->configured;}
        else if(!s->host && s->configured && !s->ready){p[0]='R';n=1;mask=&s->ready;}
        else if(s->host && s->slots==full && s->ready==s->transport && !(s->committed&bit)){p[0]='S';n=1;mask=&s->committed;}
        else continue;
        int result=ssa_net_send(s->net,i,p,n);if(result<0)return fail(s,SSA_COOP_AGREEMENT_NETWORK);if(result)*mask|=bit;
    }
    if(s->host && s->slots==full && s->committed==s->transport)s->info.state=SSA_COOP_AGREEMENT_AGREED;
    return 0;
}
static int poll(SsaCoopAgreement *s,uint64_t now,SsaNetEvent *command){
    if(!s || s->info.state==SSA_COOP_AGREEMENT_FAILED)return -1;
    if(now<s->now)return fail(s,SSA_COOP_AGREEMENT_CLOCK);
    s->now=now;
    if(s->host)for(unsigned i=0;i<SSA_NET_PEERS;++i)ssa_net_player(s->net,i,s->peer_slots[i]);
    if(s->info.state==SSA_COOP_AGREEMENT_WAITING && now-s->created>=30000)return fail(s,SSA_COOP_AGREEMENT_TIMEOUT);
    for(unsigned budget=0;budget<128;++budget){SsaNetEvent e;int result=ssa_net_poll(s->net,now,&e);
        if(result<0)return fail(s,SSA_COOP_AGREEMENT_NETWORK);
        if(!result)break;
        if(e.peer>=SSA_NET_PEERS)return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
        unsigned bit=1u<<e.peer;
        if(e.type==SSA_NET_CONNECTED){
            if(s->transport&bit)return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
            if(s->info.state!=SSA_COOP_AGREEMENT_WAITING || count(s->transport)>=s->info.players-1){(void)ssa_net_disconnect(s->net,e.peer);continue;}
            if(!s->host && e.peer)return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
            s->transport|=bit;s->info.connected=1+count(s->transport);
        }else if(e.type==SSA_NET_DISCONNECTED){
            if(s->transport&bit)return fail(s,e.disconnect_reason==SSA_NET_TIMED_OUT?SSA_COOP_AGREEMENT_TIMEOUT:SSA_COOP_AGREEMENT_LEFT);
            if(!s->host)return fail(s,SSA_COOP_AGREEMENT_TIMEOUT);
        }else if(s->transport&bit){
            if(s->stream && e.type==SSA_NET_MESSAGE_RECEIVED && e.size>=20 &&
               (!memcmp(e.data,"SSACMD01",8) || !memcmp(e.data,"SSACMD02",8) || (s->stream==2 &&
                (!memcmp(e.data,"SSACHS01",8) || !memcmp(e.data,"SSACTR01",8))))){
                if(!command || !(s->committed&bit))return fail(s,SSA_COOP_AGREEMENT_PROTOCOL);
                if(send_pending(s)<0)return -1;
                e.peer=s->peer_slots[e.peer];*command=e;return 1;
            }
            if(message(s,&e)<0)return -1;
        }
    }
    return send_pending(s);
}
int ssa_coop_agreement_poll(SsaCoopAgreement *s,uint64_t now){return poll(s,now,NULL);}
static SsaCoopAgreement *stream_open(const char *ip,uint16_t port,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now,unsigned host,unsigned stream){
    if(!valid(d,0) || (host?slot!=0:!slot || slot>=get(d->bytes+12,2)))return NULL;
    uint32_t protocol=stream==2?SSA_COOP_CHECKED_PROTOCOL:SSA_COOP_STREAM_PROTOCOL;
    SsaCoopAgreementDescriptor copy=*d;memcpy(copy.bytes,stream==2?"SSACNET4":"SSACNET2",8);
    for(unsigned i=0;i<4;++i)copy.bytes[8+i]=(uint8_t)(protocol>>(8*i));
    SsaNet *net=host?ssa_net_host(port,protocol,now):ssa_net_join(ip,port,protocol,now);
    SsaCoopAgreement *s=make(net,&copy,slot,now);if(s){s->stream=stream;s->host=host;}return s;
}
SsaCoopAgreement *ssa_coop_stream_host(uint16_t port,const SsaCoopAgreementDescriptor *d,uint64_t now){return stream_open(NULL,port,d,0,now,1,1);}
SsaCoopAgreement *ssa_coop_stream_join(const char *ip,uint16_t port,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){return stream_open(ip,port,d,slot,now,0,1);}
SsaCoopAgreement *ssa_coop_checked_stream(const char *ip,uint16_t port,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){
    return stream_open(ip,port,d,slot,now,ip==NULL,2);
}
SsaCoopAgreement *ssa_coop_checked_stream_lobby(SsaCoopLobby *lobby,const SsaCoopAgreementDescriptor *d,uint64_t now){
    SsaCoopLobbyInfo info=ssa_coop_lobby_info(lobby);
    if(!valid(d,0) || info.state!=SSA_COOP_LOBBY_STARTING ||
       get(d->bytes+12,2)!=info.config.players || get(d->bytes+14,2)>=info.config.maps ||
       d->bytes[16]!=info.config.friendly_fire || memcmp(d->bytes+24,info.config.identity,32))return NULL;
    SsaCoopAgreement *s=calloc(1,sizeof *s);if(!s)return NULL;
    s->net=ssa_coop_lobby_take(lobby,&s->transport,s->peer_slots);
    if(!s->net){free(s);return NULL;}
    s->descriptor=*d;memcpy(s->descriptor.bytes,"SSACNET4",8);
    for(unsigned i=0;i<4;++i)s->descriptor.bytes[8+i]=(uint8_t)(SSA_COOP_CHECKED_PROTOCOL>>(8*i));
    s->lobby_bound=1;s->stream=2;s->host=info.host;s->info.players=info.config.players;s->info.local=info.local;
    s->info.connected=1+count(s->transport);s->info.matched=1;s->slots=1u<<info.local;
    s->created=s->now=now;s->lobby_begin=info.host?s->transport:0;return s;
}
int ssa_coop_stream_poll(SsaCoopAgreement *s,uint64_t now,SsaNetEvent *out){if(!s || !s->stream || !out)return -1;return poll(s,now,out);}
int ssa_coop_stream_send(SsaCoopAgreement *s,unsigned slot,const void *data,size_t size){
    if(!s || !s->stream || s->info.state!=SSA_COOP_AGREEMENT_AGREED || slot>=s->info.players || slot==s->info.local)return -1;
    for(unsigned i=0;i<SSA_NET_PEERS;++i)if((s->committed&(1u<<i)) && s->peer_slots[i]==slot)return ssa_net_send(s->net,i,data,size);
    return -1;
}
void ssa_coop_agreement_close(SsaCoopAgreement *s){if(s){ssa_net_close(s->net);free(s);}}

int ssa_coop_stream_ping(const SsaCoopAgreement *s,unsigned player,unsigned *ms){return s && player<s->info.players?ssa_net_ping(s->net,player,ms):0;}
