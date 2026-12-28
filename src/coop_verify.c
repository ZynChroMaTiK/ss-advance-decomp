#include "ssa/coop_verify.h"
#include <stdlib.h>
#include <string.h>

struct SsaCoopVerify {
    SsaCoopVerifyInfo info;
    uint8_t digests[SSA_MAX_PLAYERS][32];
    uint64_t started,now;
    unsigned submitted,result,released,reports_sent,tables_sent,acks,acks_sent,releases_sent;
};
enum { REPORT=1,TABLE,ACK,RELEASE };
static unsigned full(const SsaCoopVerify *s){return (1u<<s->info.players)-1;}
static int terminal(const SsaCoopVerify *s){return !s || s->info.failure || s->released;}
static int fail(SsaCoopVerify *s,unsigned reason){if(!terminal(s))s->info.failure=reason;return -1;}
static void put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(n>>(8*i));}
static uint32_t get32(const uint8_t *p){uint32_t n=0;for(unsigned i=0;i<4;++i)n|=(uint32_t)p[i]<<(8*i);return n;}
static void compare(SsaCoopVerify *s){
    s->result=1;s->info.mismatches=0;s->info.first_mismatch=SSA_MAX_PLAYERS;
    for(unsigned i=1;i<s->info.players;++i)if(memcmp(s->digests[0],s->digests[i],32)){
        s->info.mismatches|=1u<<i;
        if(s->info.first_mismatch==SSA_MAX_PLAYERS){s->info.first_mismatch=i;
            memcpy(s->info.expected,s->digests[0],32);memcpy(s->info.actual,s->digests[i],32);}
    }
}
SsaCoopVerify *ssa_coop_verify_open(unsigned players,unsigned local,uint32_t generation,uint32_t tick,uint64_t now){
    if(players<1 || players>SSA_MAX_PLAYERS || local>=players || !generation)return NULL;
    SsaCoopVerify *s=calloc(1,sizeof *s);if(!s)return NULL;
    s->info.players=players;s->info.local=local;s->info.generation=generation;s->info.tick=tick;
    s->info.first_mismatch=SSA_MAX_PLAYERS;s->started=s->now=now;return s;
}
void ssa_coop_verify_close(SsaCoopVerify *s){free(s);}
SsaCoopVerifyInfo ssa_coop_verify_info(const SsaCoopVerify *s){
    SsaCoopVerifyInfo i={0};i.first_mismatch=SSA_MAX_PLAYERS;
    if(!s){i.state=SSA_COOP_VERIFY_FAILED;i.failure=SSA_COOP_VERIFY_LOCAL;return i;}
    i=s->info;
    if(i.failure)i.state=SSA_COOP_VERIFY_FAILED;
    else if(s->released)i.state=i.mismatches?SSA_COOP_VERIFY_DIVERGED:SSA_COOP_VERIFY_MATCHED;
    else if(!s->result)i.state=SSA_COOP_VERIFY_REPORTING;
    else if(i.local?s->acks_sent:s->acks==(full(s)&~1u))i.state=SSA_COOP_VERIFY_RELEASING;
    else i.state=SSA_COOP_VERIFY_CONFIRMING;
    return i;
}
int ssa_coop_verify_poll(SsaCoopVerify *s,uint64_t now){
    if(!s || s->info.failure)return -1;
    if(s->released)return 1;
    if(now<s->now)return fail(s,SSA_COOP_VERIFY_CLOCK);
    s->now=now;if(now-s->started>=30000)return fail(s,SSA_COOP_VERIFY_STALLED);
    return 0;
}
int ssa_coop_verify_submit(SsaCoopVerify *s,const uint8_t digest[32]){
    if(terminal(s) || !digest)return -1;
    if(s->submitted)return 0;
    memcpy(s->digests[s->info.local],digest,32);s->submitted=1;s->info.received|=1u<<s->info.local;
    if(!s->info.local && s->info.received==full(s)){compare(s);
        /* A host-only round has no remote reports or release acknowledgements. */
        if(s->info.players==1)s->released=1;}
    return 1;
}
static int pending(const SsaCoopVerify *s,unsigned peer){
    if(terminal(s) || peer>=s->info.players || peer==s->info.local || (s->info.local && peer))return -1;
    if(s->info.local){if(s->submitted && !s->reports_sent)return REPORT;
        return s->result && !s->acks_sent?ACK:0;}
    if(!s->result)return 0;
    if(!(s->tables_sent&(1u<<peer)))return TABLE;
    return s->acks==(full(s)&~1u) && !(s->releases_sent&(1u<<peer))?RELEASE:0;
}
int ssa_coop_verify_outgoing(const SsaCoopVerify *s,unsigned peer,void *out,size_t capacity,size_t *size){
    if(!out || !size)return -1;
    int kind=pending(s,peer);if(kind<=0)return kind;
    size_t n=20+(kind==REPORT?32:kind==TABLE?32*s->info.players:0);
    if(capacity<n)return -1;
    uint8_t packet[SSA_COOP_VERIFY_MESSAGE]={0};memcpy(packet,"SSACHS01",8);
    put32(packet+8,s->info.generation);put32(packet+12,s->info.tick);
    packet[16]=(uint8_t)kind;packet[17]=(uint8_t)s->info.players;packet[18]=(uint8_t)s->info.local;
    if(kind==REPORT)memcpy(packet+20,s->digests[s->info.local],32);
    else if(kind==TABLE)memcpy(packet+20,s->digests,32*s->info.players);
    memcpy(out,packet,n);*size=n;return 1;
}
int ssa_coop_verify_sent(SsaCoopVerify *s,unsigned peer){
    int kind=pending(s,peer);if(kind<=0)return -1;
    switch(kind){
    case REPORT:s->reports_sent=1;break;
    case TABLE:s->tables_sent|=1u<<peer;break;
    case ACK:s->acks_sent=1;break;
    case RELEASE:s->releases_sent|=1u<<peer;if(s->releases_sent==(full(s)&~1u))s->released=1;break;
    default:return -1;
    }return 1;
}
int ssa_coop_verify_receive(SsaCoopVerify *s,unsigned source,const void *data,size_t size){
    if(terminal(s))return -1;
    const uint8_t *p=data;
    if(!p || size<20 || source>=s->info.players || source==s->info.local || (s->info.local && source) ||
       memcmp(p,"SSACHS01",8) || get32(p+8)!=s->info.generation || get32(p+12)!=s->info.tick ||
       p[17]!=s->info.players || p[18]!=source || p[19])return fail(s,SSA_COOP_VERIFY_PROTOCOL);
    unsigned bit=1u<<source;
    if(!s->info.local){
        if(p[16]==REPORT){
            if(size!=52 || s->result || (s->info.received&bit))return fail(s,SSA_COOP_VERIFY_PROTOCOL);
            memcpy(s->digests[source],p+20,32);s->info.received|=bit;
            if(s->info.received==full(s))compare(s);
        }else if(p[16]==ACK){
            if(size!=20 || !(s->tables_sent&bit) || (s->acks&bit))return fail(s,SSA_COOP_VERIFY_PROTOCOL);
            s->acks|=bit;
        }else return fail(s,SSA_COOP_VERIFY_PROTOCOL);
    }else if(p[16]==TABLE){
        if(size!=20+32*s->info.players || !s->reports_sent || s->result ||
           memcmp(p+20+32*s->info.local,s->digests[s->info.local],32))return fail(s,SSA_COOP_VERIFY_PROTOCOL);
        memcpy(s->digests,p+20,32*s->info.players);s->info.received=full(s);compare(s);
    }else if(p[16]==RELEASE){
        if(size!=20 || !s->acks_sent)return fail(s,SSA_COOP_VERIFY_PROTOCOL);
        s->released=1;
    }else return fail(s,SSA_COOP_VERIFY_PROTOCOL);
    return 1;
}
int ssa_coop_verify_result(const SsaCoopVerify *s,uint8_t (*out)[32],unsigned count){
    if(!s || !out || count!=s->info.players)return -1;
    if(!s->result)return 0;
    memcpy(out,s->digests,32*count);return 1;
}
void ssa_coop_verify_fail(SsaCoopVerify *s){(void)fail(s,SSA_COOP_VERIFY_LOCAL);}
