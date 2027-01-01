#ifndef SSA_COOP_PREVIEW_H
#define SSA_COOP_PREVIEW_H
#include "ssa/campaign_preview.h"
#include "ssa/music_replacements.h"
/* Co-op admission descriptor, consumed by the separate checked session owner.
 * Owns an unchanged campaign plus explicit, canonical player starts per map and
 * optional immutable SSASFX01 and SSAXMR01 replacement banks.
 * Zero-init/free; rejection/cancellation never publishes partial ownership. */
typedef struct SsaCoopPreview {
    SsaCampaignPreview campaign;
    SsaSoundBank sound_replacements;
    SsaMusicReplacements music_replacements;
    SsaSpawnMarker starts[SSA_CAMPAIGN_PREVIEW_MAPS][SSA_MAX_PLAYERS];
    unsigned player_count,loaded,start_map,rules,rules_set;
    unsigned difficulty,difficulty_set; /* Legacy descriptors use Normal (1). */
    unsigned balance_revision; /* 0 original,1 SSACSP05/COR03,2 SSACSP06/COR04,3 SSACSP07/COR05 (initial blast),4 SSACSP08/COR06 (sized blast),5 SSACSP09/COR07 (SE1 kamikaze),6 SSACSP10/COR08 (sized werebull push),7 SSACSP11/COR09 (stronger kicks,30HP kamikazes),8 SSACSP12/COR10 (shotgun knockback),9 SSACSP13/COR11 (stationary kamikaze deaths). */
    unsigned original; /* SSACOR01/02: original ROM maps and script interpreter. */
    unsigned original_rescue; /* COR14=1 rescue; COR15=2 fight door; COR16=3 arrival effect/opposite door. */
    uint8_t identity[32];
    uint8_t launch_hashes[3][32]; /* Immutable campaign/sound/music components. */
} SsaCoopPreview;
int ssa_coop_preview_load(SsaCoopPreview *,const void *,size_t);
int ssa_coop_preview_load_controlled(SsaCoopPreview *,const void *,size_t,const SsaLoadControl *);
void ssa_coop_preview_free(SsaCoopPreview *);
/* Make a private co-op launch from an already admitted loaded campaign.
 * Deterministic starts retain slot0 and all existing clearance requirements.
 * Returns0 when the authored starting area cannot hold this roster, -1 for
 * invalid/cancelled/allocation failure,1 with owned bytes. Outputs are atomic.
 * SSACSP02 binds the host's initial map into the existing content identity;
 * no lobby/checked wire format changes. SSACSP01 remains accepted unchanged. */
int ssa_coop_preview_prepare(const SsaCampaignPreview *,const SsaSoundBank *,const SsaMusicReplacements *,
    unsigned players,unsigned start_map,uint8_t **,size_t *,const SsaLoadControl *);
/* New SSACOR16 binds the local ROM, canonical starts, host rules and starting map,
 * plus the Slave Compound arrival policy. COR01..15 retain their old meanings.
 * In COR14..16 the packed word holds rules[0:15], difficulty[16:23], balance[24:30]
 * and explicit-difficulty[31]. An implicit difficulty is Normal with zero bits.
 * Uses the original maps/script VM, without importing or transferring maps.
 * Supports all twelve campaign levels and 1..16 players; atomic owned output.
 * Returns 1 on success, 0 for insufficient safe starts, -1 on failure/cancel. */
int ssa_coop_preview_original(const uint8_t *rom,size_t rom_size,unsigned players,
    uint8_t **package,size_t *size,const SsaLoadControl *);
/* Resolve the host's map using a small value-only identity calculation. Pass
 * NULL package/size to probe; request bytes only for the matching candidate. */
