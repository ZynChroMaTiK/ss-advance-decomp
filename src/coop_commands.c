#include "ssa/coop_commands.h"
#include "coop_commands_internal.h"
#include <stdlib.h>
#include <string.h>

struct SsaCoopCommands {
    SsaCoopCommandInfo info;
    SsaCoopMoveCommand commands[SSA_MAX_PLAYERS];
    unsigned received,sent,bundle,taken,exhausted;
};
static unsigned full(const SsaCoopCommands *s){return (1u<<s->info.players)-1;}
static int terminal(const SsaCoopCommands *s){return !s || s->info.failure || s->exhausted;}
static int valid(const SsaCoopMoveCommand *c){
    return c && !(c->keys&~UINT32_C(0x103f0)) && c->yaw_delta>=-32768 && c->yaw_delta<=32767 &&
        c->jump_down<=1 && c->controls_enabled<=1 && c->weapon<=10 && c->fire_held<=1 && c->fire_pressed<=1 &&
        c->pitch_delta>=-32768 && c->pitch_delta<=32767 && c->free_aim<=1 && c->reload_pressed<=1 && c->variant<=1 &&
        (!c->pitch_delta || c->free_aim) && (!c->variant || c->weapon==2);
}
static void put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(n>>(8*i));}
static uint32_t get32(const uint8_t *p){uint32_t n=0;for(unsigned i=0;i<4;++i)n|=(uint32_t)p[i]<<(8*i);return n;}
unsigned ssa_coop_commands_row_size(const void *data,size_t size){
    if(!data || size<20)return 0;
    return !memcmp(data,"SSACMD01",8)?8:!memcmp(data,"SSACMD02",8)?12:0;
}
static void row(uint8_t *p,const SsaCoopMoveCommand *c,unsigned stride){
    put32(p,c->keys);uint16_t yaw=(uint16_t)c->yaw_delta;p[4]=(uint8_t)yaw;p[5]=(uint8_t)(yaw>>8);
    p[6]=(uint8_t)(c->jump_down|(c->controls_enabled<<1)|(c->fire_held<<2)|(c->fire_pressed<<3));p[7]=(uint8_t)c->weapon;
    if(stride==12){uint16_t pitch=(uint16_t)c->pitch_delta;p[8]=(uint8_t)pitch;p[9]=(uint8_t)(pitch>>8);
        p[10]=(uint8_t)(c->free_aim|(c->reload_pressed<<1)|(c->variant<<2));p[11]=0;}
}
static int decode(SsaCoopMoveCommand *c,const uint8_t *p,unsigned stride){
    unsigned yaw=(unsigned)p[4]|((unsigned)p[5]<<8);
    memset(c,0,sizeof *c);c->keys=get32(p);c->yaw_delta=yaw<=32767?(int32_t)yaw:(int32_t)yaw-65536;
    c->jump_down=p[6]&1;c->controls_enabled=(p[6]>>1)&1;c->fire_held=(p[6]>>2)&1;c->fire_pressed=(p[6]>>3)&1;c->weapon=p[7];
    if(stride==12){unsigned pitch=p[8]|(unsigned)p[9]<<8;c->pitch_delta=pitch<=32767?(int32_t)pitch:(int32_t)pitch-65536;
        c->free_aim=p[10]&1;c->reload_pressed=(p[10]>>1)&1;c->variant=(p[10]>>2)&1;
        if((p[10]&~7u) || p[11])return 0;}
    return !(p[6]&0xf0) && valid(c);
}
static unsigned state(const SsaCoopCommands *s){
    if(!s || s->info.failure)return SSA_COOP_COMMAND_FAILED;
    if(s->exhausted)return SSA_COOP_COMMAND_EXHAUSTED;
    if(s->taken)return SSA_COOP_COMMAND_TAKEN;
    if(s->info.local?s->bundle:s->received==full(s) && s->sent==(full(s)&~1u))return SSA_COOP_COMMAND_READY;
    return SSA_COOP_COMMAND_WAITING;
}
SsaCoopCommands *ssa_coop_commands_open(unsigned players,unsigned local,uint32_t generation,uint32_t tick){
    if(players<1 || players>SSA_MAX_PLAYERS || local>=players || !generation || tick==UINT32_MAX)return NULL;
    SsaCoopCommands *s=calloc(1,sizeof *s);if(!s)return NULL;
    s->info.players=players;s->info.local=local;s->info.generation=generation;s->info.tick=tick;return s;
}
void ssa_coop_commands_close(SsaCoopCommands *s){free(s);}
SsaCoopCommandInfo ssa_coop_commands_info(const SsaCoopCommands *s){
    SsaCoopCommandInfo i={0};if(s)i=s->info;i.state=state(s);return i;
}
int ssa_coop_commands_submit(SsaCoopCommands *s,const SsaCoopMoveCommand *c){
    if(terminal(s) || !valid(c))return -1;
    unsigned bit=1u<<s->info.local;if(s->received&bit)return 0;
    s->commands[s->info.local]=*c;s->received|=bit;return 1;
}
static int pending(const SsaCoopCommands *s,unsigned peer){
    if(terminal(s) || peer>=s->info.players || peer==s->info.local || (s->info.local && peer))return -1;
    if(s->taken || (s->sent&(1u<<peer)))return 0;
    return s->info.local?(s->received&(1u<<s->info.local))!=0:s->received==full(s);
}
int ssa_coop_commands_outgoing(const SsaCoopCommands *s,unsigned peer,void *out,size_t capacity,size_t *size){
    if(!out || !size)return -1;
    int available=pending(s,peer);if(available!=1)return available;
    unsigned rows=s->info.local?1:s->info.players,stride=8;
    for(unsigned i=0;i<rows;++i){const SsaCoopMoveCommand *c=&s->commands[s->info.local?s->info.local:i];
        if(c->pitch_delta || c->free_aim || c->reload_pressed || c->variant)stride=12;}
    size_t bytes=SSA_COOP_COMMAND_HEADER+rows*stride;
    if(capacity<bytes)return -1;
    uint8_t packet[SSA_COOP_COMMAND_MESSAGE]={0};memcpy(packet,stride==8?"SSACMD01":"SSACMD02",8);
    put32(packet+8,s->info.generation);put32(packet+12,s->info.tick);
    packet[16]=(uint8_t)(s->info.local?1:2);packet[17]=(uint8_t)s->info.players;packet[18]=(uint8_t)s->info.local;
    for(unsigned i=0;i<rows;++i)row(packet+20+i*stride,&s->commands[s->info.local?s->info.local:i],stride);
    memcpy(out,packet,bytes);*size=bytes;return 1;
}
int ssa_coop_commands_sent(SsaCoopCommands *s,unsigned peer){
    if(pending(s,peer)!=1)return -1;
    s->sent|=1u<<peer;return 1;
}
static int protocol(SsaCoopCommands *s){if(s && !s->info.failure)s->info.failure=SSA_COOP_COMMAND_PROTOCOL;return -1;}
int ssa_coop_commands_receive(SsaCoopCommands *s,unsigned source,const void *data,size_t size){
    if(terminal(s))return -1;
    const uint8_t *p=data;unsigned rows=s->info.local?s->info.players:1;
    unsigned stride=ssa_coop_commands_row_size(data,size);
    if(!data || source>=s->info.players || source==s->info.local || (s->info.local && source) || s->taken ||
       !stride || size!=SSA_COOP_COMMAND_HEADER+rows*stride ||
       get32(p+8)!=s->info.generation || get32(p+12)!=s->info.tick || p[16]!=(s->info.local?2:1) ||
       p[17]!=s->info.players || p[18]!=source || p[19])return protocol(s);
    if(s->info.local?(!s->sent || s->bundle):(s->received&(1u<<source))!=0)return protocol(s);
    SsaCoopMoveCommand decoded[SSA_MAX_PLAYERS];
    for(unsigned i=0;i<rows;++i)if(!decode(&decoded[i],p+20+i*stride,stride))return protocol(s);
    if(s->info.local){uint8_t own[12];row(own,&s->commands[s->info.local],stride);
        if((stride==8 && (s->commands[s->info.local].free_aim || s->commands[s->info.local].reload_pressed || s->commands[s->info.local].variant)) ||
           memcmp(own,p+20+s->info.local*stride,stride))return protocol(s);
        memcpy(s->commands,decoded,rows*sizeof *decoded);s->bundle=1;s->received=full(s);
    }else{s->commands[source]=decoded[0];s->received|=1u<<source;}
    return 1;
}
int ssa_coop_commands_take(SsaCoopCommands *s,SsaCoopMoveCommand *out,unsigned count){
    if(terminal(s) || !out || count!=s->info.players)return -1;
    if(state(s)!=SSA_COOP_COMMAND_READY)return 0;
    memcpy(out,s->commands,count*sizeof *out);s->taken=1;return 1;
}
int ssa_coop_commands_commit(SsaCoopCommands *s,uint32_t generation,uint32_t tick){
    if(terminal(s) || !s->taken || generation!=s->info.generation || tick!=s->info.tick)return -1;
    ++s->info.tick;s->exhausted=s->info.tick==UINT32_MAX;
    s->received=s->sent=s->bundle=s->taken=0;memset(s->commands,0,sizeof s->commands);return 1;
}
void ssa_coop_commands_fail(SsaCoopCommands *s){if(s && !s->info.failure)s->info.failure=SSA_COOP_COMMAND_LOCAL;}
int ssa_coop_commands_input_valid(unsigned players,uint32_t generation,uint32_t tick,unsigned source,const void *data,size_t size){
    if(players<1 || players>SSA_MAX_PLAYERS || !generation || tick==UINT32_MAX)return 0;
    SsaCoopCommands probe={0};probe.info.players=players;probe.info.generation=generation;probe.info.tick=tick;
    return ssa_coop_commands_receive(&probe,source,data,size)==1;
}
