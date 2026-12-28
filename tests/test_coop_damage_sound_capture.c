#include "../src/coop_internal.h"
#include "ssa/coop_session.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct CoopMusic {SsaAudio mixer;} CoopMusic;
struct SsaCoopSession {
    SsaNativeGame *game;CoopMusic *music;uint32_t generation;unsigned status,observer;
    unsigned damage_sounds_enabled,damage_sounds_error;uint64_t damage_sounds_emitted;
    uint32_t damage_sound_flash[SSA_MAX_PLAYERS];uint8_t damage_sound_counter;
};
static unsigned actual[64],expected[64],played,wanted,stopped,fail_send;
static int idle(const SsaCoopSession *s){return s && s->game && !s->game->combat.coop_damage_cue;}
static int sounds_listen(SsaCoopSession *s){(void)s;return 1;}
int ssa_audio_source(SsaAudio *m,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *p){
    (void)m;assert(source>=UINT64_C(0xF353450000000000) && source<UINT64_C(0xF353450000000010));
    unsigned player=(unsigned)(source-UINT64_C(0xF353450000000000));
    if(command==SSA_AUDIO_SOURCE_PLAY || command==SSA_AUDIO_SOURCE_ENEMY_PLAY){
        assert(song==15 || song==16);assert((player==0)==(p==NULL));assert(played<64);actual[played++]=player*32+song;if(fail_send)return -1;
    }else if(command==SSA_AUDIO_SOURCE_STOP){assert(song==SSA_AUDIO_SONGS);++stopped;}
    else assert(command==SSA_AUDIO_SOURCE_MOVE && p && player);
    return 0; /* Valid native capacity drop still consumes the original gate. */
}
#include "../src/coop_damage_sounds.inc"
typedef struct Event {SsaCoopDamageSounds *batch;unsigned player,native,audible;} Event;
static int event(void *v,const SsaCombatDamageTarget *target,SsaCombatDamageEvent kind,uint32_t a,uint32_t b){
    Event *e=v;(void)target;(void)b;assert(kind==SSA_COMBAT_DAMAGE_SOUND);
    if(e->native){if(e->audible){assert(wanted<64);expected[wanted++]=e->player*32+a;}}
    else ssa_coop_damage_cue(e->batch,e->player,a,(int32_t)e->player*65536,INT32_MIN,INT32_MAX);
    return 0;
}
int main(int argc,char **argv){assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);uint8_t *rom=malloc(0x800000);assert(rom && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    SsaNativeGame *g=calloc(1,sizeof *g);CoopMusic *music=calloc(1,sizeof *music);assert(g && music);g->player_count=16;
    assert(ssa_palette_effect_init(&g->palette_effect,rom,0x800000,0)==1);
    SsaCoopSession s={0};s.game=g;s.music=music;s.generation=1;s.status=SSA_COOP_SESSION_ACTIVE;s.damage_sounds_enabled=1;
    SsaPaletteEffect palettes[16];uint32_t flashes[16]={0};for(unsigned i=0;i<16;++i)palettes[i]=g->palette_effect;
    unsigned comparisons=0;uint64_t total=0;
    for(unsigned tick=0;tick<1024;++tick){SsaCoopDamageSounds batch={0};batch.players=16;played=wanted=0;
        s.damage_sounds_enabled=!(tick%128>=40 && tick%128<80);
        for(unsigned i=0;i<16;++i){unsigned flags=(tick+i)%128>=100?8:0;g->players[i].motion.movement.flags=(uint16_t)flags;
            for(unsigned hit=0;hit<3;++hit){
                if(hit==1 && (tick+i)%47==0){uint32_t request=(tick&1)?0x80000009u:0x40000009u;flashes[i]=request;ssa_coop_damage_cue(&batch,i,request,0,0,0);}
                SsaEntity source={0},a={0},b={0};source.type=0xcd;a.body.flags=b.body.flags=0x10;a.player_index=b.player_index=(uint8_t)i;
                SsaInventory ia={0},ib={0};ia.health=ib.health=30000;ia.stat_c4=ib.stat_c4=(int16_t)(tick%4);uint16_t ta=0,tb=0;
                SsaCombatDamageTarget va={&a,&ia.health,&ta,&ia},vb={&b,&ib.health,&tb,&ib};
                SsaCombatDamage native={0};native.source=&source;native.player_count=1;native.local_player=(uint16_t)i;native.local_flags=(uint16_t)flags;
                native.frame_counter=tick+1;native.difficulty=(uint8_t)(tick%3);native.god_mode=tick%29==0;native.hurt_flash=flashes[i];SsaCombatDamage quiet=native;quiet.hurt_flash=0;
                Event ne={&batch,i,1,s.damage_sounds_enabled},qe={&batch,i,0,0};SsaCombatDamageOps no={event,&ne},qo={event,&qe};
                assert(ssa_combat_damage(&native,&va,1+tick%12,&no)==0 && ssa_combat_damage(&quiet,&vb,1+tick%12,&qo)==0);
                assert(!memcmp(&ia,&ib,sizeof ia) && ta==tb && a.body.flags==b.body.flags);flashes[i]=native.hurt_flash;++comparisons;
            }
            assert(ssa_palette_effect_step(&palettes[i],&flashes[i],(uint16_t)flags)==1);
        }
        damage_sounds_tick(&s,&batch);assert(!s.damage_sounds_error && played==wanted && !memcmp(actual,expected,wanted*sizeof *actual));
        total+=wanted;assert(s.damage_sounds_emitted==total && s.damage_sound_counter==(uint8_t)(tick+1));
        for(unsigned i=0;i<16;++i)assert(s.damage_sound_flash[i]==flashes[i]);
    }
    SsaCoopDamageSounds batch={0};batch.players=16;
    for(unsigned i=0;i<256;++i)ssa_coop_damage_cue(&batch,i%16,15,INT32_MIN,INT32_MAX,-1);
    assert(batch.count==256 && !batch.error);
    for(unsigned i=0;i<256;++i)assert(batch.cues[i].player==i%16 && batch.cues[i].value==15 && batch.cues[i].point.x==INT32_MIN && batch.cues[i].point.y==INT32_MAX && batch.cues[i].point.z==-1);
    ssa_coop_damage_cue(&batch,0,15,0,0,0);assert(batch.error);
    unsigned before=played;damage_sounds_tick(&s,&batch);assert(s.damage_sounds_error && played==before && !g->error_line && stopped==16);
    for(unsigned i=0;i<4;++i){memset(&batch,0,sizeof batch);batch.players=16;
        if(i==0)batch.players=17;
        if(i==1)batch.count=UINT32_MAX;
        ssa_coop_damage_cue(&batch,i==2?16:0,i==3?17:15,0,0,0);assert(batch.error);}
    s.damage_sounds_error=0;s.damage_sounds_enabled=1;memset(s.damage_sound_flash,0,sizeof s.damage_sound_flash);memset(&batch,0,sizeof batch);batch.players=16;
    ssa_coop_damage_cue(&batch,0,15,0,0,0);ssa_coop_damage_cue(&batch,1,16,0,0,0);batch.cues[1].value=17;
    damage_sounds_tick(&s,&batch);assert(s.damage_sounds_error && played==before && stopped==32);
    s.damage_sounds_error=0;memset(&batch,0,sizeof batch);batch.players=16;
    ssa_coop_damage_cue(&batch,0,15,0,0,0);fail_send=1;played=0;damage_sounds_tick(&s,&batch);assert(s.damage_sounds_error && !g->error_line && stopped==48);
    assert(ssa_coop_session_damage_sounds_set(&s,1,0,1)==-1 && ssa_coop_session_damage_sounds_set(&s,1,0,0)==1);
    ssa_coop_damage_cue(NULL,0,15,0,0,0);ssa_coop_damage_sound(NULL,0,15);ssa_coop_damage_sound(g,0,15);
    printf("PASS hurt capture: %u original damage comparisons,1024 sixteen-player gate ticks,256 copied slots, overflow,4 invalid cases, native flash/flag/parity/wrap, muted history, dropped sources and isolated dispatch failure\n",comparisons);
    free(music);free(g);free(rom);return 0;
}
