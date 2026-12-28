#include "coop_internal.h"

static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static int s16(const uint8_t *p){unsigned v=u16(p);return v<32768?(int)v:(int)v-65536;}
static int span(const SsaMapAssets *m,size_t at,size_t count,size_t stride){
    return at<=m->size && count<=(m->size-at)/stride;
}
void ssa_coop_mover_sound_capture(SsaNativeGame *g){
    SsaCoopMoverSounds *b=g?g->coop_mover_sounds:NULL;
    if(!b || b->error)return;
    const SsaMapAssets *m=&g->map;unsigned movers=g->level_runtime.movers.count;
    if(movers>25 || b->count>=SSA_COOP_MOVER_SOUND_CAPACITY || (b->count && b->movers!=movers))goto fail;
    if(!movers){b->movers=0;return;}
    if(!m->data || !span(m,m->sectors,m->sector_count,20) || !span(m,m->lines,m->line_count,40) ||
       !span(m,m->vertices,m->vertex_count,4))goto fail;
    SsaCoopMoverSound next={0};
    for(unsigned i=0;i<movers;++i){const uint8_t *r=g->level_runtime.movers.records[i];unsigned sector=u16(r),count=0;
        int64_t x=0,y=0;if(sector>=m->sector_count)goto fail;
        for(unsigned j=0;j<m->line_count;++j){const uint8_t *line=m->data+m->lines+40*j;
            if(u16(line+12)!=sector && (!(u16(line+26)&4) || u16(line+14)!=sector))continue;
            for(unsigned k=0;k<2;++k){unsigned vertex=u16(line+2*k);if(vertex>=m->vertex_count)goto fail;
                const uint8_t *v=m->data+m->vertices+4*vertex;x+=s16(v);y+=s16(v+2);++count;}
        }
        SsaAudioPoint *p=&next.points[i];if(count){p->x=(int32_t)(x*65536/count);p->y=(int32_t)(y*65536/count);}
        const uint8_t *s=m->data+m->sectors+20*sector;p->z=(int32_t)(((int64_t)s16(s)+s16(s+2))*32768);
        if(u16(r+14)&8)next.active|=1u<<i;
    }
    b->movers=movers;b->snapshots[b->count++]=next;return;
fail:b->error=1;
}
int ssa_coop_mover_sound(void *v,unsigned song){
    SsaNativeGame *g=v;
    /* Original scripts/Use request loop starts; final world sync owns those
     * loops. Endpoint snapshots retain the existing 25 movers + final bound. */
    if(song==0x67 && g && g->coop_original)return 0;
    if(song==0x68)ssa_coop_mover_sound_capture(g);
    else if(g && g->coop_mover_sounds)g->coop_mover_sounds->error=1;
    return 0; /* Capture failure never changes the mover's result. */
}
