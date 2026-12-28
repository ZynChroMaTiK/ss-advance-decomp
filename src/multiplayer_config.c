#include "ssa/multiplayer_config.h"
#include "ssa/player_colors.h"
#include <string.h>
#include <stdlib.h>
void ssa_multiplayer_defaults(SsaMultiplayerConfig *c){
    memset(c,0,sizeof(*c));memcpy(c->name,"Sam",4);memcpy(c->address,"127.0.0.1",10);memcpy(c->port,"25600",6);
    c->color=3;c->players=4;c->kills=20;c->min_players=2;c->rules=SSA_ARENA_RULES_DEFAULT;
}
int ssa_multiplayer_valid(const SsaMultiplayerConfig *c){
    unsigned i,parts=0,value=0,digits=0;
    if(!c || !memchr(c->name,0,sizeof c->name) || !memchr(c->address,0,sizeof c->address) ||
       !memchr(c->port,0,sizeof c->port) || c->color>=SSA_PLAYER_COLORS || c->map>=4 || !c->players || c->players>16 || !c->kills || c->kills>100 || !c->min_players || c->min_players>c->players)return 0;
    if(c->rules&~SSA_ARENA_RULES_ALL)return 0;
    for(i=0;c->name[i];++i)if((unsigned char)c->name[i]<32 || (unsigned char)c->name[i]>126)return 0;
    for(i=0;c->port[i];++i)if(c->port[i]<'0' || c->port[i]>'9')return 0;
    if(!atoi(c->port) || atoi(c->port)>65535)return 0;
    for(i=0;;++i){unsigned ch=(unsigned char)c->address[i];
        if(ch>='0' && ch<='9'){value=value*10+ch-'0';if(++digits>3 || value>255)return 0;}
        else if(ch=='.' || !ch){if(!digits)return 0;++parts;value=digits=0;if(!ch)break;}
        else return 0;
    }
    return parts==4;
}
int ssa_multiplayer_host_valid(const SsaMultiplayerConfig *c){
    SsaMultiplayerConfig host;
    if(!c)return 0;
    host=*c;memset(host.address,0,sizeof host.address);strcpy(host.address,"127.0.0.1");
    return ssa_multiplayer_valid(&host);
}
static uint32_t hash(const uint8_t *p){uint32_t h=2166136261u;unsigned i;for(i=0;i<60;++i)h=(h^p[i])*16777619u;return h;}
int ssa_multiplayer_encode(const SsaMultiplayerConfig *c,uint8_t *p,size_t n){unsigned i;uint32_t h;
    if(!p || n!=64 || !ssa_multiplayer_valid(c))return -1;
    memset(p,0,64);memcpy(p,"SSMP",4);p[4]=(uint8_t)(c->color==SSA_PLAYER_SHIRTLESS?5:4);p[5]=(uint8_t)c->color;p[6]=(uint8_t)c->map;p[7]=(uint8_t)c->players;p[8]=(uint8_t)c->kills;p[58]=(uint8_t)c->min_players;p[57]=(uint8_t)c->rules;
    memcpy(p+9,c->name,strlen(c->name));memcpy(p+34,c->address,strlen(c->address));memcpy(p+50,c->port,strlen(c->port));
    h=hash(p);for(i=0;i<4;++i)p[60+i]=(uint8_t)(h>>(8*i));return 1;
}
int ssa_multiplayer_decode(SsaMultiplayerConfig *c,const uint8_t *p,size_t n){SsaMultiplayerConfig next;uint32_t h=0;unsigned i;
    if(!c || !p || n!=64 || memcmp(p,"SSMP",4) || p[4]<1 || p[4]>5)return -1;
    for(i=0;i<4;++i)h|=(uint32_t)p[60+i]<<(8*i);
    if(h!=hash(p) || (p[4]<5 && p[5]>=16))return -1;
    memset(&next,0,sizeof next);next.color=p[5];next.map=p[6];next.players=p[7];next.kills=p[8];
    next.min_players=p[4]<4?(next.players<2?next.players:2):p[58];
    next.rules=p[4]<3?SSA_ARENA_RULES_DEFAULT:p[57];
    memcpy(next.name,p+9,25);memcpy(next.address,p+34,16);memcpy(next.port,p+50,6);
    if(!ssa_multiplayer_valid(&next))return -1;
    *c=next;return 1;
}

int ssa_multiplayer_equal(const SsaMultiplayerConfig *a,const SsaMultiplayerConfig *b){
    return a && b && a->color==b->color && a->map==b->map && a->players==b->players && a->kills==b->kills && a->min_players==b->min_players && a->rules==b->rules &&
        !strcmp(a->name,b->name) && !strcmp(a->address,b->address) && !strcmp(a->port,b->port);
}
