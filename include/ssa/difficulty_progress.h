#ifndef SSA_DIFFICULTY_PROGRESS_H
#define SSA_DIFFICULTY_PROGRESS_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "ssa/enemy_balance.h"
enum {SSA_SERIOUS_RECORDS=256,SSA_SERIOUS_BYTES=16+36*SSA_SERIOUS_RECORDS};
typedef struct SsaSeriousRecord {uint8_t key[32];uint16_t completed,levels;} SsaSeriousRecord;
typedef struct SsaSeriousProgress {unsigned count;SsaSeriousRecord records[SSA_SERIOUS_RECORDS];} SsaSeriousProgress;
static const uint8_t ssa_advance_progress_key[32]="Serious Sam Advance";
static inline unsigned ssa_serious_difficulty(unsigned revision,unsigned difficulty){
    return ssa_balance_classic(revision)?difficulty==SSA_DIFFICULTY_SERIOUS:revision<=SSA_ENEMY_BALANCE_LEGACY && difficulty==2;
}
static inline unsigned ssa_serious_unlocked(const SsaSeriousProgress *p,const uint8_t key[32],unsigned levels){
    if(!p || !key || !levels || levels>16 || p->count>SSA_SERIOUS_RECORDS)return 0;
    for(unsigned i=0;i<p->count;++i)if(p->records[i].levels==levels && !memcmp(key,p->records[i].key,32))
        return p->records[i].completed==((1u<<levels)-1);
    return 0;
}
static inline int ssa_serious_complete(SsaSeriousProgress *p,const uint8_t key[32],unsigned levels,unsigned level,unsigned revision,unsigned difficulty){
    if(!p || !key || !levels || levels>16 || level>=levels || p->count>SSA_SERIOUS_RECORDS)return -1;
    if(!ssa_serious_difficulty(revision,difficulty))return 0;
    unsigned i;for(i=0;i<p->count;++i)if(!memcmp(key,p->records[i].key,32))break;
    if(i==p->count){if(i==SSA_SERIOUS_RECORDS)return -1;memset(&p->records[i],0,sizeof p->records[i]);memcpy(p->records[i].key,key,32);++p->count;}
    if(p->records[i].levels!=levels){p->records[i].completed=0;p->records[i].levels=(uint16_t)levels;}
    p->records[i].completed|=(uint16_t)(1u<<level);return 1;
}
static inline uint32_t ssa_serious_checksum(const uint8_t *p,size_t n){
    uint32_t crc=~0u;for(size_t i=0;i<n;++i){crc^=p[i];for(unsigned j=0;j<8;++j)crc=(crc>>1)^(0xedb88320u& (0u-(crc&1)));}return ~crc;
}
static inline void ssa_serious_put(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(v>>(8*i));}
static inline uint32_t ssa_serious_get(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static inline size_t ssa_serious_encode(const SsaSeriousProgress *p,uint8_t *out,size_t capacity){
    if(!p || !out || p->count>SSA_SERIOUS_RECORDS || capacity<16+36*p->count)return 0;
    size_t n=16+36*p->count;memcpy(out,"SSASER01",8);ssa_serious_put(out+8,p->count);
    for(unsigned i=0;i<p->count;++i){const SsaSeriousRecord *r=&p->records[i];
        if(!r->levels || r->levels>16 || r->completed>>r->levels)return 0;
        for(unsigned j=0;j<i;++j)if(!memcmp(r->key,p->records[j].key,32))return 0;
        uint8_t *q=out+12+36*i;memcpy(q,r->key,32);ssa_serious_put(q+32,r->completed|((uint32_t)r->levels<<16));}
    ssa_serious_put(out+n-4,ssa_serious_checksum(out,n-4));return n;
}
static inline int ssa_serious_decode(SsaSeriousProgress *out,const uint8_t *p,size_t n){
    if(!out || !p || n<16 || memcmp(p,"SSASER01",8))return 0;
    unsigned count=ssa_serious_get(p+8);if(count>SSA_SERIOUS_RECORDS || n!=16+36*count || ssa_serious_get(p+n-4)!=ssa_serious_checksum(p,n-4))return 0;
    for(unsigned i=0;i<count;++i){const uint8_t *q=p+12+36*i;unsigned v=ssa_serious_get(q+32),levels=v>>16;
        if(!levels || levels>16 || (v&65535)>>levels)return 0;
        for(unsigned j=0;j<i;++j)if(!memcmp(q,p+12+36*j,32))return 0;}
    memset(out,0,sizeof *out);out->count=count;
    for(unsigned i=0;i<count;++i){const uint8_t *q=p+12+36*i;unsigned v=ssa_serious_get(q+32);
        memcpy(out->records[i].key,q,32);out->records[i].completed=(uint16_t)v;out->records[i].levels=(uint16_t)(v>>16);}
    return 1;
}
#endif
