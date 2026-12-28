#include "../src/coop_internal.h"
#include "ssa/coop_session.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct CoopMusic {SsaAudio mixer;} CoopMusic;
struct SsaCoopSession {
    SsaNativeGame *game;CoopMusic *music;uint32_t generation;unsigned status;
    unsigned mover_sounds_enabled,mover_sounds_error;uint32_t mover_sound_active;uint64_t mover_sounds_emitted;
};
static unsigned requests,ends,stops,fail_request;static int32_t last_end_z;
static int idle(const SsaCoopSession *s){return s && s->game && !s->game->coop_mover_sounds;}
static int sounds_listen(SsaCoopSession *s){(void)s;return 1;}
int ssa_audio_source(SsaAudio *m,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *p){
    (void)m;assert(source>=UINT64_C(0xF353440000000000) && source<UINT64_C(0xF353440000000019));
    if(command==SSA_AUDIO_SOURCE_LOOP){assert(song==0x67 && p);++requests;if(fail_request)return -1;}
    else if(command==SSA_AUDIO_SOURCE_PLAY){assert(song==0x68 && p);++ends;last_end_z=p->z;}
    else {assert(command==SSA_AUDIO_SOURCE_STOP && (song==0x67 || song==SSA_AUDIO_SONGS));++stops;}
    return 0; /* Native valid capacity drop, not a failed simulation tick. */
}
#include "../src/coop_mover_sounds.inc"
static void put(uint8_t *p,int v){p[0]=(uint8_t)v;p[1]=(uint8_t)((unsigned)v>>8);}
static void consumer(SsaNativeGame *g){
    CoopMusic *m=calloc(1,sizeof *m);assert(m);SsaCoopSession s={0};s.game=g;s.music=m;s.generation=1;s.status=SSA_COOP_SESSION_ACTIVE;s.mover_sounds_enabled=1;g->level_runtime.movers.count=2;
    SsaCoopMoverSounds b={0};b.movers=2;b.count=1;b.snapshots[0].active=3;
    mover_sounds_tick(&s,&b);mover_sounds_tick(&s,&b);assert(requests==4 && !s.mover_sounds_error && !ends); /* Native per-tick loop maintenance despite drops. */
    assert(ssa_coop_session_mover_sounds_set(&s,1,0,0)==1);b.snapshots[0].active=1;mover_sounds_tick(&s,&b);assert(!ends && requests==4);
    assert(ssa_coop_session_mover_sounds_set(&s,1,0,1)==1);mover_sounds_tick(&s,&b);assert(!ends && requests==5);
    b.count=2;b.snapshots[0].active=0;b.snapshots[0].points[0].z=123;b.snapshots[1].active=0;b.snapshots[1].points[0].z=456;
    mover_sounds_tick(&s,&b);assert(ends==1 && last_end_z==123 && s.mover_sounds_emitted==1);
    unsigned before=requests;b.snapshots[0].active=1;b.snapshots[1].active=4;mover_sounds_tick(&s,&b);assert(s.mover_sounds_error && requests==before && ends==1 && !g->error_line);
    assert(ssa_coop_session_mover_sounds_set(&s,1,0,1)==-1);
    s.mover_sounds_error=0;b.count=1;b.snapshots[0].active=1;fail_request=1;mover_sounds_tick(&s,&b);assert(s.mover_sounds_error && !g->error_line && stops>=75);free(m);
}
int main(void){SsaNativeGame *g=calloc(1,sizeof *g);SsaCoopMoverSounds b={0};uint8_t data[196]={0};assert(g);
    g->map.data=data;g->map.size=sizeof data;g->map.sectors=0;g->map.sector_count=1;g->map.lines=20;g->map.line_count=4;g->map.vertices=180;g->map.vertex_count=4;put(data+2,384);
    const int xy[4][2]={{-64,-32},{-64,96},{64,96},{64,-32}};
    for(unsigned i=0;i<4;++i){put(data+180+4*i,xy[i][0]);put(data+182+4*i,xy[i][1]);put(data+20+40*i,(int)i);put(data+22+40*i,(int)(i+1)%4);}
    g->level_runtime.movers.count=25;for(unsigned i=0;i<25;++i)put(g->level_runtime.movers.records[i]+14,8);g->coop_mover_sounds=&b;
    for(unsigned i=0;i<26;++i){ssa_coop_mover_sound_capture(g);assert(b.count==i+1 && !b.error);}
    for(unsigned i=0;i<26;++i){assert(b.snapshots[i].active==0x1ffffff);for(unsigned j=0;j<25;++j)assert(b.snapshots[i].points[j].x==0 && b.snapshots[i].points[j].y==32*65536 && b.snapshots[i].points[j].z==192*65536);}
    put(data+2,128);assert(b.snapshots[0].points[0].z==192*65536);assert(ssa_coop_mover_sound(g,0x68)==0 && b.error && b.count==26);
    memset(&b,0,sizeof b);assert(ssa_coop_mover_sound(g,0x67)==0 && b.error);
    memset(&b,0,sizeof b);g->coop_original=1;assert(ssa_coop_mover_sound(g,0x67)==0 && !b.error && !b.count);
    ssa_coop_mover_sound_capture(g);assert(b.count==1 && !b.error && b.snapshots[0].active==0x1ffffff);g->coop_original=0;
    for(unsigned test=0;test<7;++test){memset(&b,0,sizeof b);
        if(test==0)b.count=UINT32_MAX;
        if(test==1)g->level_runtime.movers.count=26;
        if(test==2)g->map.size=19;
        if(test==3)put(g->level_runtime.movers.records[0],1);
        if(test==4)put(data+20,4);
        if(test==5)g->map.vertices=UINT32_MAX;
        if(test==6){b.count=1;b.movers=2;}
        ssa_coop_mover_sound_capture(g);assert(b.error);
        g->level_runtime.movers.count=25;g->map.size=sizeof data;put(g->level_runtime.movers.records[0],0);put(data+20,0);g->map.vertices=180;
    }
    memset(&b,0,sizeof b);g->level_runtime.movers.count=0;ssa_coop_mover_sound_capture(g);assert(!b.error && !b.count);
    g->coop_mover_sounds=NULL;ssa_coop_mover_sound_capture(NULL);ssa_coop_mover_sound_capture(g);assert(ssa_coop_mover_sound(NULL,0x68)==0);consumer(g);free(g);
    puts("PASS mover sound capture:26 snapshots of25 movers, copied positions, overflow,7 invalid cases, zero/disabled/null; source maintenance/drops, mute/re-enable, callback position, late rejection and dispatch isolation");return 0;
}
