#include "ssa/player_colors.h"
#include "ssa/session_transition.h"
#include "ssa/arena_session.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
enum { PROFILE=SSA_PLAYER_NAME_BYTES+1, WINDOW=64,BATCH=5,COMMAND=12,HEADER=12,LOBBY_HEADER=13,LOBBY_BYTES=LOBBY_HEADER+SSA_MAX_PLAYERS*(PROFILE+1) };
typedef struct Frame {uint32_t tag;unsigned mask,committed;SsaArenaCommand command[SSA_MAX_PLAYERS];} Frame;
struct SsaArenaSession {
    unsigned lobby,local_color,roster_locked;uint8_t color[SSA_MAX_PLAYERS];
    uint64_t lobby_deadline;unsigned peer_player[SSA_NET_PEERS];
    uint8_t lobby_sent[SSA_NET_PEERS][LOBBY_BYTES];
    unsigned lobby_mask;uint8_t profile_sent[1+PROFILE];
    SsaNet *net;SsaArenaInfo info;unsigned host,ready,peers,configured,peer_ready,started;
    unsigned transport,content_sent,content_matched;uint64_t content_since;uint8_t content[SSA_MP_CONTENT_BYTES];
    char name[SSA_MAX_PLAYERS][SSA_PLAYER_NAME_BYTES],local_name[SSA_PLAYER_NAME_BYTES];
    uint32_t input_tick,commit_tick,ack[SSA_NET_PEERS];uint64_t sent,progress,now;
    Frame frames[WINDOW];
    struct {uint32_t tag,own,remote[SSA_NET_PEERS];unsigned present;} hashes[WINDOW];
};
static int valid_name(const char *name){unsigned i;for(i=0;i<SSA_PLAYER_NAME_BYTES;++i){
    unsigned c=(unsigned char)name[i];if(!c){for(++i;i<SSA_PLAYER_NAME_BYTES;++i)if(name[i])return 0;return 1;}if(c<32 || c>126)return 0;}return 0;}
static void copy_name(char *out,const char *name,unsigned id){size_t n=strlen(name);
    while(n && name[n-1]==' ')--n;
    while(n && *name==' '){++name;--n;}
    memset(out,0,SSA_PLAYER_NAME_BYTES);if(n)memcpy(out,name,n);else snprintf(out,SSA_PLAYER_NAME_BYTES,"Player %u",id+1);}
int ssa_arena_set_name(SsaArenaSession *s,const char *name){char normalized[SSA_PLAYER_NAME_BYTES]={0};size_t n;
    if(!s || !name || s->ready || s->info.state==SSA_ARENA_FAILED)return -1;
    n=strlen(name);if(n>=sizeof normalized)return -1;memcpy(normalized,name,n);
    if(!valid_name(normalized))return -1;
    memcpy(s->local_name,normalized,sizeof normalized);if(s->host)copy_name(s->name[0],normalized,0);return 1;}