int ssa_coop_preview_launch(const SsaCoopPreview *,unsigned start_map,uint8_t identity[32],uint8_t **package,size_t *size);
/* SSACSP03 binds the four host game-rule bits as well as the starting map. */
int ssa_coop_preview_launch_rules(const SsaCoopPreview *,unsigned start_map,unsigned rules,uint8_t identity[32],uint8_t **package,size_t *size);
/* SSACSP04/SSACOR02 bind difficulty (0..2) with the host's map and rules.
 * Classic revision15 uses SSACSP19/SSACOR20 for Hermit Crabuloid rocket reactions.
 * SSACSP18/SSACOR19 retain revision14 and the same boss drain. Rescue descriptors
 * carry the revision in their existing packed field.
 * Classic revision11 uses SSACSP15/SSACOR13 (also carried by new COR14) with Classic-only boss Prion
 * infection, SE1 difficulty0..5 and
 * tuned horizontal shotgun knockback, stronger werebull hits and30HP kamikazes with
 * doubled mutual blast damage. SSACSP14/COR12 retain revision10 boss immunity;
 * SSACSP13/COR11 retain revision9 shotgun tuning. SSACSP11/COR09 retain revision7 without shotgun
 * knockback. SSACSP10/COR08 retain revision6 tuning. SSACSP09/COR07
 * retain revision5 werebull impulses. SSACSP08/SSACOR06
 * retain revision4 kamikazes. SSACSP07/SSACOR05 retain revision3 blasts;
 * SSACSP06/SSACOR04 retain revision2 without blasts.
 * SSACSP05/SSACOR03 retain the legacy alternate difficulty0..2. Existing packages
 * preserve their admitted revision when changing map/rules/roster/difficulty.
 * Older launch/roster APIs preserve an explicit difficulty when present;
 * legacy inputs retain the old launch behavior and implicit Normal. */
int ssa_coop_preview_launch_settings(const SsaCoopPreview *,unsigned start_map,unsigned rules,unsigned difficulty,
    uint8_t identity[32],uint8_t **package,size_t *size);
/* Compatibility probe: explicitly select an existing alternate revision.
 * Ordinary host choices use launch_settings; guests may match older hosts.
 * Requires the alternate rule and a supported revision, without mutating the input. */
int ssa_coop_preview_launch_revision(const SsaCoopPreview *,unsigned start_map,unsigned rules,unsigned difficulty,unsigned revision,
    uint8_t identity[32],uint8_t **package,size_t *size);
/* Seal a connected subset of an admitted lobby roster, retaining host slot0.
 * Selected starts retain their order on every map. Campaign, banks, start map
 * rules and difficulty remain unchanged; the package binds the new roster. */
int ssa_coop_preview_roster(const SsaCoopPreview *,unsigned roster,uint8_t identity[32],uint8_t **package,size_t *size);
/* Builds an independent frozen world at one map, without changing campaign
 * progress, binding an active game or creating a checkpoint. ROM stays borrowed. */
int ssa_coop_preview_build_entry(const SsaCoopPreview *,unsigned map,unsigned observer,
                                SsaNativeGame *,const uint8_t *,size_t);
/* Private traversal probe, NOT campaign simulation or a network command.
 * Keys are only original forward/back/strafe/turn bits (0x3f0). All slots must
 * be supplied in canonical order, with bounded yaw [-32768,32767] and booleans.
 * Dry maps without actors, movers, switches, teleports or events only. Existing
 * scenery collision, native movement/jump, body animation and artwork clocks
 * run; combat, audio, inventory, exits and campaign clocks do not.
 * expected_tick must equal frame_game.counter; UINT32_MAX cannot advance.
 * Returns 1 advanced one 60Hz step, 0 paused (no changes), -1 rejected/error.
 * Preflight rejection changes nothing. An unexpected native failure poisons the
 * entry through error_line: free/rebuild it, never retry a partially run step.
 * Ordinary tick/carry/checkpoint/reload guards remain in force. */
typedef struct SsaCoopMoveCommand {
    uint32_t keys;
    int32_t yaw_delta;
    unsigned jump_down,controls_enabled;
    unsigned weapon; /* 0=no selection,1..10=original ID; private traversal only. */
    unsigned fire_held,fire_pressed; /* Booleans; original attack bit1, weapons1..10. */
    int32_t pitch_delta;
    unsigned free_aim,reload_pressed,variant; /* SSACMD02; old zero-valued rows retain SSACMD01. */
} SsaCoopMoveCommand;
int ssa_coop_preview_move(SsaNativeGame *,uint32_t expected_tick,
                          const SsaCoopMoveCommand *,unsigned count);
