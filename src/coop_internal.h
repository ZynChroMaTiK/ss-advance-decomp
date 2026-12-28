#ifndef SSA_COOP_INTERNAL_H
#define SSA_COOP_INTERNAL_H
#include "ssa/native_game.h"
static inline unsigned ssa_coop_actor_count(const SsaNativeGame *g){return g->coop_original?100:g->custom.count;}
static inline unsigned ssa_coop_actor_slot(const SsaNativeGame *g,unsigned i){return g->coop_original?i:g->custom.first_slot+i;}
static inline unsigned ssa_coop_actor_retired(const SsaNativeGame *g,unsigned i){return g->coop_original?
    (!g->spawn.actors[i].owned || g->projectiles.active[i]):g->coop_actor_retired[i];}
int ssa_coop_original_valid(const SsaNativeGame *);
int ssa_coop_original_actors_valid(const SsaNativeGame *);
int ssa_coop_original_queue(void *,unsigned);
void ssa_coop_alternate_before(SsaNativeGame *,unsigned player,unsigned reload,unsigned enabled);
void ssa_coop_alternate_after(SsaNativeGame *,unsigned player);
void ssa_coop_alternate_select(SsaNativeGame *,unsigned player,unsigned weapon,unsigned variant);
void ssa_coop_alternate_shot(SsaNativeGame *,const SsaWeaponRuntime *);
/* Values captured at the original player camera phase; publish only after a
 * successful living traversal tick. No entity pointers or external callbacks. */
typedef struct SsaCoopFootsteps {
    unsigned song[SSA_MAX_PLAYERS];
    int32_t x[SSA_MAX_PLAYERS],y[SSA_MAX_PLAYERS],z[SSA_MAX_PLAYERS];
} SsaCoopFootsteps;
enum { SSA_COOP_PLAYER_SOUND_CAPACITY=256 };
typedef struct SsaCoopPlayerSound {unsigned player,song,stop;SsaAudioPoint point;} SsaCoopPlayerSound;
typedef struct SsaCoopPlayerSounds {
    unsigned count,error;
    SsaCoopPlayerSound cues[SSA_COOP_PLAYER_SOUND_CAPACITY];
} SsaCoopPlayerSounds;
/* Presentation-only value capture: overflow latches a consumer error, never a
 * gameplay error. No entity pointer survives this call. NULL capture is quiet. */
