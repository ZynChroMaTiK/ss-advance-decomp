#ifndef SSA_LEVEL_PROGRESS_H
#define SSA_LEVEL_PROGRESS_H
#include "ssa/difficulty_progress.h"

/* Independent from unlocks and the legacy Serious-only ledger. Zero means no
 * recorded result; other values are the mode's difficulty index plus one. */
enum {SSA_LEVEL_RECORDS=256,SSA_LEVEL_RECORD_BYTES=68,
      SSA_LEVEL_PROGRESS_BYTES=16+SSA_LEVEL_RECORD_BYTES*SSA_LEVEL_RECORDS};
typedef struct SsaLevelRecord {
    uint8_t key[32];
    unsigned levels;
    uint8_t best[2][16]; /* Original, Classic. */
} SsaLevelRecord;
typedef struct SsaLevelProgress {unsigned count;SsaLevelRecord records[SSA_LEVEL_RECORDS];} SsaLevelProgress;

static inline const SsaLevelRecord *ssa_level_progress_find(const SsaLevelProgress *p,const uint8_t key[32],unsigned levels){
    if(!p || !key || !levels || levels>16 || p->count>SSA_LEVEL_RECORDS)return NULL;
    for(unsigned i=0;i<p->count;++i)if(p->records[i].levels==levels && !memcmp(key,p->records[i].key,32))return &p->records[i];
    return NULL;
}
static inline unsigned ssa_level_progress_best(const SsaLevelRecord *r,unsigned level,unsigned classic){
    if(!r || classic>1 || r->levels>16 || level>=r->levels)return 0;
    unsigned value=r->best[classic][level];return value<=(classic?6u:3u)?value:0;
}
static inline int ssa_level_progress_complete(SsaLevelProgress *p,const uint8_t key[32],unsigned levels,unsigned level,unsigned revision,unsigned difficulty){
    if(!p || !key || !levels || levels>16 || level>=levels || p->count>SSA_LEVEL_RECORDS ||
       (revision!=SSA_ENEMY_BALANCE_ORIGINAL && !ssa_balance_classic(revision)) || difficulty>=ssa_balance_count(revision))return -1;
    unsigned i;for(i=0;i<p->count;++i)if(!memcmp(key,p->records[i].key,32))break;
    if(i==p->count){if(i==SSA_LEVEL_RECORDS)return -1;memset(&p->records[i],0,sizeof p->records[i]);memcpy(p->records[i].key,key,32);++p->count;}
    SsaLevelRecord *r=&p->records[i];
    if(r->levels!=levels){memset(r->best,0,sizeof r->best);r->levels=levels;}
    unsigned mode=ssa_balance_classic(revision),value=difficulty+1;
    if(r->best[mode][level]>=value)return 0;
    r->best[mode][level]=(uint8_t)value;return 1;
}
static inline size_t ssa_level_progress_encode(const SsaLevelProgress *p,uint8_t *out,size_t capacity){
    if(!p || !out || p->count>SSA_LEVEL_RECORDS || capacity<16+SSA_LEVEL_RECORD_BYTES*p->count)return 0;
    size_t n=16+SSA_LEVEL_RECORD_BYTES*p->count;memcpy(out,"SSABEST1",8);ssa_serious_put(out+8,p->count);
    for(unsigned i=0;i<p->count;++i){const SsaLevelRecord *r=&p->records[i];
        if(!r->levels || r->levels>16)return 0;
        for(unsigned j=0;j<i;++j)if(!memcmp(r->key,p->records[j].key,32))return 0;
        for(unsigned mode=0;mode<2;++mode)for(unsigned level=0;level<16;++level)
            if(r->best[mode][level]>(mode?6:3) || (level>=r->levels && r->best[mode][level]))return 0;
        uint8_t *q=out+12+SSA_LEVEL_RECORD_BYTES*i;memcpy(q,r->key,32);ssa_serious_put(q+32,r->levels);memcpy(q+36,r->best,32);
    }
    ssa_serious_put(out+n-4,ssa_serious_checksum(out,n-4));return n;
}
static inline int ssa_level_progress_decode(SsaLevelProgress *out,const uint8_t *p,size_t n){
    if(!out || !p || n<16 || memcmp(p,"SSABEST1",8))return 0;
    unsigned count=ssa_serious_get(p+8);
    if(count>SSA_LEVEL_RECORDS || n!=16+SSA_LEVEL_RECORD_BYTES*count || ssa_serious_get(p+n-4)!=ssa_serious_checksum(p,n-4))return 0;
    for(unsigned i=0;i<count;++i){const uint8_t *q=p+12+SSA_LEVEL_RECORD_BYTES*i;unsigned levels=ssa_serious_get(q+32);
        if(!levels || levels>16)return 0;
        for(unsigned j=0;j<i;++j)if(!memcmp(q,p+12+SSA_LEVEL_RECORD_BYTES*j,32))return 0;
        for(unsigned mode=0;mode<2;++mode)for(unsigned level=0;level<16;++level)
            if(q[36+mode*16+level]>(mode?6:3) || (level>=levels && q[36+mode*16+level]))return 0;
    }
    memset(out,0,sizeof *out);out->count=count;
    for(unsigned i=0;i<count;++i){const uint8_t *q=p+12+SSA_LEVEL_RECORD_BYTES*i;SsaLevelRecord *r=&out->records[i];
        memcpy(r->key,q,32);r->levels=ssa_serious_get(q+32);memcpy(r->best,q+36,32);}
    return 1;
}
#endif
