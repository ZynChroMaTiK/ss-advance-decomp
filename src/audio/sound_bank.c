#include "ssa/sound_bank.h"
#include <stdlib.h>
#include <string.h>
static unsigned rd16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t rd32(const uint8_t *p){return rd16(p)|(uint32_t)rd16(p+2)<<16;}
static int rate_ok(unsigned r){return r==8000 || r==11025 || r==16000 || r==22050 || r==24000 || r==32000 || r==44100 || r==48000;}
void ssa_sound_bank_free(SsaSoundBank *b){if(b){free(b->storage);memset(b,0,sizeof *b);}}
int ssa_sound_bank_load(SsaSoundBank *out,const void *data,size_t size,unsigned limit){
    const uint8_t *p=data;SsaSoundBank b={0};unsigned count,i,last=0;size_t at;
    if(!out || out->storage || !p || size<16 || size>SSA_SOUND_BANK_MAX || !limit || limit>SSA_SOUND_TARGETS || memcmp(p,"SSASFX01",8) || rd32(p+12))return -1;
    count=rd32(p+8);if(!count || count>limit)return -1;at=16+32*count;if(at>size)return -1;
    for(i=0;i<count;++i){const uint8_t *r=p+16+32*i;unsigned key=rd32(r),offset=rd32(r+4);
        SsaPcm s={NULL,rd32(r+8),rd32(r+12),rd32(r+16),rd32(r+20),rd32(r+24),rd16(r+28),rd16(r+30)};
        if(key>=limit || (i && key<=last) || offset!=at || !s.bytes || s.bytes>2u*1024u*1024u || s.bytes>size-at ||
           !rate_ok(s.rate) || !s.frames || s.frames>s.rate*10 || s.bytes!=s.frames*((s.flags&1)?4u:2u) ||
           s.gain>262144 || (s.flags&~7u) || ((s.flags&1) && !(s.flags&4)) || s.priority>255 || !s.voices || s.voices>32)return -1;
        b.sounds[key]=s;at+=s.bytes;last=key;
    }
    if(at!=size)return -1;b.storage=malloc(size);if(!b.storage)return -1;memcpy(b.storage,p,size);b.size=size;b.count=count;
    for(i=0;i<count;++i)b.sounds[rd32(p+16+32*i)].data=b.storage+rd32(p+20+32*i);
    *out=b;return 1;
}
int ssa_sound_bank_merge(SsaSoundBank *out,const SsaSoundBank *layer){
    SsaSoundBank b={0};size_t at=0,total=0;unsigned i;
    if(!out || !layer)return -1;
    for(i=0;i<SSA_SOUND_TARGETS;++i){const SsaPcm *s=layer->sounds[i].data?&layer->sounds[i]:&out->sounds[i];
        if(s->bytes>SSA_SOUND_BANK_MAX-total || (s->bytes && !s->data))return -1;total+=s->bytes;}
    if(total && !(b.storage=malloc(total)))return -1;b.size=total;
    for(i=0;i<SSA_SOUND_TARGETS;++i){const SsaPcm *s=layer->sounds[i].data?&layer->sounds[i]:&out->sounds[i];
        if(!s->bytes)continue;b.sounds[i]=*s;b.sounds[i].data=b.storage+at;memcpy(b.storage+at,s->data,s->bytes);at+=s->bytes;++b.count;}
    ssa_sound_bank_free(out);*out=b;return 1;
}
