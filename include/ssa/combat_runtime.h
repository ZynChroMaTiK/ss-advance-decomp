#include "ssa/player_limits.h"
#ifndef SSA_COMBAT_RUNTIME_H
#define SSA_COMBAT_RUNTIME_H
#include "ssa/combat_damage.h"
#include "ssa/combat_explosion.h"
#include "ssa/combat_rewards.h"
#include "ssa/enemy_cd_runtime.h"

/* Presentation-only combat telemetry, excluded from checked digests. */
typedef struct SsaCombatMilestones {
    uint32_t prion_kills,chainsaw_bosses,cannon_gunrillas,strike_kamikazes,rocket_crabs;
    /* strike_kamikazes counts successful applications, without requiring a kill. */
    uint32_t enemy_kills[12]; /* Personal lethal hits, including owned Prion/Time Strike. */
} SsaCombatMilestones;
typedef struct SsaCombatRuntime {
    SsaCombatMilestones milestones[SSA_MAX_PLAYERS];
    SsaScriptSpawn *spawn;
    SsaEntity *reserved[100];
    SsaPlayerRuntime *players[SSA_MAX_PLAYERS];
    SsaCombatDamage *damage;
    uint32_t *score;
    SsaCombatExplosion explosion;
    unsigned reserved_count, player_count, updating;
    unsigned boss_projectile_immunity; /* PC: D7/D8 ignore only their own projectile hits/blasts. */
    unsigned prion_balance; /* PC: current-health boost and enemy-target pursuit/ranged policy. */
    unsigned arena_authority; /* UDP ordered simulation applies PvP damage locally. */
    unsigned coop_campaign; /* Private campaign damage/blasts; no network authority. */
    unsigned coop_original; /* Allows native ROM pickup scripts in co-op. */
    unsigned coop_friendly_fire; /* Boolean, default0. Self-damage always uses original rules. */
    uint8_t coop_enemy_sources[100]; /* Original shooter slot+1 for genuine enemy projectiles; survives shooter retirement. */
    uint8_t coop_enemy_types[100]; /* Shooter type at creation, including reused original slots. */
    uint8_t coop_strike_casters[100]; /* Private E3 Friendly-fire provenance; original owner/kill credit stays0. */
    uint32_t arena_hurt_flash[SSA_MAX_PLAYERS]; /* Remote hurt-cue gates; presentation only, not network state. */
    /* Borrowed private co-op candidate sink. Copy values only; never reenter or
     * mutate gameplay. NULL keeps low-level simulation quiet. No failure return. */
    void (*coop_damage_cue)(void *,unsigned,uint32_t,int32_t,int32_t,int32_t);
    void *coop_damage_context;
} SsaCombatRuntime;
typedef struct SsaCombatRuntimeOps {
    /* Only SOUND and NETWORK are forwarded; rewards update score natively.
     * Observe only: do not change/reenter world, actors, players or combat.
     * Storage remains stable, and earlier effects survive callback failure. */
    int (*event)(void *, const SsaCombatRuntime *, const SsaCombatDamageTarget *,
                 SsaCombatDamageEvent, uint32_t, uint32_t);
    void *context;
} SsaCombatRuntimeOps;
typedef struct SsaCombatCdOps {
    const SsaCombatRuntimeOps *combat;
    /* Animation and sound only. Contact/explosion damage is native. */
    int (*presentation)(void *, const SsaEnemyCd *, SsaEnemyCdEvent, SsaEntity *,
                         int32_t, int32_t, int32_t);
    void *context;
} SsaCombatCdOps;
/* Zero-init; caller retains all storage. reserved supplies original slot order,
 * copied here, as for enemy_queries. players is indexed by original player ID;
 * all must be registered reserved entities, count1..16. damage.player_count must
 * agree; damage.local_player selects local movement flags at every hit.
 * Targets are these players or owned actors, including adopted map slots;
 * other external reserved bodies may
 * participate in ordering but have no health projection in this adapter.
 * Init/free outside updates, free before script_spawn/players/world teardown.
 * No allocation or outer dispatcher is provided. All functions return0/-1,
 * except cd_step also returns1 for released actor. */
int ssa_combat_runtime_init(SsaCombatRuntime *, SsaScriptSpawn *,
    SsaEntity *const *reserved, size_t reserved_count,
    SsaPlayerRuntime *const *players, unsigned player_count,
    SsaCombatDamage *, uint32_t *score);
int ssa_combat_runtime_free(SsaCombatRuntime *);
/* Advance remote arena hurt-cue gates once after the native palette update,
 * using its resulting byte counter. Preserves the observer's palette request.
 * Non-arena callers need no update. Returns0/-1; outside combat updates. */
int ssa_combat_runtime_hurt_step(SsaCombatRuntime *, unsigned palette_counter);
/* source and source_owner explicitly supply original damage globals. They are
 * restored afterward, including errors. NULL target is the original no-op.
 * Enemy health/flags change now; AI handles death/group release on its update.
 * Player inventory.health is canonical, entity_health is synchronized even on
 * error. Player movement flags are distinct and never copied from body flags. */
/* Private coop_campaign mode requires1..16 players and excludes arena flags.
 * Direct hits accept registered original enemies and players, with registered
 * sources/owners. Genuine enemy66/67/6B provenance admits the original stable
 * shooter address after removal/reuse, with no player credit. Player-owned cannon
 * contacts also accept owned65/66/67/69/6B projectile
 * targets, retaining original health/penetration without enemy rewards.
 * Apply original campaign rules per victim and shared rewards;
 * keep observer presentation/frag state untouched and emit no ordinary sound/
 * network event. Optional borrowed coop_damage_cue copies eligible hurt values;
 * its presentation gate and failures never affect committed damage.
 * Player-sourced teammate hits are successful no-ops unless coop_friendly_fire
 * is1; self-hits retain original rules. Attribution uses registered source/owner
 * identity, never the render observer. Blasts require origin==source and a full
 * read-only hit plan including protected teammates. Per-target
 * single-player math avoids compounding the0x67 reduction across teammates.
 * No new death/respawn lifecycle or attack dispatcher is provided. */
int ssa_combat_runtime_damage(SsaCombatRuntime *, SsaEntity *target,
    const SsaEntity *source, const SsaEntity *source_owner, uint32_t amount,
    const SsaCombatRuntimeOps *);
int ssa_combat_runtime_explode(SsaCombatRuntime *, SsaEntity *origin,
    const SsaEntity *source, const SsaEntity *source_owner,
    uint32_t radius_squared, uint32_t amount, int include_players,
    const SsaCombatRuntimeOps *);
/* Native CD controller with actual contact/radial damage, ordered target pool
 * and score reward. Pass enemy_queries.ops for native navigation. Damage's
 * frame counter, credit and difficulty remain explicit caller-owned inputs.
 * Audio, animation playback and multiplayer packet delivery remain callbacks. */
int ssa_combat_cd_step(SsaCombatRuntime *, SsaEnemyCdRuntime *,
    const SsaEnemyCdFrame *, const SsaEnemyNavigationOps *, const SsaCombatCdOps *);
#endif