void ssa_coop_player_sound(SsaNativeGame *,unsigned player,unsigned song,unsigned stop);
enum { SSA_COOP_ENEMY_SOUND_CAPACITY=256 };
typedef struct SsaCoopEnemySound {unsigned actor,song,stop;SsaAudioPoint point;uint32_t generation;} SsaCoopEnemySound;
typedef struct SsaCoopEnemySounds {
    unsigned count,error,music;
    SsaCoopEnemySound cues[SSA_COOP_ENEMY_SOUND_CAPACITY];
} SsaCoopEnemySounds;
void ssa_coop_enemy_sound(SsaNativeGame *,const SsaEntity *,unsigned song,unsigned stop);
SsaAudioPoint ssa_coop_enemy_sound_point(const SsaEntity *);
/* At most one stop callback per mover, followed by the native end-frame sync. */
enum { SSA_COOP_MOVER_SOUND_CAPACITY=26 };
typedef struct SsaCoopMoverSound {uint32_t active;SsaAudioPoint points[25];} SsaCoopMoverSound;
typedef struct SsaCoopMoverSounds {
    unsigned count,error,movers;
    SsaCoopMoverSound snapshots[SSA_COOP_MOVER_SOUND_CAPACITY];
} SsaCoopMoverSounds;
int ssa_coop_mover_sound(void *,unsigned song);
void ssa_coop_mover_sound_capture(SsaNativeGame *);
enum { SSA_COOP_DAMAGE_SOUND_CAPACITY=256 };
typedef struct SsaCoopDamageCue {unsigned player;uint32_t value;SsaAudioPoint point;} SsaCoopDamageCue;
typedef struct SsaCoopDamageSounds {
    unsigned count,error,players;
    SsaCoopDamageCue cues[SSA_COOP_DAMAGE_SOUND_CAPACITY];
} SsaCoopDamageSounds;
void ssa_coop_damage_cue(void *,unsigned,uint32_t,int32_t,int32_t,int32_t);
void ssa_coop_damage_sound(SsaNativeGame *,unsigned,uint32_t);
enum { SSA_COOP_EFFECT_SOUND_CAPACITY=256 };
typedef struct SsaCoopEffectCue {unsigned song;SsaAudioPoint point;} SsaCoopEffectCue;
typedef struct SsaCoopParticleCue {unsigned id;SsaAudioPoint point;} SsaCoopParticleCue;
typedef struct SsaCoopEffectSounds {
    unsigned count,error;
    SsaWeaponImpactState impact;
    SsaCoopEffectCue cues[SSA_COOP_EFFECT_SOUND_CAPACITY];
    /* Capture all particles, including silent muzzle flashes and trails.
     * Cosmetic overflow must not cancel audio or alter the gameplay pool. */
    unsigned particle_count,dropped,notice,notice_y;
    SsaCoopParticleCue particles[SSA_ACTOR_EFFECT_LIMIT];
} SsaCoopEffectSounds;
void ssa_coop_effect_sound(SsaNativeGame *,unsigned,int32_t,int32_t,int32_t);
void ssa_coop_effect_particle(SsaNativeGame *,unsigned,int32_t,int32_t,int32_t);
void ssa_coop_effect_impact(SsaNativeGame *,const SsaWeaponRuntime *,const SsaWeaponHit *);
/* Bosses additionally require a bounded authored phase binding. */
static inline int ssa_coop_enemy_type(unsigned type){return type>=0xcd && type<=0xd8;}
static inline int ssa_coop_enemy_ranged(unsigned type){return type==0xcf || (type>=0xd1 && type<=0xd4) || (type>=0xd6 && type<=0xd8);}
static inline unsigned ssa_coop_enemy_corpse(unsigned type){return type>=0xd7?7:type==0xcd?2:type==0xd5?6:(type==0xce || type==0xd0)?3:4;}
struct SsaCoopMoveCommand;
int ssa_coop_traverse_footsteps(SsaNativeGame *,uint32_t,const struct SsaCoopMoveCommand *,unsigned,SsaCoopFootsteps *);
/* Internal phase only: caller has validated the complete traversal batch and
 * supported content, owns game.updating, and has excluded paused updates. */
int ssa_coop_controls_tick(SsaNativeGame *);
int ssa_coop_boss_valid(const SsaNativeGame *);
int ssa_coop_lifecycle_valid(const SsaNativeGame *,unsigned);
int ssa_coop_death_tick(SsaNativeGame *,unsigned);
int ssa_coop_pickups_valid(const SsaNativeGame *,unsigned controls);
int ssa_coop_pickups_tick(SsaNativeGame *,unsigned animation);
int ssa_coop_prion_policy_valid(const SsaNativeGame *);
int ssa_coop_conversion_valid(const SsaNativeGame *,const SsaScriptActor *);
int ssa_coop_cd_valid(const SsaNativeGame *,unsigned slot);
int ssa_coop_melee_valid(const SsaNativeGame *,unsigned slot);
int ssa_coop_melee_step(SsaNativeGame *,unsigned slot,SsaEntity *,const SsaEnemyCdFrame *);
int ssa_coop_enemies_tick(SsaNativeGame *);
int ssa_coop_projectiles_valid(const SsaNativeGame *,unsigned controls);
int ssa_coop_projectile_step(SsaNativeGame *,unsigned slot);
int ssa_coop_projectiles_animate(SsaNativeGame *);
void ssa_coop_retire_actors(SsaNativeGame *);
int ssa_coop_weapons_valid(const SsaNativeGame *,unsigned selection,unsigned attacks);
void ssa_coop_weapons_select(SsaNativeGame *,const unsigned *);
int ssa_coop_weapons_tick(SsaNativeGame *,const struct SsaCoopMoveCommand *);
#endif