const char *ssa_arena_name(const SsaArenaSession *s,unsigned player){return s && player<s->info.players?s->name[player]:"";}
int ssa_arena_set_color(SsaArenaSession *s,unsigned color){
    if(!s || color>=SSA_PLAYER_COLORS || s->ready || s->info.state==SSA_ARENA_FAILED)return -1;
    s->local_color=color;if(s->host)s->color[0]=(uint8_t)color;return 1;
}
unsigned ssa_arena_color(const SsaArenaSession *s,unsigned player){return s && player<s->info.players?s->color[player]:0;}
int ssa_arena_lobby_player(const SsaArenaSession *s,unsigned row,SsaArenaLobbyPlayer *out){
    unsigned mask,i;if(!s || !out || s->info.state!=SSA_ARENA_WAITING)return 0;
    mask=s->host?(s->peers<<1)|1:s->lobby_mask;
    for(i=0;i<SSA_MAX_PLAYERS;++i)if(mask&(1u<<i)){if(row){--row;continue;}
        memcpy(out->name,s->name[i],sizeof out->name);out->color=s->color[i];return 1;}
    return 0;
}
static void put(uint8_t *p,uint32_t v,unsigned n){unsigned i;for(i=0;i<n;++i)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t get(const uint8_t *p,unsigned n){unsigned i;uint32_t v=0;for(i=0;i<n;++i)v|=(uint32_t)p[i]<<(8*i);return v;}
static int16_t signed16(uint32_t v){return (int16_t)(v<32768?(int)v:(int)v-65536);}
static void encode(uint8_t *p,const SsaArenaCommand *c){
    /* Raw mouse movement can accumulate while submission is backpressured.
     * Pitch is bounded, unlike wrapping yaw: saturate rather than reject a
     * valid local sample or reverse its direction during the wire conversion.
     * Either limit traverses the entire native -14564..14564 pitch range. */
    int32_t pitch=c->input.pitch_delta;
    if(pitch>32767)pitch=32767;else if(pitch< -32768)pitch=-32768;
    memset(p,0,COMMAND);put(p,c->input.keys,2);put(p+2,(uint16_t)c->input.yaw_delta,2);
    put(p+4,(uint16_t)pitch,2);p[6]=(uint8_t)c->input.held;p[7]=(uint8_t)c->input.pressed;
    p[8]=(uint8_t)(c->input.enabled|(c->input.jump_down<<1)|(c->input.view_toggle<<2));p[9]=c->weapon;
    p[10]=(uint8_t)((c->input.keys>>16)&1);
    p[11]=(uint8_t)(c->variant|(c->input.reload_pressed<<1)|(c->free_aim<<2));
}
static int decode(SsaArenaCommand *c,const uint8_t *p){
    if((get(p,2)&~0x3ffu) || p[6]>1 || p[7]>1 || p[8]>7 || p[9]>10 || p[10]>1 || p[11]>7)return 0;
    memset(c,0,sizeof(*c));c->input.keys=get(p,2)|((uint32_t)p[10]<<16);c->input.yaw_delta=signed16(get(p+2,2));
    c->input.pitch_delta=signed16(get(p+4,2));c->input.held=p[6];c->input.pressed=p[7];
    c->input.enabled=p[8]&1;c->input.jump_down=(p[8]>>1)&1;c->input.view_toggle=(p[8]>>2)&1;c->weapon=p[9];
    c->variant=p[11]&1;c->input.reload_pressed=(p[11]>>1)&1;c->free_aim=(p[11]>>2)&1;return 1;
}
static Frame *frame(SsaArenaSession *s,uint32_t tick){Frame *f=&s->frames[tick%WINDOW];
    if(f->tag!=tick+1){memset(f,0,sizeof(*f));f->tag=tick+1;}return f;}
static int fail_reason(SsaArenaSession *s,unsigned reason){
    if(s->info.state!=SSA_ARENA_FAILED)s->info.failure=reason;
    s->info.state=SSA_ARENA_FAILED;return -1;
}
static int fail(SsaArenaSession *s){return fail_reason(s,SSA_ARENA_FAILURE_NETWORK);}
const char *ssa_arena_failure_message(const SsaArenaSession *s){
    switch(s?s->info.failure:SSA_ARENA_FAILURE_NONE){
    case SSA_ARENA_FAILURE_NETWORK:return "Network error.";
    case SSA_ARENA_FAILURE_PROTOCOL:return "Invalid multiplayer data.";
    case SSA_ARENA_FAILURE_TIMEOUT:return "Connection timed out.";
    case SSA_ARENA_FAILURE_LEFT:return "A player disconnected.";
    case SSA_ARENA_FAILURE_STALLED:return "Match stalled waiting for input.";
    case SSA_ARENA_FAILURE_DESYNC:return "Game out of sync. Use the same build.";
    case SSA_ARENA_FAILURE_CONTENT:return "Multiplayer mod mismatch or missing agreement. Use the same pack and build.";
    default:return "Could not continue the match.";
    }
}
static SsaArenaSession *make(SsaNet *net,uint64_t now){SsaArenaSession *s;if(!net)return NULL;
    s=calloc(1,sizeof(*s));if(!s){ssa_net_close(net);return NULL;}s->net=net;s->progress=s->now=s->content_since=now;s->info.rules=SSA_ARENA_RULES_DEFAULT;s->info.min_players=1;
    for(unsigned i=0;i<SSA_NET_PEERS;++i)s->peer_player[i]=i+1;
    return s;}
static SsaArenaSession *host_create(uint16_t port,uint32_t compatibility,unsigned players,unsigned map,unsigned limit,uint64_t now,unsigned custom){
    SsaArenaSession *s;if(players<1 || players>SSA_MAX_PLAYERS || (custom?map!=SSA_MP_CUSTOM_MAP_SLOT:map<12 || map>15) || !limit || limit>100)return NULL;
    s=make(ssa_net_host(port,compatibility,now),now);if(s){unsigned i;s->host=1;for(i=0;i<players;++i)copy_name(s->name[i],"",i);s->info.players=players;s->info.map=map;s->info.frag_limit=limit;s->info.connected=1;s->info.state=SSA_ARENA_LOADING;}return s;
}
SsaArenaSession *ssa_arena_host(uint16_t port,uint32_t compatibility,unsigned players,unsigned map,unsigned limit,uint64_t now){return host_create(port,compatibility,players,map,limit,now,0);}
SsaArenaSession *ssa_arena_host_lobby(uint16_t port,uint32_t compatibility,unsigned limit,unsigned map,unsigned frags,uint64_t now){
    SsaArenaSession *s=ssa_arena_host(port,compatibility,limit,map,frags,now);
    if(s){s->lobby=1;s->info.state=SSA_ARENA_WAITING;}return s;
}
int ssa_arena_min_players(SsaArenaSession *s,unsigned minimum){
    if(!s || !s->host || !s->lobby || !minimum || minimum>s->info.players)return -1;
    s->info.min_players=minimum;s->lobby_deadline=0;s->info.countdown=0;
    s->info.can_start=s->info.connected>=minimum;++s->info.lobby_revision;return 1;
}
int ssa_arena_set_rules(SsaArenaSession *s,unsigned rules){
    if(!s || !s->host || !s->lobby || (rules&~SSA_ARENA_RULES_ALL))return -1;
    s->info.rules=rules;++s->info.lobby_revision;return 1;
}
static void lock_roster(SsaArenaSession *s){unsigned i,id=1;
    for(i=0;i<SSA_NET_PEERS;++i)if(s->peers&(1u<<i))s->peer_player[i]=id++;
    s->info.players=s->info.connected;s->lobby=0;s->roster_locked=1;s->info.countdown=s->info.can_start=0;
    s->info.state=SSA_ARENA_LOADING;
}
int ssa_arena_start(SsaArenaSession *s){
    if(!s || !s->host || !s->lobby || s->info.state!=SSA_ARENA_WAITING)return -1;
    if(s->lobby_deadline || s->info.connected<s->info.min_players ||
       (s->info.content_required && s->content_matched!=s->transport))return 0;
    s->lobby_deadline=s->now+SSA_SESSION_COUNTDOWN_SECONDS*1000;s->info.countdown=SSA_SESSION_COUNTDOWN_SECONDS;s->info.can_start=0;
    ++s->info.lobby_revision;return 1;
}
SsaArenaSession *ssa_arena_join(const char *ip,uint16_t port,uint32_t compatibility,uint64_t now){return make(ssa_net_join(ip,port,compatibility,now),now);}
int ssa_multiplayer_content_encode(const SsaMultiplayerContent *c,void *data,size_t size){
    uint8_t bytes[SSA_MP_CONTENT_BYTES]={0};unsigned any=0,i;
    if(!c || !data || size!=sizeof bytes || c->version!=SSA_MP_CONTENT_VERSION)return -1;
    if(c->mode==SSA_MP_ORIGINAL_ARENA){if(c->player_limit || !(c->capabilities&7) || (c->capabilities&~15u) ||
        ((c->capabilities&SSA_MP_DECALS) && !(c->capabilities&SSA_MP_GRAPHICS)))return -1;}
    else if(c->mode==SSA_MP_CUSTOM_ARENA){if((c->capabilities!=SSA_MP_MAP && c->capabilities!=(SSA_MP_MAP|SSA_MP_ARENA_ITEMS)) || !c->player_limit || c->player_limit>SSA_MAX_PLAYERS)return -1;}
    else return -1;
    for(i=0;i<32;++i)any|=c->identity[i];if(!any)return -1;
    put(bytes,c->version,4);put(bytes+4,c->mode,4);put(bytes+8,c->capabilities,4);put(bytes+12,c->player_limit,4);memcpy(bytes+16,c->identity,32);
    memcpy(data,bytes,sizeof bytes);return 1;
}
int ssa_multiplayer_content_decode(SsaMultiplayerContent *out,const void *data,size_t size){
    const uint8_t *p=data;SsaMultiplayerContent c;uint8_t bytes[SSA_MP_CONTENT_BYTES];
    if(!out || !p || size!=sizeof bytes)return -1;
    memset(&c,0,sizeof c);c.version=get(p,4);c.mode=get(p+4,4);c.capabilities=get(p+8,4);c.player_limit=get(p+12,4);memcpy(c.identity,p+16,32);
    if(ssa_multiplayer_content_encode(&c,bytes,sizeof bytes)!=1)return -1;*out=c;return 1;
}
SsaArenaSession *ssa_arena_host_content(uint16_t port,uint32_t compatibility,unsigned players,unsigned map,unsigned limit,uint64_t now,const SsaMultiplayerContent *c,unsigned lobby){
    uint8_t bytes[SSA_MP_CONTENT_BYTES];SsaArenaSession *s;
    if(lobby>1 || ssa_multiplayer_content_encode(c,bytes,sizeof bytes)!=1 || (c->player_limit && players>c->player_limit))return NULL;
    s=host_create(port,compatibility^SSA_ARENA_CONTENT_DOMAIN,players,map,limit,now,c->mode==SSA_MP_CUSTOM_ARENA);
    if(s && lobby){s->lobby=1;s->info.state=SSA_ARENA_WAITING;}
    if(s){memcpy(s->content,bytes,sizeof bytes);s->info.content_required=1;s->info.content_verified=players==1;}return s;
}
SsaArenaSession *ssa_arena_join_content(const char *ip,uint16_t port,uint32_t compatibility,uint64_t now,const SsaMultiplayerContent *c){
    uint8_t bytes[SSA_MP_CONTENT_BYTES];SsaArenaSession *s;
    if(ssa_multiplayer_content_encode(c,bytes,sizeof bytes)!=1)return NULL;
    s=ssa_arena_join(ip,port,compatibility^SSA_ARENA_CONTENT_DOMAIN,now);
    if(s){memcpy(s->content,bytes,sizeof bytes);s->info.content_required=1;}return s;
}
static int content_send(SsaArenaSession *s){unsigned i;uint8_t bytes[1+SSA_MP_CONTENT_BYTES];bytes[0]='M';memcpy(bytes+1,s->content,sizeof s->content);
    for(i=0;i<SSA_NET_PEERS;++i)if((s->transport&(1u<<i)) && !(s->content_sent&(1u<<i))){int r=ssa_net_send(s->net,i,bytes,sizeof bytes);
        if(r<0)return fail(s);if(r)s->content_sent|=1u<<i;}return 0;
}
uint16_t ssa_arena_port(const SsaArenaSession *s){return s?ssa_net_port(s->net):0;}
SsaArenaInfo ssa_arena_info(const SsaArenaSession *s){SsaArenaInfo bad={0};bad.state=SSA_ARENA_FAILED;return s?s->info:bad;}
int ssa_arena_ready(SsaArenaSession *s){if(!s || s->info.state!=SSA_ARENA_LOADING)return -1;s->ready=1;return 1;}
int ssa_arena_can_submit(const SsaArenaSession *s){return s && s->info.state==SSA_ARENA_RUNNING && s->input_tick-s->info.tick<4 && s->input_tick<UINT32_MAX-WINDOW;}
int ssa_arena_submit(SsaArenaSession *s,const SsaArenaCommand *c){uint8_t wire[COMMAND];SsaArenaCommand normalized;Frame *f;
    if(!s || !c || s->info.state==SSA_ARENA_FAILED)return -1;
    if(!ssa_arena_can_submit(s))return 0;
    if(c->variant>1 || c->free_aim>1 || c->input.reload_pressed>1)return -1;
    if((c->input.keys&~UINT32_C(0x103ff)) || c->input.held>1 || c->input.pressed>1 || c->input.enabled>1 || c->input.jump_down>1 || c->input.view_toggle>1 || c->weapon>10)return -1;
    encode(wire,c);if(!decode(&normalized,wire))return -1;
    f=frame(s,s->input_tick++);f->command[s->info.local]=normalized;f->mask|=1u<<s->info.local;return 1;
}
int ssa_arena_next(SsaArenaSession *s,SsaArenaCommand out[SSA_MAX_PLAYERS]){Frame *f;
    if(!s || !out || s->info.state==SSA_ARENA_FAILED)return -1;
    if(s->info.state!=SSA_ARENA_RUNNING)return 0;
    f=&s->frames[s->info.tick%WINDOW];if(f->tag!=s->info.tick+1 || !f->committed)return 0;
    memcpy(out,f->command,s->info.players*sizeof(*out));++s->info.tick;s->progress=s->now;return 1;
}
static int check_hash(SsaArenaSession *s,uint32_t tick,uint32_t hash,unsigned peer){
    unsigned i,index=tick%WINDOW;
    if(tick+WINDOW<=s->info.tick || tick>=s->info.tick+WINDOW)return 0;
    if(s->hashes[index].tag!=tick){memset(&s->hashes[index],0,sizeof s->hashes[index]);s->hashes[index].tag=tick;}
    if(peer==SSA_NET_PEERS)s->hashes[index].own=hash;else s->hashes[index].remote[peer]=hash;
    s->hashes[index].present|=1u<<peer;
    if(s->hashes[index].present&(1u<<SSA_NET_PEERS))for(i=0;i<SSA_NET_PEERS;++i)if((s->hashes[index].present&(1u<<i)) && s->hashes[index].remote[i]!=s->hashes[index].own)return fail_reason(s,SSA_ARENA_FAILURE_DESYNC);
    return 0;
}
int ssa_arena_verify(SsaArenaSession *s,uint32_t checksum){if(!s || !s->info.tick || s->info.state!=SSA_ARENA_RUNNING)return -1;return check_hash(s,s->info.tick,checksum,SSA_NET_PEERS);}
static unsigned player_limit(const SsaArenaSession *s){return s->info.content_required && get(s->content+4,4)==SSA_MP_CUSTOM_ARENA?get(s->content+12,4):SSA_MAX_PLAYERS;}
static int map_valid(const SsaArenaSession *s,unsigned map){return s->info.content_required && get(s->content+4,4)==SSA_MP_CUSTOM_ARENA?map==SSA_MP_CUSTOM_MAP_SLOT:map>=12 && map<=15;}
static int control(SsaArenaSession *s,const SsaNetEvent *e){const uint8_t *p=e->data;unsigned bit=1u<<e->peer;
    if(s->info.content_required){
        if(e->size==1+SSA_MP_CONTENT_BYTES && p[0]=='M' && (s->transport&bit) && !(s->content_matched&bit)){
            SsaMultiplayerContent c;
            if(ssa_multiplayer_content_decode(&c,p+1,e->size-1)!=1 || memcmp(s->content,p+1,sizeof s->content))
                return fail_reason(s,SSA_ARENA_FAILURE_CONTENT);
            s->content_matched|=bit;return 0;
        }
        if(!(s->content_matched&bit) || (e->size && p[0]=='M'))return fail_reason(s,SSA_ARENA_FAILURE_CONTENT);
    }
    if(s->host){if(e->size==1+PROFILE && p[0]=='P' && (s->peers&bit)){
        unsigned id=s->roster_locked?s->peer_player[e->peer]:e->peer+1;
        if(!valid_name((const char *)p+1) || p[1+SSA_PLAYER_NAME_BYTES]>=SSA_PLAYER_COLORS)return -1;
        copy_name(s->name[id],(const char *)p+1,id);s->color[id]=p[1+SSA_PLAYER_NAME_BYTES];return 0;
    }if(e->size==1+PROFILE && p[0]=='R' && (s->configured&bit)){
        if(!valid_name((const char *)p+1) || p[1+SSA_PLAYER_NAME_BYTES]>=SSA_PLAYER_COLORS)return -1;
        s->color[s->peer_player[e->peer]]=p[1+SSA_PLAYER_NAME_BYTES];
        copy_name(s->name[s->peer_player[e->peer]],(const char *)p+1,s->peer_player[e->peer]);s->peer_ready|=bit;return 0;}}
    else if(e->size>=LOBBY_HEADER && p[0]=='L' && s->info.state==SSA_ARENA_WAITING){
        unsigned j,mask=0;
        if(!p[1] || p[1]>player_limit(s) || !p[2] || p[2]>p[1] || !map_valid(s,p[3]) ||
           !p[4] || p[4]>100 || p[5]>10 || p[6]>1 || (p[5] && p[6]) || p[11]>SSA_ARENA_RULES_ALL || !p[12] || p[12]>p[1] || e->size!=LOBBY_HEADER+(size_t)p[2]*(PROFILE+1))return -1;
        for(j=0;j<p[2];++j){const uint8_t *row=p+LOBBY_HEADER+j*(PROFILE+1);unsigned id=row[0];
            if(id>=p[1] || (mask&(1u<<id)) || !valid_name((const char *)row+1) || row[1+SSA_PLAYER_NAME_BYTES]>=SSA_PLAYER_COLORS)return -1;
            mask|=1u<<id;copy_name(s->name[id],(const char *)row+1,id);s->color[id]=row[1+SSA_PLAYER_NAME_BYTES];}
        if(!(mask&1))return -1;
        s->lobby_mask=mask;
        s->info.players=p[1];s->info.connected=p[2];s->info.map=p[3];s->info.frag_limit=p[4];
        s->info.countdown=p[5];s->info.can_start=p[6];s->info.lobby_revision=get(p+7,4);s->info.rules=p[11];s->info.min_players=p[12];return 0;
    }else if(e->size==6 && p[0]=='C' && s->info.state==SSA_ARENA_WAITING){
        if(p[5]>SSA_ARENA_RULES_ALL)return -1;
        s->info.rules=p[5];
        if(p[1]<1 || p[1]>player_limit(s) || !p[2] || p[2]>=p[1] || !map_valid(s,p[3]) || !p[4] || p[4]>100)return -1;
        s->info.players=p[1];s->info.local=p[2];s->info.map=p[3];s->info.frag_limit=p[4];s->info.connected=p[1];s->info.state=SSA_ARENA_LOADING;return 0;
    }else if(e->size==1+s->info.players*PROFILE && p[0]=='S' && s->ready){unsigned i;
        for(i=0;i<s->info.players;++i){const char *name=(const char *)p+1+i*PROFILE;unsigned color=p[1+i*PROFILE+SSA_PLAYER_NAME_BYTES];if(!valid_name(name) || color>=SSA_PLAYER_COLORS)return -1;copy_name(s->name[i],name,i);s->color[i]=(uint8_t)color;}s->info.state=SSA_ARENA_RUNNING;s->progress=s->now;return 0;}
    return -1;
}
static int data(SsaArenaSession *s,const SsaNetEvent *e){
    const uint8_t *p=e->data;uint32_t start,ack;unsigned n,i,j,count;SsaArenaCommand decoded[BATCH][SSA_MAX_PLAYERS];
    if(s->info.state!=SSA_ARENA_RUNNING || e->size<HEADER)return 0;
    if(e->size==HEADER && p[0]=='H'){
        uint32_t tick=get(p+4,4);if(p[1] || p[2] || p[3] || !tick || tick>UINT32_MAX-WINDOW)return -1;
        return check_hash(s,tick,get(p+8,4),e->peer);
    }
    count=s->host?1:s->info.players;n=p[1];start=get(p+4,4);ack=get(p+8,4);
    if(p[0]!=(s->host?'I':'F') || !n || n>BATCH || p[2] || p[3] ||
       e->size!=HEADER+n*count*COMMAND || start>UINT32_MAX-BATCH)return -1;
    if(s->host){if(!(s->peers&(1u<<e->peer)) || s->peer_player[e->peer]>=s->info.players || ack>s->commit_tick)return -1;
        if(ack>s->ack[e->peer])s->ack[e->peer]=ack;
        if(start+n<=s->commit_tick || start>=s->commit_tick+WINDOW)return 0;
    }else if(start+n<=s->info.tick || start>=s->info.tick+WINDOW)return 0;
    for(i=0;i<n;++i)for(j=0;j<count;++j)if(!decode(&decoded[i][j],p+HEADER+(i*count+j)*COMMAND))return -1;
    for(i=0;i<n;++i){uint32_t tick=start+i;Frame *f;
        if(tick<(s->host?s->commit_tick:s->info.tick) || tick>=(s->host?s->commit_tick:s->info.tick)+WINDOW)continue;
        f=frame(s,tick);
        if(s->host){unsigned id=s->peer_player[e->peer];if(!(f->mask&(1u<<id))){f->command[id]=decoded[i][0];f->mask|=1u<<id;}}
        else {memcpy(f->command,decoded[i],count*sizeof(SsaArenaCommand));f->mask=(1u<<count)-1;f->committed=1;}
    }return 0;
}
int ssa_arena_poll(SsaArenaSession *s,uint64_t now){
    if(s && s->host)for(unsigned i=0;i<SSA_NET_PEERS;++i)ssa_net_player(s->net,i,s->peer_player[i]);
    SsaNetEvent e;unsigned i,all,budget=128;int r;
    if(!s || s->info.state==SSA_ARENA_FAILED || now<s->now)return -1;
    s->now=now;r=0;
    while(budget-- && (r=ssa_net_poll(s->net,now,&e))>0){
        if(e.type==SSA_NET_DISCONNECTED){if(s->host && !(s->peers&(1u<<e.peer)))continue;
            if(s->host && s->lobby){s->peers&=~(1u<<e.peer);s->transport&=~(1u<<e.peer);s->content_sent&=~(1u<<e.peer);s->content_matched&=~(1u<<e.peer);--s->info.connected;s->lobby_deadline=0;
                s->info.countdown=s->info.can_start=0;++s->info.lobby_revision;
                memset(s->lobby_sent[e.peer],0,sizeof s->lobby_sent[e.peer]);continue;}
            return fail_reason(s,e.disconnect_reason==SSA_NET_TIMED_OUT?SSA_ARENA_FAILURE_TIMEOUT:SSA_ARENA_FAILURE_LEFT);}
        if(e.type==SSA_NET_CONNECTED){if(s->host){
            /* Incomplete handshakes reserve transport slots, not lobby seats.
             * A later accepted guest may therefore have a slot above capacity.
             * Immediate CLI sessions retain their fixed player-slot mapping. */
            if(s->lobby?s->info.connected>=s->info.players:
               (e.peer+1>=s->info.players || s->info.state==SSA_ARENA_RUNNING || s->roster_locked)){
                (void)ssa_net_disconnect(s->net,e.peer);continue;}
            if(!(s->peers&(1u<<e.peer))){s->peers|=1u<<e.peer;copy_name(s->name[e.peer+1],"",e.peer+1);s->color[e.peer+1]=3;++s->info.connected;++s->info.lobby_revision;}}
            if(s->info.content_required){
                /* An idle lobby may be older than the agreement timeout.
                 * Start the budget when a new pending group arrives; another
                 * arrival cannot extend an already pending agreement. */
                if(s->content_matched==s->transport)s->content_since=now;
                s->transport|=1u<<e.peer;s->info.content_verified=0;if(content_send(s)<0)return -1;}continue;}
        if(e.type==SSA_NET_MESSAGE_RECEIVED && control(s,&e)<0)return fail_reason(s,SSA_ARENA_FAILURE_PROTOCOL);
        if(e.type==SSA_NET_DATAGRAM_RECEIVED && data(s,&e)<0)return fail_reason(s,SSA_ARENA_FAILURE_PROTOCOL);
    }
    if(r<0)return fail(s);
    if(s->info.content_required){unsigned all=s->host?((s->lobby || s->roster_locked)?s->peers:(1u<<(s->info.players-1))-1):1;
        if(content_send(s)<0)return -1;
        s->info.content_verified=s->content_matched==all;
        if(!s->info.content_verified){s->info.can_start=0;
            if(now-s->content_since>30000)return fail_reason(s,SSA_ARENA_FAILURE_CONTENT);
            return 0;}
    }
    if(!s->host && s->info.state==SSA_ARENA_WAITING){uint8_t profile[1+PROFILE];profile[0]='P';
        memcpy(profile+1,s->local_name,SSA_PLAYER_NAME_BYTES);profile[1+SSA_PLAYER_NAME_BYTES]=(uint8_t)s->local_color;
        if(memcmp(profile,s->profile_sent,sizeof profile)){r=ssa_net_send(s->net,0,profile,sizeof profile);
            if(r<0)return fail(s);
            if(r)memcpy(s->profile_sent,profile,sizeof profile);}}
    if(s->lobby){
        /* Filling the lobby starts the same countdown as the host's button.
         * Do not restart an already-running manual/automatic countdown. */
        if(!s->lobby_deadline && s->info.connected==s->info.players)(void)ssa_arena_start(s);
        if(s->info.connected<s->info.min_players)s->lobby_deadline=0;
        if(s->lobby_deadline && now>=s->lobby_deadline)lock_roster(s);
        else {unsigned row=0;size_t size=LOBBY_HEADER+s->info.connected*(PROFILE+1);
            uint8_t status[LOBBY_BYTES]={'L',(uint8_t)s->info.players,(uint8_t)s->info.connected,(uint8_t)s->info.map,(uint8_t)s->info.frag_limit};
            s->info.countdown=s->lobby_deadline?ssa_session_countdown(s->lobby_deadline,now):0;
            s->info.can_start=!s->lobby_deadline && s->info.connected>=s->info.min_players;
            status[5]=(uint8_t)s->info.countdown;status[6]=(uint8_t)s->info.can_start;put(status+7,s->info.lobby_revision,4);
            status[11]=(uint8_t)s->info.rules;status[12]=(uint8_t)s->info.min_players;
            for(i=0;i<SSA_MAX_PLAYERS;++i)if(i==0 || (s->peers&(1u<<(i-1)))){
                /* Snapshot IDs are dense display rows, never transport slots.
                 * The final player mapping is assigned by lock_roster. */
                uint8_t *entry=status+LOBBY_HEADER+row*(PROFILE+1);entry[0]=(uint8_t)row++;
                memcpy(entry+1,s->name[i],SSA_PLAYER_NAME_BYTES);entry[1+SSA_PLAYER_NAME_BYTES]=s->color[i];}
            for(i=0;i<SSA_NET_PEERS;++i)if((s->peers&(1u<<i)) && memcmp(status,s->lobby_sent[i],sizeof status)){
                r=ssa_net_send(s->net,i,status,size);if(r<0)return fail(s);
                if(r)memcpy(s->lobby_sent[i],status,sizeof status);
            }
            return 0;
        }
    }
    all=s->roster_locked?s->peers:(s->info.players?(1u<<(s->info.players-1))-1:0);
    if(s->host){for(i=0;i<SSA_NET_PEERS;++i)if((s->peers&(1u<<i)) && !(s->configured&(1u<<i))){
        uint8_t config[6]={'C',(uint8_t)s->info.players,(uint8_t)s->peer_player[i],(uint8_t)s->info.map,(uint8_t)s->info.frag_limit,(uint8_t)s->info.rules};
        r=ssa_net_send(s->net,i,config,sizeof config);if(r<0)return fail(s);if(r)s->configured|=1u<<i;
    }
        if(s->ready && s->peer_ready==all){for(i=0;i<SSA_NET_PEERS;++i)if((s->peers&(1u<<i)) && !(s->started&(1u<<i))){
            uint8_t roster[1+SSA_MAX_PLAYERS*PROFILE];unsigned j;roster[0]='S';
            for(j=0;j<s->info.players;++j){memcpy(roster+1+j*PROFILE,s->name[j],SSA_PLAYER_NAME_BYTES);roster[1+j*PROFILE+SSA_PLAYER_NAME_BYTES]=s->color[j];}
            r=ssa_net_send(s->net,i,roster,1+s->info.players*PROFILE);if(r<0)return fail(s);if(r)s->started|=1u<<i;}
            if(s->started==all && s->info.state!=SSA_ARENA_RUNNING){s->info.state=SSA_ARENA_RUNNING;s->progress=now;}}
    }else if(s->ready && !s->started){uint8_t ready[1+PROFILE];ready[0]='R';memcpy(ready+1,s->local_name,SSA_PLAYER_NAME_BYTES);ready[1+SSA_PLAYER_NAME_BYTES]=(uint8_t)s->local_color;r=ssa_net_send(s->net,0,ready,sizeof ready);if(r<0)return fail(s);if(r)s->started=1;}
    if(s->info.state!=SSA_ARENA_RUNNING)return 0;
    if(now-s->progress>15000)return fail_reason(s,SSA_ARENA_FAILURE_STALLED);
    if(s->host){uint32_t minimum=s->info.tick;
        for(i=0;i<SSA_NET_PEERS;++i)if((s->peers&(1u<<i)) && s->ack[i]<minimum)minimum=s->ack[i];
        while(s->commit_tick-minimum<WINDOW-BATCH){Frame *f=&s->frames[s->commit_tick%WINDOW];
            if(f->tag!=s->commit_tick+1 || f->mask!=(1u<<s->info.players)-1)break;
            f->committed=1;++s->commit_tick;}
    }
    if(now-s->sent<15)return 0;
    s->sent=now;
    if(s->info.tick && s->hashes[s->info.tick%WINDOW].tag==s->info.tick && (s->hashes[s->info.tick%WINDOW].present&(1u<<SSA_NET_PEERS))){
        uint8_t packet[HEADER]={0};packet[0]='H';put(packet+4,s->info.tick,4);put(packet+8,s->hashes[s->info.tick%WINDOW].own,4);
        for(i=0;i<(s->host?SSA_NET_PEERS:1);++i)if((!s->host || (s->peers&(1u<<i))) && ssa_net_send_datagram(s->net,i,packet,sizeof packet)<0)return fail(s);
    }
    for(i=0;i<(s->host?SSA_NET_PEERS:1);++i){uint8_t packet[SSA_NET_MESSAGE];unsigned n,j,k,count=s->host?s->info.players:1;
        uint32_t start=s->host?s->ack[i]:s->info.tick,end=s->host?s->commit_tick:s->input_tick;
        if((s->host && !(s->peers&(1u<<i))) || start>=end)continue;
        n=(unsigned)(end-start);if(n>BATCH)n=BATCH;
        memset(packet,0,HEADER);packet[0]=(uint8_t)(s->host?'F':'I');packet[1]=(uint8_t)n;put(packet+4,start,4);put(packet+8,s->info.tick,4);
        for(j=0;j<n;++j){Frame *f=&s->frames[(start+j)%WINDOW];if(f->tag!=start+j+1)return fail(s);
            for(k=0;k<count;++k)encode(packet+HEADER+(j*count+k)*COMMAND,&f->command[s->host?k:s->info.local]);}
        if(ssa_net_send_datagram(s->net,i,packet,HEADER+n*count*COMMAND)<0)return fail(s);
    }return 0;
}
void ssa_arena_close(SsaArenaSession *s){if(s){ssa_net_close(s->net);free(s);}}

int ssa_arena_ping(const SsaArenaSession *s,unsigned player,unsigned *ms){return s && player<s->info.players?ssa_net_ping(s->net,player,ms):0;}
