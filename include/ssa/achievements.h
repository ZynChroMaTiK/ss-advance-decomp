#ifndef SSA_ACHIEVEMENTS_H
#define SSA_ACHIEVEMENTS_H
#include <stdint.h>
#include <stddef.h>
/* Local profile observations only. Never part of simulation, saves or wires. */
enum {SSA_ACH_SOLO,SSA_ACH_COOP,SSA_ACH_DEATHMATCH};
/* Retired counter slots remain serialized in SSACHV01/02/03/04 profiles. */
enum {SSA_ACH_KILLS,SSA_ACH_LEGACY_SHOTS,SSA_ACH_LEGACY_DEATHS,SSA_ACH_LEGACY_LEVELS,SSA_ACH_COOP_LEVELS,
      SSA_ACH_FRAGS,SSA_ACH_WINS,SSA_ACH_COUNTERS};
/* Stable saved bit positions. Retired IDs must never be reused. */
enum {SSA_ACH_THOUSAND=2,
      SSA_ACH_BESTIARY=3,
      SSA_ACH_COMPANY=6,
      SSA_ACH_FIRST_FRAG=7,
      SSA_ACH_FIRST_WIN=8,
      SSA_ACH_TEN_WINS=9,
      SSA_ACH_DUAL=14,
      SSA_ACH_ARSENAL=15,
      SSA_ACH_PARTICIPATION=25, /* Retired zero-frag award; preserve its saved bit. */
      SSA_ACH_PARTY_ONE=27, /* Retired solo co-op award; preserve its saved bit. */
      SSA_ACH_EGYPT=28,SSA_ACH_ROME=29,
      SSA_ACH_SPHINX=30,SSA_ACH_WOLFIATOR=31, /* Retired boss awards; preserve saved bits. */
      SSA_ACH_PAR_LEVELS=32,
      SSA_ACH_BARRIER=33,SSA_ACH_SOFTLOCK=34,SSA_ACH_BOSS_PRION=35,SSA_ACH_XM=36,SSA_ACH_BLANK=37,
      SSA_ACH_PRION_KILL=38,SSA_ACH_CHAINSAW_BOSS=39,SSA_ACH_CANNON_GUNRILLAS=40,
      SSA_ACH_TOMMY_WINDOW=41,SSA_ACH_SHIRTLESS=42,SSA_ACH_WASTE_TIME=43,
      SSA_ACH_WEREBULL_PRION=44,SSA_ACH_ROCKET_CRAB=45,
      SSA_ACH_ID_LIMIT=46,SSA_ACH_COUNT=24,SSA_ACH_BYTES=64};
typedef struct SsaAchievements {
    uint64_t unlocked;
    uint32_t counters[SSA_ACH_COUNTERS];
    uint16_t base_levels,enemy_types,par_levels;
    uint32_t time_strike_blanks; /* V3 extension; never reuse retired counters. */
    uint16_t cannon_gunrillas,mental_levels; /* V4 extension, base Mental completion mask. */
} SsaAchievements;
typedef struct SsaAchievementDefinition {
    const char *name,*description,*modes;
    unsigned id,target;
    int counter; /* -1 event, -2 base levels, -3 enemy types, -4 par levels, -5 empty Time Strikes, -6 cannon Gunrillas. */
    unsigned hidden;
    unsigned mask; /* Required bits for masked progress; zero otherwise. */
} SsaAchievementDefinition;
/* Cumulative world counters are sampled before/after successful ticks. A new
 * attempt starts with a baseline, never awards an old world's statistics.
 * generation identifies a frontend session; co-op respawn network generations
 * must not reset an attempt. Map changes and retry tick resets start baselines. */
typedef struct SsaAchievementSample {
    uint32_t generation,tick,kills[12],frags; /* Co-op kills must be local-player totals, never team totals. */
    uint32_t elapsed,par_seconds; /* Full map time in 60 Hz ticks, original target. */
    unsigned mode,map,players,base_campaign,complete,won,eligible,dual,weapons;
    unsigned alive; /* Completion eligibility only; no health/armor statistic. */
    uint32_t boss_infections,werebull_infections; /* Successful local-shooter infections, not team totals. */
    unsigned strike_firing,strike_empty;
    int32_t x,y,z,vz; /* Local body, 16.16 coordinates; no camera/renderer dependence. */
    int sector;
    unsigned position_valid,barrier_raised;
    unsigned normal_or_higher; /* Live admitted difficulty, in either balance mode. */
    uint32_t prion_kills,chainsaw_bosses,cannon_gunrillas,strike_kamikazes,tommygun_pickups,rocket_crabs;
    unsigned mental_difficulty,tommy_wall_open;
} SsaAchievementSample;
typedef struct SsaAchievementTracker {
    SsaAchievementSample previous;
    uint32_t active_ticks;
    unsigned active,complete,disqualified,par_disqualified;
    unsigned jump_route;
    unsigned barrier_seen; /* First Herkat sector74 visit ends this attempt's route. */
    unsigned mental_disqualified,tommy_window,tommy_cancelled;
} SsaAchievementTracker;
/* Catalogue rows are dense; IDs are the original sparse saved bit positions. */
const SsaAchievementDefinition *ssa_achievement_at(unsigned row);
const SsaAchievementDefinition *ssa_achievement_definition(unsigned id);
uint64_t ssa_achievement_mask(void);
unsigned ssa_achievement_concealed(const SsaAchievements *,unsigned);
uint64_t ssa_achievements_event(SsaAchievements *,unsigned);
unsigned ssa_achievement_progress(const SsaAchievements *,unsigned);
unsigned ssa_achievement_count(const SsaAchievements *);
unsigned ssa_achievement_shirtless_unlocked(const SsaAchievements *);
/* Derive milestones from recorded achievement progress, including newly added
 * awards. Returns newly unlocked bits; never imports campaign save progress. */
uint64_t ssa_achievements_refresh(SsaAchievements *);
/* Returns newly unlocked bits. Same-tick repeats are harmless. */
uint64_t ssa_achievements_observe(SsaAchievements *,SsaAchievementTracker *,const SsaAchievementSample *);
void ssa_achievements_merge(SsaAchievements *,const SsaAchievements *,const SsaAchievements *);
int ssa_achievements_encode(const SsaAchievements *,void *,size_t);
int ssa_achievements_decode(SsaAchievements *,const void *,size_t);
#endif
