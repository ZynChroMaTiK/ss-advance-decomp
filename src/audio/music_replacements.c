#include "ssa/music_replacements.h"
#include "ssa/xm.h"
#include <stdlib.h>
#include <string.h>
static uint32_t word(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
void ssa_music_replacements_free(SsaMusicReplacements *m){if(m){free(m->storage);memset(m,0,sizeof *m);}}
int ssa_music_replacements_load(SsaMusicReplacements *out,const void *data,size_t size){
    return ssa_music_replacements_load_controlled(out,data,size,NULL);
}
int ssa_music_replacements_load_controlled(SsaMusicReplacements *out,const void *data,size_t size,const SsaLoadControl *control){
    const uint8_t *p=data;SsaMusicReplacements m={0};size_t at=16+16*SSA_MUSIC_COUNT;unsigned i,used=0;
    if(!out || out->storage || !p || size<=at || size>SSA_MUSIC_BANK_LIMIT ||
       memcmp(p,"SSAXMR01",8) || word(p+8)!=SSA_MUSIC_COUNT || word(p+12))return -1;
    for(i=0;i<SSA_MUSIC_COUNT;++i){const uint8_t *r=p+16+16*i;
        if(!ssa_load_continue(control))return -1;
        unsigned offset=word(r),bytes=word(r+4),gain=word(r+8),repeat=word(r+12);
        if(!bytes){if(offset || gain || repeat)return -1;continue;}
        if(offset!=at || bytes>8u*1024u*1024u || bytes>size-at || gain>4*65536u || repeat>1 ||
           !ssa_xm_validate(p+at,bytes))return -1;
        m.sizes[i]=bytes;m.gains[i]=gain;m.repeat[i]=repeat;at+=bytes;++used;
    }
    if(!used || at!=size || !ssa_load_continue(control))return -1;
    m.storage=malloc(size);if(!m.storage)return -1;
    memcpy(m.storage,p,size);m.size=size;
    for(i=0;i<SSA_MUSIC_COUNT;++i)if(m.sizes[i])m.tracks[i]=m.storage+word(p+16+16*i);
    *out=m;return 1;
}
int ssa_music_replacements_merge(SsaMusicReplacements *out,const SsaMusicReplacements *layer){
    SsaMusicReplacements m={0};size_t total=0,at=0;unsigned i;
    if(!out || !layer)return -1;
    for(i=0;i<SSA_MUSIC_COUNT;++i){const SsaMusicReplacements *s=layer->sizes[i]?layer:out;
        if(s->sizes[i]>8u*1024u*1024u || s->sizes[i]>SSA_MUSIC_BANK_LIMIT-total ||
           (s->sizes[i] && (!s->tracks[i] || s->gains[i]>4*65536u || s->repeat[i]>1)))return -1;
        total+=s->sizes[i];
    }
    if(total){m.storage=malloc(total);if(!m.storage)return -1;}
    m.size=total;
    for(i=0;i<SSA_MUSIC_COUNT;++i){const SsaMusicReplacements *s=layer->sizes[i]?layer:out;
        if(s->sizes[i]){m.tracks[i]=m.storage+at;m.sizes[i]=s->sizes[i];m.gains[i]=s->gains[i];m.repeat[i]=s->repeat[i];
            memcpy(m.storage+at,s->tracks[i],s->sizes[i]);at+=s->sizes[i];}}
    ssa_music_replacements_free(out);*out=m;return 1;
}