/* Extended private traversal: also advance existing one-shot region/dependency
 * events and per-player teleports before movement. Any living player can arm a
 * region; event ordering/delays remain original. Occupied arrivals wait, with
 * canonical slot priority and independent 30-active-tick teleport cooldowns.
 * Adds original Use key bit0x10000 with per-player interaction/view gating and
 * shared one-shot switches. Admits lifts with full headroom and original doors
 * (including profile-specific stay-open rules). Preserve native phase order.
 * Also applies original closing-door/void hazards and campaign lava damage.
 * A fatal tick completes the whole batch and returns SSA_COOP_TRAVERSE_FATAL;
 * subsequent calls reject without mutation. Explicit free/rebuild is required:
 * no death animation or automatic respawn is inferred. Original health/armor/
 * ammo pickups use shared first-eligible canonical contact and existing sector/
 * event/switch/delay activation. Nine original weapon pickups also run passive
 * acquisition/equip timing, with at most ten outstanding
 * pickups plus pending requests per player. Original CD..D8 enemies run
 * after players, before movers, in authored actor order: nearest living teammate
 * at1/256-unit XY precision, lowest slot on ties, original controllers/contact/blast damage and
 * corpse removal. CE contact knockback targets the actual blocked teammate;
 * its impulse is consumed by that player's next active movement phase.
 * Existing afterKills conditions count defeated authored enemies
 * once per slot, including uncredited deaths, at the next active control phase.
 * Counts persist through corpse removal and reset on explicit entry retry.
 * Original Ankh pickup is shared and its completion flag is observed at the
 * next active control phase. D7/D8 require two bounded authored reinforcement
 * groups: original summon phases arm existing one-shot encounters; all authored
 * conditions and spawn clearance still apply. Repeated phases never respawn
 * defeated members. Unbound bosses and pickup respawn remain excluded.
 * Unsafe lifts, audio and progression remain
 * outside the probe. Explicit retry is provided by the separate session owner. Same
 * batch/failure/pause contract as move(). */
/* Nonzero weapon selections are applied before movement in canonical order.
 * Unowned/empty or disabled/view-blocked choices are no-ops. IDs above10 reject
 * the entire batch. An accepted choice activates passive weapon phases for the
 * team until explicit retry, including maps with no weapon pickups. Pause does
 * not consume/latch choices; no input queue or network protocol is implied. */
enum { SSA_COOP_TRAVERSE_FATAL=2 };
int ssa_coop_preview_traverse(SsaNativeGame *,uint32_t expected_tick,
                              const SsaCoopMoveCommand *,unsigned count);
/* Original weapons1..10 execute in canonical order at the existing weapon phase,
 * after enemies/movers/pickups, then all weapon animations tick. Explicit held/
 * pressed fire uses campaign rules and the friendly-fire setting. Reject fire
 * with invalid weapon IDs before any batch mutation. Stored
 * attacks require a previously admitted fire command for that canonical slot.
 * Controls-disabled input is discarded; pause/rejection never latches it.
 * Dead shooters skip attack execution; the remaining batch still finishes before
 * the fatal boundary. Quiet impact/particle/sound callbacks: no weapon SFX or
 * particle allocation yet. Original65 rockets/67 cannonballs use the mutable-pool
 * enemy/projectile phase starting on the next tick. Retired authored identities
 * survive slot reuse. Cannon flight/rolling/bounces/penetration remain native.
 * Bomb8 uses the original enemy-only sector-reject blast, without allocating a
 * projectile or latching projectile scheduling. Its presentation request is quiet.
 * Time Strike9 uses original E3 falling cadence and uncredited enemy kills.
 * Prion7 uses native69 conversion and E2 attachment. Its first enabled intent
 * latches the native nearest-hostile3D policy, converted double update/animation,
 * drain and health boost for the attempt. Converted enemies are not teammates;
 * they can attack living players or other original enemies. This only admits
 * the admitted original CD..D6 controllers, with uncredited enemy combat.
 * Authored ranged enemies enable mutable-pool scheduling from the first active
 * tick. Native66/67/6A/6B shots keep zero player owner/weapon and stable shooter
 * addresses, including after shooter retirement/reuse. Private provenance
 * validates those addresses without creating player rewards or Friendly fire.
 * A private caster table supplies Time Strike self/Friendly-fire policy without replacing its
 * original target attachment or zero owner. No network input or launch UI. */
#endif
