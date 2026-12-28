#ifndef SSA_COOP_DIGEST_INTERNAL_H
#define SSA_COOP_DIGEST_INTERNAL_H
#include "ssa/coop_digest.h"
#include "ssa/native_game.h"
#include "preview_digest.h"
#include <stdlib.h>
#include <string.h>
typedef struct CoopDigestWriter {uint8_t *data;size_t size,capacity;int failed;} CoopDigestWriter;
static inline void cd_bytes(CoopDigestWriter *w,const void *data,size_t n){
    const size_t limit=8u*1024u*1024u;if(w->failed)return;
    if(n>limit-w->size){w->failed=1;return;}
    if(w->size+n>w->capacity){size_t cap=w->capacity?w->capacity:4096;while(cap<w->size+n)cap*=2;
        uint8_t *p=realloc(w->data,cap);if(!p){w->failed=1;return;}w->data=p;w->capacity=cap;}
    if(n)memcpy(w->data+w->size,data,n);
    w->size+=n;
}
static inline void cd_word(CoopDigestWriter *w,uint32_t n){uint8_t p[4];for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(n>>(8*i));cd_bytes(w,p,4);}
static inline void cd_u64(CoopDigestWriter *w,uint64_t n){cd_word(w,(uint32_t)n);cd_word(w,(uint32_t)(n>>32));}
static inline void cd_begin(CoopDigestWriter *w,unsigned section){w->size=0;cd_bytes(w,"SSACDG01",8);cd_word(w,section);}
static inline void cd_end(CoopDigestWriter *w,uint8_t out[32]){if(!w->failed)ssa_preview_sha256(w->data,w->size,out);}
static inline void cd_inventory(CoopDigestWriter *w,const SsaInventory *v){
    cd_word(w,v->weapons);cd_word(w,(uint32_t)v->health);cd_word(w,(uint32_t)v->stat_c4);cd_word(w,(uint32_t)v->stat_c6);
    for(unsigned i=0;i<10;++i)cd_word(w,(uint32_t)v->ammo[i]);
    cd_word(w,v->pending_count);if(v->pending_count>10){w->failed=1;return;}
    for(unsigned i=0;i<v->pending_count;++i)cd_word(w,v->pending_weapons[i]);
}
int ssa_coop_native_digest(const SsaNativeGame *,SsaCoopDigest *);
#endif
