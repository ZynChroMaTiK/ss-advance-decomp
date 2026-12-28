#include "../src/coop_internal.h"
#include "ssa/coop_session.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
/* Exercise source-command delivery with a sink that deliberately drops every
 * request. This checks the native starvation/re-enable contract without ROM or
 * device timing, independently of the large PCM fixture. */
typedef struct CoopMusic {SsaAudio mixer;} CoopMusic;
struct SsaCoopSession {
 SsaNativeGame *game;CoopMusic *music;uint32_t generation;unsigned status;
 unsigned enemy_sounds_enabled,enemy_sounds_error,enemy_sounds_resume;
 uint64_t enemy_sounds_emitted;uint8_t enemy_sound_loops[100];uint32_t enemy_sound_generations[100];
};
static unsigned requests[SSA_AUDIO_SONGS],stops[SSA_AUDIO_SONGS+1],moves,original_sources,retired;
static uint64_t played_source;
static int idle(const SsaCoopSession *s){return s && s->game && !s->game->coop_enemy_sounds;}
static int sounds_listen(SsaCoopSession *s){(void)s;return 1;}
int ssa_audio_source(SsaAudio *m,SsaAudioSourceCommand command,unsigned song,uint64_t source,const SsaAudioPoint *p){
 (void)m;assert(source>=UINT64_C(0xF353430000000000) && source<UINT64_C(0xF353430000000000)+(original_sources?1000u:64u));
 if(command==SSA_AUDIO_SOURCE_MOVE){assert(p);++moves;}
 else if(command==SSA_AUDIO_SOURCE_STOP){assert(song<=SSA_AUDIO_SONGS);++stops[song];}
 else if(command==SSA_AUDIO_SOURCE_RETIRE){assert(original_sources);++retired;}
 else {assert(command==SSA_AUDIO_SOURCE_ENEMY_LOOP || command==SSA_AUDIO_SOURCE_ENEMY_PLAY);assert(p && song<SSA_AUDIO_SONGS);++requests[song];played_source=source;}
 return 0; /* A valid mixer capacity drop, never a presentation failure. */
}
#include "../src/coop_enemy_sounds.inc"
static void source_contract(SsaNativeGame *g){
 CoopMusic *music=calloc(1,sizeof *music);assert(music);SsaCoopSession s={0};
 s.game=g;s.music=music;s.generation=1;s.status=SSA_COOP_SESSION_ACTIVE;s.enemy_sounds_enabled=1;
 g->custom.count=1;SsaScriptActor *a=&g->spawn.actors[g->custom.first_slot];a->entity.type=0xd3;a->owned=1;
 SsaCoopEnemySounds cue={0},empty={0};cue.count=1;cue.cues[0]=(SsaCoopEnemySound){0,0x3d,0,{1,2,3},0};
 enemy_sounds_tick(&s,&cue);assert(requests[0x3d]==1 && !s.enemy_sounds_error && s.enemy_sounds_emitted==1);
 enemy_sounds_tick(&s,&empty);enemy_sounds_tick(&s,&empty);assert(requests[0x3d]==1);
 assert(ssa_coop_session_enemy_sounds_set(&s,1,0,0)==1);enemy_sounds_tick(&s,&empty);assert(requests[0x3d]==1);
 assert(ssa_coop_session_enemy_sounds_set(&s,1,0,1)==1);enemy_sounds_tick(&s,&empty);assert(requests[0x3d]==2 && !s.enemy_sounds_resume);
 enemy_sounds_tick(&s,&empty);assert(requests[0x3d]==2);
 assert(ssa_coop_session_enemy_sounds_set(&s,1,0,1)==1);enemy_sounds_tick(&s,&empty);assert(requests[0x3d]==2); /* idempotent enable */
 cue.cues[0].stop=1;enemy_sounds_tick(&s,&cue);assert(!s.enemy_sound_loops[0] && stops[0x3d]);
 for(unsigned ce=0;ce<2;++ce){unsigned song=ce?0x4e:0x3a,slot=g->custom.first_slot,edge=ce?1600:4096;
  a->entity.type=ce?0xce:0xcd;a->activation.state=1;g->enemies.active[slot]=g->game.owned_cd[slot].active=1;
  SsaEnemyNavigation *nav=ce?&g->enemies.navigation[slot]:&g->game.owned_cd[slot].navigation;nav->phase=2;nav->distance=(uint16_t)edge;
  enemy_sounds_tick(&s,&empty);assert(!requests[song]);nav->distance=(uint16_t)(edge-1);
  enemy_sounds_tick(&s,&empty);assert(requests[song]==1);nav->distance=(uint16_t)edge;
  enemy_sounds_tick(&s,&empty);assert(requests[song]==2);nav->distance=(uint16_t)(edge+1);
  enemy_sounds_tick(&s,&empty);assert(requests[song]==2 && stops[song]==1);
  nav->distance=(uint16_t)(edge-1);enemy_sounds_tick(&s,&empty);assert(requests[song]==3);
  a->activation.state=(uint8_t)(ce?3:2);enemy_sounds_tick(&s,&empty);assert(requests[song]==3 && stops[song]==2);
 }
 a->entity.type=0xd3;a->activation.state=1;cue.cues[0].stop=0;enemy_sounds_tick(&s,&cue);
 unsigned moved=moves;g->coop_actor_retired[0]=1;a->entity.type=0x67;enemy_sounds_tick(&s,&empty);assert(moves==moved && !s.enemy_sound_loops[0]);
 enemy_sounds_tick(&s,&empty);assert(moves==moved); /* Reused projectile never moves old tails. */
 empty.error=1;enemy_sounds_tick(&s,&empty);assert(s.enemy_sounds_error && !g->error_line && stops[SSA_AUDIO_SONGS]>=128);
 assert(ssa_coop_session_enemy_sounds_set(&s,1,0,1)==-1);free(music);
}
static void original_contract(SsaNativeGame *g){
 memset(g,0,sizeof *g);g->coop_original=1;original_sources=1;
 CoopMusic *music=calloc(1,sizeof *music);assert(music);SsaCoopSession s={0};s.game=g;s.music=music;s.enemy_sounds_enabled=1;
 SsaScriptActor *a=&g->spawn.actors[99];a->owned=1;a->entity.type=0xd3;
 SsaCoopEnemySounds b={0};g->coop_enemy_sounds=&b;g->coop_original_actor_generation[99]=1;
 ssa_coop_enemy_sound(g,&a->entity,0x3d,0);g->coop_original_actor_generation[99]=2;
 ssa_coop_enemy_sound(g,&a->entity,0x3d,0);g->coop_enemy_sounds=NULL;
 assert(b.count==2 && !b.error && b.cues[0].generation==1 && b.cues[1].generation==2);
 enemy_sounds_tick(&s,&b);assert(!s.enemy_sounds_error && s.enemy_sound_generations[99]==2 && retired==2);
 assert(played_source==UINT64_C(0xF353430000000000)+299);
 memset(&b,0,sizeof b);g->coop_original_actor_generation[99]=3;a->owned=0;
 enemy_sounds_tick(&s,&b);assert(retired==3 && !s.enemy_sound_loops[99] && !s.enemy_sounds_error);free(music);
}
int main(void){SsaNativeGame *g=calloc(1,sizeof *g);SsaCoopEnemySounds b={0};assert(g);
 g->custom.first_slot=16;g->custom.count=64;g->coop_enemy_sounds=&b;
 for(unsigned i=0;i<64;++i){SsaScriptActor *a=&g->spawn.actors[16+i];a->owned=1;a->entity.type=0xcf;
  a->entity.body.x=(int32_t)i*65536;a->entity.body.y=INT32_MIN;a->entity.body.z=INT32_MAX;a->entity.body.height=65536;}
 for(unsigned i=0;i<256;++i){ssa_coop_enemy_sound(g,&g->spawn.actors[16+i%64].entity,0x3d,i%2);assert(b.count==i+1 && !b.error);}
 for(unsigned i=0;i<256;++i)assert(b.cues[i].actor==i%64 && b.cues[i].point.x==(int32_t)(i%64)*65536 && b.cues[i].point.y==INT32_MIN && b.cues[i].point.z==INT32_MAX);
 SsaCoopEnemySounds saved=b;ssa_coop_enemy_sound(g,&g->spawn.actors[16].entity,0x3d,0);assert(b.error && b.count==256);b.error=0;assert(!memcmp(&b,&saved,sizeof b));
 for(unsigned test=0;test<10;++test){memset(&b,0,sizeof b);SsaEntity *e=&g->spawn.actors[16].entity;unsigned song=0x3d,stop=0;
  if(test==0)e=NULL;
  if(test==1)e=&g->players[0].entity;
  if(test==2)song=SSA_AUDIO_SONGS;
  if(test==3)stop=2;
  if(test==4)b.count=UINT32_MAX;
  if(test==5)g->custom.count=65;
  if(test==6)g->custom.first_slot=101;
  if(test==7)g->spawn.actors[16].owned=0;
  if(test==8)g->coop_actor_retired[0]=1;
  if(test==9)e->type=0x67;
  ssa_coop_enemy_sound(g,e,song,stop);assert(b.error);g->custom.count=64;g->custom.first_slot=16;g->spawn.actors[16].owned=1;g->coop_actor_retired[0]=0;g->spawn.actors[16].entity.type=0xcf;
 }
 memset(&b,0,sizeof b);SsaEntity *e=&g->spawn.actors[16].entity;e->type=0xcd;ssa_coop_enemy_sound(g,e,0x3a,0);e->type=0xce;ssa_coop_enemy_sound(g,e,0x4e,1);assert(!b.count && !b.error);
 e->body.z=INT32_MIN;e->body.height=0;assert(ssa_coop_enemy_sound_point(e).z==INT32_MIN);
 e->body.height=-65536;assert(ssa_coop_enemy_sound_point(e).z==INT32_MIN);
 e->body.z=0;e->body.height=65536;assert(ssa_coop_enemy_sound_point(e).z==32768);
 g->coop_enemy_sounds=NULL;ssa_coop_enemy_sound(g,NULL,0,0);ssa_coop_enemy_sound(NULL,NULL,0,0);source_contract(g);original_contract(g);free(g);
 puts("PASS enemy sound capture:256 copied slots, overflow,10 invalid cases, native-loop suppression, height clamp, disabled/null; source drops/re-enable, CD/CE hysteresis, retirement/reuse and isolated failure");return 0;}
