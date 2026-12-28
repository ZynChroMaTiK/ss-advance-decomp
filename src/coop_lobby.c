#include "ssa/player_colors.h"
#include "ssa/coop_lobby.h"
#include "ssa/session_transition.h"
#include "coop_lobby_internal.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
enum { CONFIG_BYTES=165, ROW_BYTES=SSA_PLAYER_NAME_BYTES+2, ROSTER_BYTES=5+SSA_MAX_PLAYERS*ROW_BYTES };
struct SsaCoopLobby {
    SsaNet *net;SsaCoopLobbyInfo info;
    uint64_t now,created,countdown_deadline;
    unsigned countdown_seconds,launch_pending,countdown_sent[SSA_NET_PEERS];
    unsigned transport,configured,slots[SSA_NET_PEERS],content,profile_sent;
    unsigned final_sent;
    uint8_t before_seal[ROSTER_BYTES];
    uint8_t sent[SSA_NET_PEERS][ROSTER_BYTES];
    char name[SSA_PLAYER_NAME_BYTES];unsigned color;
};
static int text_valid(const char *s,size_t n){
    unsigned end=0;for(size_t i=0;i<n;++i){unsigned c=(unsigned char)s[i];
        if(!c)end=1;else if(end || c<32 || c>126)return 0;}
    return end;
}
static int config_valid(const SsaCoopLobbyConfig *c){
    unsigned any=0;if(!c || c->players<1 || c->players>SSA_MAX_PLAYERS || !c->maps || c->maps>16 ||
       c->friendly_fire>1 || !text_valid(c->title,sizeof c->title))return 0;
    for(unsigned i=0;i<32;++i)any|=c->identity[i];
    return any!=0;
}
static unsigned count(unsigned mask){unsigned n=0;while(mask){n+=mask&1;mask>>=1;}return n;}
static int fail(SsaCoopLobby *s){s->info.state=SSA_COOP_LOBBY_FAILED;s->info.can_start=0;return -1;}
static SsaCoopLobby *make(const char *name,unsigned color,uint64_t now){
    if(!name || strlen(name)>=SSA_PLAYER_NAME_BYTES || color>=SSA_PLAYER_COLORS)return NULL;
    SsaCoopLobby *s=calloc(1,sizeof *s);if(!s)return NULL;
    snprintf(s->name,sizeof s->name,"%s",*name?name:"Player");
    if(!text_valid(s->name,sizeof s->name)){free(s);return NULL;}
    s->color=color;s->now=s->created=now;return s;
}
SsaCoopLobby *ssa_coop_lobby_host_range(uint16_t port,const SsaCoopLobbyConfig *c,unsigned minimum,const char *name,unsigned color,uint64_t now){
    if(!config_valid(c) || minimum<1 || minimum>c->players)return NULL;
    SsaCoopLobby *s=make(name,color,now);if(!s)return NULL;
    s->net=ssa_net_host(port,SSA_COOP_LOBBY_PROTOCOL,now);
    if(!s->net){free(s);return NULL;}
    s->info.host=1;s->info.config=*c;s->info.connected=1;s->info.roster=s->info.ready=1;
    s->info.min_players=minimum;s->info.max_players=c->players;
    memcpy(s->info.names[0],s->name,sizeof s->name);s->info.colors[0]=(uint8_t)color;return s;
}
SsaCoopLobby *ssa_coop_lobby_host(uint16_t port,const SsaCoopLobbyConfig *c,const char *name,unsigned color,uint64_t now){
    return ssa_coop_lobby_host_range(port,c,c?c->players:0,name,color,now);
}
SsaCoopLobby *ssa_coop_lobby_join(const char *ip,uint16_t port,const char *name,unsigned color,uint64_t now){
    SsaCoopLobby *s=make(name,color,now);if(!s)return NULL;
    s->net=ssa_net_join(ip,port,SSA_COOP_LOBBY_PROTOCOL,now);
    if(!s->net){free(s);return NULL;}return s;
}
uint16_t ssa_coop_lobby_port(const SsaCoopLobby *s){return s?ssa_net_port(s->net):0;}
SsaCoopLobbyInfo ssa_coop_lobby_info(const SsaCoopLobby *s){
    SsaCoopLobbyInfo bad={0};bad.state=SSA_COOP_LOBBY_FAILED;return s?s->info:bad;
}
int ssa_coop_lobby_content(SsaCoopLobby *s,const uint8_t id[32]){
    if(!s || !id || s->info.state!=SSA_COOP_LOBBY_WAITING)return -1;
    if(!s->info.config.players || memcmp(id,s->info.config.identity,32))return 0;
    s->content=1;return 1;
}
static void drop(SsaCoopLobby *s,unsigned peer){
    unsigned bit=1u<<peer,slot=s->slots[peer];
    (void)ssa_net_disconnect(s->net,peer);s->transport&=~bit;s->configured&=~bit;
    s->info.roster&=~(1u<<slot);s->info.ready&=~(1u<<slot);
    memset(s->info.names[slot],0,SSA_PLAYER_NAME_BYTES);s->info.colors[slot]=0;
    memset(s->sent,0,sizeof s->sent);s->info.connected=count(s->info.roster);
}
static void encode_config(uint8_t *p,const SsaCoopLobbyConfig *c,unsigned slot){
    p[0]='C';p[1]=(uint8_t)slot;p[2]=(uint8_t)c->players;p[3]=(uint8_t)c->maps;p[4]=(uint8_t)c->friendly_fire;
    memcpy(p+5,c->identity,32);memcpy(p+37,c->title,128);
}
static void encode_roster(uint8_t *p,const SsaCoopLobbyInfo *i){
    p[0]='L';p[1]=(uint8_t)i->roster;p[2]=(uint8_t)(i->roster>>8);p[3]=(uint8_t)i->ready;p[4]=(uint8_t)(i->ready>>8);
    for(unsigned j=0;j<SSA_MAX_PLAYERS;++j){uint8_t *row=p+5+j*ROW_BYTES;
        memcpy(row,i->names[j],SSA_PLAYER_NAME_BYTES);row[SSA_PLAYER_NAME_BYTES]=i->colors[j];row[SSA_PLAYER_NAME_BYTES+1]=0;}
}
static void compact(SsaCoopLobby *s,unsigned roster,const uint8_t identity[32]){
    unsigned next=0,local=s->info.local;
    for(unsigned old=0;old<s->info.config.players;++old)if(roster&(1u<<old)){
        if(local==old)s->info.local=next;
        if(next!=old){memcpy(s->info.names[next],s->info.names[old],SSA_PLAYER_NAME_BYTES);s->info.colors[next]=s->info.colors[old];}
        /* Assign each peer once using its original bound slot. */
        for(unsigned peer=0;peer<SSA_NET_PEERS;++peer)if((s->transport&(1u<<peer)) && s->slots[peer]==old)s->slots[peer]=next;
        ++next;
    }
    for(unsigned i=next;i<SSA_MAX_PLAYERS;++i){memset(s->info.names[i],0,SSA_PLAYER_NAME_BYTES);s->info.colors[i]=0;}
    s->info.config.players=s->info.connected=next;s->info.roster=(1u<<next)-1;s->info.ready=1;
    memcpy(s->info.config.identity,identity,32);s->info.sealing=1;s->info.launch_roster=roster;s->info.can_start=0;
    s->content=s->profile_sent=0;
}
static int begin_countdown(SsaCoopLobby *s){
    s->launch_pending=1;s->info.can_start=0;
    if(!s->countdown_seconds){s->info.state=SSA_COOP_LOBBY_STARTING;return 1;}
    s->countdown_deadline=s->now+(uint64_t)s->countdown_seconds*1000;
    s->info.countdown=s->countdown_seconds;return 0;
}
int ssa_coop_lobby_countdown(SsaCoopLobby *s,unsigned seconds){
    if(!s || !s->info.host || s->info.state!=SSA_COOP_LOBBY_WAITING || s->info.sealing ||
       s->launch_pending || seconds>SSA_SESSION_COUNTDOWN_SECONDS)return -1;
    s->countdown_seconds=seconds;return 1;
}
static int receive(SsaCoopLobby *s,const SsaNetEvent *e){
    const uint8_t *p=e->data;
    if(e->type!=SSA_NET_MESSAGE_RECEIVED)return -1;
    if(((e->size==CONFIG_BYTES && p[0]=='C') || (e->size==CONFIG_BYTES+1 && p[0]=='R')) && !s->configured){
        SsaCoopLobbyConfig c={0};c.players=p[2];c.maps=p[3];c.friendly_fire=p[4];
        memcpy(c.identity,p+5,32);memcpy(c.title,p+37,128);
        if(!config_valid(&c) || !p[1] || p[1]>=c.players)return -1;
        unsigned minimum=p[0]=='R'?p[CONFIG_BYTES]:c.players;
        if(minimum<1 || minimum>c.players)return -1;
        s->info.min_players=minimum;s->info.max_players=c.players;
        s->info.config=c;s->info.local=p[1];s->configured=1;return 0;
    }
    if(e->size==35 && p[0]=='F' && s->configured && !s->info.sealing &&
       s->info.min_players<s->info.max_players && s->content && s->profile_sent==2){
        unsigned roster=p[1]|((unsigned)p[2]<<8),players=count(roster),any=0;
        for(unsigned i=3;i<35;++i)any|=p[i];
        if(!any || roster!=s->info.roster || roster!=s->info.ready || !(roster&1) ||
           !(roster&(1u<<s->info.local)) || players<s->info.min_players || players>=s->info.config.players)return -1;
        compact(s,roster,p+3);return 0;
    }
    if(e->size==ROSTER_BYTES && p[0]=='L' && s->configured){
        unsigned roster=p[1]|((unsigned)p[2]<<8),ready=p[3]|((unsigned)p[4]<<8),full=(1u<<s->info.config.players)-1;
        if((roster&~full) || (ready&~roster) || !(ready&1) || !(roster&(1u<<s->info.local)))return -1;
        for(unsigned j=0;j<SSA_MAX_PLAYERS;++j){const uint8_t *row=p+5+j*ROW_BYTES;
            if(!text_valid((const char *)row,SSA_PLAYER_NAME_BYTES) || row[SSA_PLAYER_NAME_BYTES]>=SSA_PLAYER_COLORS || row[SSA_PLAYER_NAME_BYTES+1])return -1;
            memcpy(s->info.names[j],row,SSA_PLAYER_NAME_BYTES);s->info.colors[j]=row[SSA_PLAYER_NAME_BYTES];}
        s->info.roster=roster;s->info.ready=ready;s->info.connected=count(roster);return 0;
    }
    if(e->size==2 && p[0]=='T' && s->configured && s->content && s->profile_sent==2 &&
       p[1]>=1 && p[1]<=SSA_SESSION_COUNTDOWN_SECONDS && s->info.ready==((1u<<s->info.config.players)-1)){
        if(s->info.countdown && p[1]>s->info.countdown)return -1;
        s->info.countdown=p[1];s->launch_pending=1;s->info.can_start=0;return 0;
    }
    if(e->size==1 && p[0]=='G' && s->configured && s->content && s->profile_sent==2){
        s->info.state=SSA_COOP_LOBBY_STARTING;s->info.countdown=0;return 0;
    }
    return -1;
}
int ssa_coop_lobby_poll(SsaCoopLobby *s,uint64_t now){
    if(!s || !s->net || s->info.state==SSA_COOP_LOBBY_FAILED)return -1;
    if(now<s->now)return fail(s);
    s->now=now;
    if(s->info.state==SSA_COOP_LOBBY_STARTING)return 1;
    if(!s->info.host && !s->configured && now-s->created>=30000)return fail(s);
    for(unsigned budget=0;budget<128;++budget){SsaNetEvent e;int r=ssa_net_poll(s->net,now,&e);
        if(r<0)return fail(s);
        if(!r)break;
        if(e.peer>=SSA_NET_PEERS)return fail(s);
        unsigned bit=1u<<e.peer;
        if(e.type==SSA_NET_CONNECTED){
            if(s->transport&bit)return fail(s);
            if(s->info.host){
                if(s->info.sealing || s->launch_pending){(void)ssa_net_disconnect(s->net,e.peer);continue;}
                unsigned slot=1;while(slot<s->info.config.players && (s->info.roster&(1u<<slot)))++slot;
                if(slot==s->info.config.players){(void)ssa_net_disconnect(s->net,e.peer);continue;}
                s->slots[e.peer]=slot;s->info.roster|=1u<<slot;
                snprintf(s->info.names[slot],SSA_PLAYER_NAME_BYTES,"Player %u",slot+1);
                s->info.connected=count(s->info.roster);
            }else if(e.peer)return fail(s);
            s->transport|=bit;
        }else if(e.type==SSA_NET_DISCONNECTED){
            if(!s->info.host)return fail(s);
            if((s->info.sealing || s->launch_pending) && (s->transport&bit))return fail(s);
            if(s->transport&bit)drop(s,e.peer);
        }else if(s->transport&bit){
            if(s->info.host){
                const uint8_t *p=e.data;
                if(e.type!=SSA_NET_MESSAGE_RECEIVED || e.size!=36+SSA_PLAYER_NAME_BYTES || p[0]!='P' || p[1]>1 || p[2]>=SSA_PLAYER_COLORS || p[3] ||
                   !(s->configured&bit) || !text_valid((const char *)p+36,SSA_PLAYER_NAME_BYTES) ||
                   (p[1] && memcmp(p+4,s->info.config.identity,32))){if(s->info.sealing || s->launch_pending)return fail(s);drop(s,e.peer);continue;}
                if(s->launch_pending && !p[1])return fail(s);
                unsigned slot=s->slots[e.peer];
                memcpy(s->info.names[slot],p+36,SSA_PLAYER_NAME_BYTES);s->info.colors[slot]=p[2];
                if(p[1])s->info.ready|=1u<<slot;else s->info.ready&=~(1u<<slot);
            }else if(receive(s,&e)<0)return fail(s);
            if(s->info.state==SSA_COOP_LOBBY_STARTING)return 1; /* Do not consume checked admission. */
        }
    }
    if(s->info.host){
        if(s->launch_pending)s->info.countdown=ssa_session_countdown(s->countdown_deadline,now);
        uint8_t roster[ROSTER_BYTES];encode_roster(roster,&s->info);
        for(unsigned peer=0;peer<SSA_NET_PEERS;++peer){unsigned bit=1u<<peer;if(!(s->transport&bit))continue;
            int r;
            if(!(s->configured&bit)){uint8_t p[CONFIG_BYTES+1];encode_config(p,&s->info.config,s->slots[peer]);
                unsigned size=CONFIG_BYTES;
                if(s->info.min_players<s->info.max_players){p[0]='R';p[CONFIG_BYTES]=(uint8_t)s->info.min_players;++size;}
                r=ssa_net_send(s->net,peer,p,size);if(r>0)s->configured|=bit;
            }else if(s->info.sealing && !(s->final_sent&bit)){
                if(memcmp(s->sent[peer],s->before_seal,ROSTER_BYTES)){
                    r=ssa_net_send(s->net,peer,s->before_seal,ROSTER_BYTES);if(r>0)memcpy(s->sent[peer],s->before_seal,ROSTER_BYTES);
                }else{uint8_t p[35];p[0]='F';p[1]=(uint8_t)s->info.launch_roster;p[2]=(uint8_t)(s->info.launch_roster>>8);
                    memcpy(p+3,s->info.config.identity,32);r=ssa_net_send(s->net,peer,p,sizeof p);if(r>0)s->final_sent|=bit;}
            }else if(memcmp(s->sent[peer],roster,sizeof roster)){
                r=ssa_net_send(s->net,peer,roster,sizeof roster);if(r>0)memcpy(s->sent[peer],roster,sizeof roster);
            }else if(s->launch_pending && s->info.countdown && s->countdown_sent[peer]!=s->info.countdown){
                uint8_t p[2]={'T',(uint8_t)s->info.countdown};r=ssa_net_send(s->net,peer,p,sizeof p);
                if(r>0)s->countdown_sent[peer]=s->info.countdown;
            }else continue;
            if(r<0)return fail(s);
        }
        s->info.can_start=!s->launch_pending && s->info.connected>=s->info.min_players && s->info.ready==s->info.roster;
        if(s->info.sealing && !s->launch_pending && s->info.ready==((1u<<s->info.config.players)-1) && s->final_sent==s->transport)
            return begin_countdown(s);
        if(s->launch_pending && !s->info.countdown){s->info.state=SSA_COOP_LOBBY_STARTING;return 1;}
    }else if(s->configured && s->profile_sent!=1+s->content){
        uint8_t p[36+SSA_PLAYER_NAME_BYTES]={0};p[0]='P';p[1]=(uint8_t)s->content;p[2]=(uint8_t)s->color;
        if(s->content)memcpy(p+4,s->info.config.identity,32);
        memcpy(p+36,s->name,SSA_PLAYER_NAME_BYTES);
        int r=ssa_net_send(s->net,0,p,sizeof p);if(r<0)return fail(s);if(r)s->profile_sent=1+s->content;
    }
    return 0;
}
int ssa_coop_lobby_start(SsaCoopLobby *s){
    if(!s || !s->info.host || s->info.state!=SSA_COOP_LOBBY_WAITING || s->launch_pending)return -1;
    if(ssa_coop_lobby_poll(s,s->now)<0)return -1;
    if(!s->info.can_start || s->info.connected!=s->info.config.players)return 0;
    begin_countdown(s);return 1;
}
int ssa_coop_lobby_finalize(SsaCoopLobby *s,unsigned roster,const uint8_t identity[32]){
    if(!s || !identity || !s->info.host || s->info.state!=SSA_COOP_LOBBY_WAITING || s->info.sealing || s->launch_pending)return -1;
    unsigned any=0;for(unsigned i=0;i<32;++i)any|=identity[i];
    if(!any)return -1;
    if(!s->info.can_start || roster!=s->info.roster || roster!=s->info.ready ||
       count(roster)<s->info.min_players || count(roster)>=s->info.config.players)return 0;
    encode_roster(s->before_seal,&s->info);compact(s,roster,identity);return 1;
}
SsaNet *ssa_coop_lobby_take(SsaCoopLobby *s,unsigned *transport,unsigned slots[SSA_NET_PEERS]){
    if(!s || !transport || !slots || s->info.state!=SSA_COOP_LOBBY_STARTING)return NULL;
    SsaNet *net=s->net;s->net=NULL;*transport=s->transport;
    memcpy(slots,s->slots,sizeof s->slots);return net;
}
void ssa_coop_lobby_close(SsaCoopLobby *s){if(s){ssa_net_close(s->net);free(s);}}
