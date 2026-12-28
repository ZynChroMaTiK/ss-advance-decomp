#include "ssa/coop_relay.h"
#include "coop_agreement_internal.h"
#include "coop_commands_internal.h"
#include <stdlib.h>
#include <string.h>
struct SsaCoopRelay {
    SsaCoopAgreement *agreement;SsaCoopCommands *commands;SsaCoopRelayInfo info;
    uint64_t now,round_started;unsigned running,sent,future;
    uint8_t pending[SSA_MAX_PLAYERS][32],pending_size[SSA_MAX_PLAYERS];
};
static uint32_t read32(const uint8_t *p){uint32_t n=0;for(unsigned i=0;i<4;++i)n|=(uint32_t)p[i]<<(8*i);return n;}
static int fail(SsaCoopRelay *s,unsigned reason){
    if(s && !s->info.failure){s->info.failure=reason;s->info.agreement.state=SSA_COOP_AGREEMENT_FAILED;
        ssa_coop_commands_fail(s->commands);ssa_coop_agreement_close(s->agreement);s->agreement=NULL;}
    return -1;
}
static SsaCoopRelay *make(SsaCoopAgreement *a,uint64_t now,const SsaCoopAgreementDescriptor *d){
    if(!a)return NULL;
    SsaCoopRelay *s=calloc(1,sizeof *s);if(!s){ssa_coop_agreement_close(a);return NULL;}
    s->agreement=a;s->info.agreement=ssa_coop_agreement_info(a);s->now=now;
    s->commands=ssa_coop_commands_open(s->info.agreement.players,s->info.agreement.local,read32(d->bytes+20),0);
    if(!s->commands){ssa_coop_relay_close(s);return NULL;}return s;
}
SsaCoopRelay *ssa_coop_relay_host(uint16_t p,const SsaCoopAgreementDescriptor *d,uint64_t now){return make(ssa_coop_stream_host(p,d,now),now,d);}
SsaCoopRelay *ssa_coop_relay_join(const char *ip,uint16_t p,const SsaCoopAgreementDescriptor *d,unsigned slot,uint64_t now){return make(ssa_coop_stream_join(ip,p,d,slot,now),now,d);}
uint16_t ssa_coop_relay_port(const SsaCoopRelay *s){return s?ssa_coop_agreement_port(s->agreement):0;}
SsaCoopRelayInfo ssa_coop_relay_info(const SsaCoopRelay *s){
    SsaCoopRelayInfo i={0};if(s){i=s->info;i.commands=ssa_coop_commands_info(s->commands);}else{i.failure=SSA_COOP_RELAY_LOCAL;i.agreement.state=SSA_COOP_AGREEMENT_FAILED;}
    return i;
}
static int receive(SsaCoopRelay *s,const SsaNetEvent *e){
    SsaCoopCommandInfo c=ssa_coop_commands_info(s->commands);
    if(e->peer>=c.players)return fail(s,SSA_COOP_RELAY_PROTOCOL);
    /* A guest may commit a delivered bundle before the host takes its own.
     * Retain one validated next-tick input only after that guest's bundle queued. */
    if(!c.local && (e->size==28 || e->size==32) && read32(e->data+8)==c.generation && c.tick<UINT32_MAX-1 && read32(e->data+12)==c.tick+1){
        unsigned bit=1u<<e->peer;
        if(!(s->sent&bit) || (s->future&bit) || !ssa_coop_commands_input_valid(c.players,c.generation,c.tick+1,e->peer,e->data,e->size))return fail(s,SSA_COOP_RELAY_PROTOCOL);
        memcpy(s->pending[e->peer],e->data,e->size);s->pending_size[e->peer]=(uint8_t)e->size;s->future|=bit;return 0;
    }
    if(ssa_coop_commands_receive(s->commands,e->peer,e->data,e->size)!=1)return fail(s,SSA_COOP_RELAY_PROTOCOL);
    return 0;
}
int ssa_coop_relay_poll(SsaCoopRelay *s,uint64_t now){
    if(!s || s->info.failure)return -1;
    if(now<s->now)return fail(s,SSA_COOP_RELAY_CLOCK);
    s->now=now;if(s->running && now-s->round_started>=30000)return fail(s,SSA_COOP_RELAY_STALLED);
    for(unsigned budget=0;budget<32;++budget){SsaNetEvent e;int r=ssa_coop_stream_poll(s->agreement,now,&e);
        s->info.agreement=ssa_coop_agreement_info(s->agreement);
        if(r<0)return fail(s,SSA_COOP_RELAY_NETWORK);
        if(!s->running && s->info.agreement.state==SSA_COOP_AGREEMENT_AGREED){s->running=1;s->round_started=now;}
        if(!r)break;
        if(receive(s,&e)<0)return -1;
    }
    if(s->running){SsaCoopCommandInfo c=ssa_coop_commands_info(s->commands);
        if(c.state==SSA_COOP_COMMAND_EXHAUSTED)return 0;
        for(unsigned slot=0;slot<c.players;++slot){uint8_t packet[SSA_COOP_COMMAND_MESSAGE];size_t n=0;
            if(slot==c.local || (c.local && slot))continue;
            int r=ssa_coop_commands_outgoing(s->commands,slot,packet,sizeof packet,&n);
            if(r<0)return fail(s,SSA_COOP_RELAY_LOCAL);
            if(!r)continue;
            r=ssa_coop_stream_send(s->agreement,slot,packet,n);
            if(r<0)return fail(s,SSA_COOP_RELAY_NETWORK);
            if(r){if(ssa_coop_commands_sent(s->commands,slot)!=1)return fail(s,SSA_COOP_RELAY_LOCAL);s->sent|=1u<<slot;}
        }
    }
    return 0;
}
int ssa_coop_relay_submit(SsaCoopRelay *s,uint32_t generation,uint32_t tick,const SsaCoopMoveCommand *c){
    if(!s || s->info.failure)return -1;
    if(!s->running)return 0;
    SsaCoopCommandInfo i=ssa_coop_commands_info(s->commands);if(i.generation!=generation || i.tick!=tick)return -1;
    return ssa_coop_commands_submit(s->commands,c);
}
int ssa_coop_relay_take(SsaCoopRelay *s,SsaCoopMoveCommand *out,unsigned count){
    if(!s || s->info.failure || !out || count!=s->info.agreement.players)return -1;
    return s->running?ssa_coop_commands_take(s->commands,out,count):0;
}
int ssa_coop_relay_commit(SsaCoopRelay *s,uint32_t generation,uint32_t tick){
    if(!s || s->info.failure || !s->running || ssa_coop_commands_commit(s->commands,generation,tick)!=1)return -1;
    s->sent=0;s->round_started=s->now;
    for(unsigned slot=1;slot<s->info.agreement.players;++slot)if(s->future&(1u<<slot)){
        if(ssa_coop_commands_receive(s->commands,slot,s->pending[slot],s->pending_size[slot])!=1)return fail(s,SSA_COOP_RELAY_LOCAL);
    }
    s->future=0;memset(s->pending,0,sizeof s->pending);return 1;
}
void ssa_coop_relay_fail(SsaCoopRelay *s){(void)fail(s,SSA_COOP_RELAY_LOCAL);}
void ssa_coop_relay_close(SsaCoopRelay *s){if(s){ssa_coop_agreement_close(s->agreement);ssa_coop_commands_close(s->commands);free(s);}}
