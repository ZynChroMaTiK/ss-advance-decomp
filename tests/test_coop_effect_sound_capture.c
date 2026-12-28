#include "../src/coop_internal.h"
#include "ssa/coop_session.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef struct CoopMusic {SsaAudio mixer;} CoopMusic;
struct SsaCoopSession {SsaNativeGame *game;CoopMusic *music;uint32_t generation;unsigned status;
    unsigned effect_sounds_enabled,effect_sounds_error;uint64_t effect_sounds_emitted;SsaWeaponImpactState effect_impact;};
static unsigned played,stopped,fail;
static int idle(const SsaCoopSession *s){return s && s->game && !s->game->coop_effect_sounds;}
static int sounds_listen(SsaCoopSession *s){(void)s;return 1;}
int ssa_audio_source(SsaAudio *a,SsaAudioSourceCommand cmd,unsigned song,uint64_t source,const SsaAudioPoint *p){
    (void)a;assert(source==UINT64_C(0xF353460000000000));
    if(cmd==SSA_AUDIO_SOURCE_STOP){assert(song==SSA_AUDIO_SONGS && !p);++stopped;return 0;}
    assert(cmd==SSA_AUDIO_SOURCE_PLAY && p);++played;return fail?-1:0;
}
#include "../src/coop_effect_sounds.inc"
int main(int argc,char **argv){assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);uint8_t *rom=malloc(0x800000);assert(rom && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    SsaNativeGame *g=calloc(1,sizeof *g);CoopMusic *m=calloc(1,sizeof *m);assert(g && m);
    assert(ssa_particle_rules_load(&g->particle_rules,rom,0x800000)==1);
    struct SsaCoopSession s={0};s.game=g;s.music=m;s.generation=1;s.status=SSA_COOP_SESSION_ACTIVE;s.effect_sounds_enabled=1;
    static const unsigned songs[8]={0x22,0x23,0x24,0x26,0x27,0x64,0x25,0x26};unsigned cases=0;
    for(unsigned occupied=0;occupied<=100;++occupied){assert(ssa_entity_pool_init(&g->spawn.pool)==1);unsigned slot;
        for(unsigned i=0;i<occupied;++i)assert(ssa_entity_pool_allocate(&g->spawn.pool,&slot)==1);
        SsaEntityPool before=g->spawn.pool;
        for(unsigned id=0;id<16;++id){SsaCoopEffectSounds b={0};g->coop_effect_sounds=&b;
            ssa_coop_effect_particle(g,id,INT32_MIN,INT32_MAX,-1);
            assert(!b.error && b.count==(occupied<100 && id<8));
            if(b.count)assert(b.cues[0].song==songs[id] && b.cues[0].point.x==INT32_MIN && b.cues[0].point.y==INT32_MAX && b.cues[0].point.z==-1);
            assert(!memcmp(&before,&g->spawn.pool,sizeof before) && !g->sound_serial);++cases;
        }
    }
    SsaCoopEffectSounds full={0};g->coop_effect_sounds=&full;
    ssa_coop_effect_particle(g,4,1,2,3);assert(!full.count && !full.error);
    ssa_coop_effect_sound(g,0x1e,1,2,3);assert(full.count==1 && full.cues[0].song==0x1e && g->spawn.pool.active_count==100);
    SsaWeaponRuntime w={0};SsaPlayerGameplay player={0};SsaEntity shooter={0},target={0};SsaWeaponHit hit={0};
    w.player=&player;w.controller.source=&shooter;shooter.body.flags=SSA_BODY_PLAYER;shooter.player_index=15;player.weapon.current=1;
    hit.target=&target;hit.x=INT32_MAX;hit.y=INT32_MIN;hit.z=INT32_MAX;uint32_t random=0;
    for(unsigned i=0;i<4096;++i){SsaCoopEffectSounds b={0};b.impact=s.effect_impact;g->coop_effect_sounds=&b;assert(ssa_entity_pool_init(&g->spawn.pool)==1);
        ssa_coop_effect_impact(g,&w,&hit);random=random*UINT32_C(0x41c64e6d)+UINT32_C(0x3039);
        uint32_t z=(uint32_t)hit.z+(((random>>16)&31)<<16)-0x100000;int32_t signed_z;memcpy(&signed_z,&z,sizeof z);
        assert(b.count==1 && !b.error && b.impact.random_state==random && b.cues[0].song==0x25 && b.cues[0].point.z==signed_z);
        g->coop_effect_sounds=NULL;s.effect_sounds_enabled=i%2;unsigned before=played;effect_sounds_tick(&s,&b);
        assert(!s.effect_sounds_error && s.effect_impact.random_state==random && played==before+i%2 && !g->impact.random_state && !g->spawn.pool.active_count);
    }
    SsaCoopEffectSounds b={0};g->coop_effect_sounds=&b;
    for(unsigned i=0;i<256;++i)ssa_coop_effect_sound(g,0x1e,(int32_t)i,0,0);
    assert(b.count==256 && !b.error);ssa_coop_effect_sound(g,0x1e,0,0,0);assert(b.error);g->coop_effect_sounds=NULL;
    unsigned before=played;effect_sounds_tick(&s,&b);assert(s.effect_sounds_error && played==before && stopped==1 && !g->error_line);
    s.effect_sounds_error=0;memset(&b,0,sizeof b);b.count=2;b.cues[0].song=0x22;b.cues[1].song=0;
    effect_sounds_tick(&s,&b);assert(s.effect_sounds_error && played==before && stopped==2);
    s.effect_sounds_error=0;b.count=1;fail=1;effect_sounds_tick(&s,&b);assert(s.effect_sounds_error && played==before+1 && stopped==3 && !g->error_line);
    assert(ssa_coop_session_effect_sounds_set(&s,1,0,1)==-1 && ssa_coop_session_effect_sounds_set(&s,1,0,0)==1);
    memset(&b,0,sizeof b);g->coop_effect_sounds=&b;ssa_coop_effect_particle(g,16,0,0,0);assert(b.error);
    memset(&b,0,sizeof b);ssa_coop_effect_sound(g,0,0,0,0);assert(b.error);g->coop_effect_sounds=NULL;
    ssa_coop_effect_particle(g,0,0,0,0);ssa_coop_effect_sound(NULL,0,0,0,0);
    printf("PASS effect capture: %u particle/capacity cases,4096 original knife RNG/position steps,256 copied cues, overflow, late invalid batch, muted history, valid drops and dispatch isolation\n",cases);
    free(m);free(g);free(rom);return 0;
}
