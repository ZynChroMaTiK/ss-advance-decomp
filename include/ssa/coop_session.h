#ifndef SSA_COOP_SESSION_H
#define SSA_COOP_SESSION_H
#include "ssa/coop_preview.h"

/* Private owner for one admitted map attempt, NOT a playable/network mode.
 * Owns admitted campaign/starts and a stable-address game. Borrows immutable ROM
 * until close. Explicit linear advancement honors the existing inventoryCarry
 * policy. No saves, reload, automatic advancement or automatic respawn. */
typedef struct SsaCoopSession SsaCoopSession;
enum { SSA_COOP_SESSION_ACTIVE=1, SSA_COOP_SESSION_FATAL=2, SSA_COOP_SESSION_FAILED=3, SSA_COOP_SESSION_COMPLETE=4 };
typedef struct SsaCoopSessionInfo {
    uint32_t generation,tick;
    unsigned status,map,observer,players,friendly_fire,player_lifecycle;
    uint8_t identity[32];
} SsaCoopSessionInfo;
/* *out must be NULL. Copy/admit source and build before publication. Cancel or
 * failure returns -1 with *out unchanged. Callback may inspect but must not
 * mutate borrowed input/ROM/game or reenter mutators. Success returns 1. */
int ssa_coop_session_open(SsaCoopSession **out,const void *,size_t,
    unsigned map,unsigned observer,const uint8_t *rom,size_t,const SsaLoadControl *);
int ssa_coop_session_info(const SsaCoopSession *,SsaCoopSessionInfo *);
/* Initial host-selected map bound into the admitted package, or UINT_MAX. */
unsigned ssa_coop_session_initial_map(const SsaCoopSession *);
/* Agreed local rule change between active ticks (also allowed while paused).
 * Friendly fire defaults off; self-damage always retains original campaign rules.
 * Exact generation/tick required; enabled must be0/1. A changed rule increments
 * generation, preserving tick/world, so previously agreed commands become stale.
 * An unchanged rule succeeds without a generation change. Retry/advance preserve
 * the rule; fatal/failed/complete or busy sessions reject. No wire/UI setting yet. */
int ssa_coop_session_friendly_fire_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Opt into individual lifecycle at fresh tick0 only. Idempotent; first enable
 * increments generation. Surviving teammates continue, a total wipe is fatal.
 * Death uses original pose/camera and waits at301 active ticks. No automatic
 * respawn. Retry/advance retain enablement; old first-fatal probes remain default.
 * No wire/input/UI/save change. All mutators require external serialization. */
int ssa_coop_session_lifecycle_start(SsaCoopSession *,uint32_t generation,uint32_t tick);
/* Explicit canonical slot respawn: active/unpaused session, matching generation/
 * tick, death boundary reached and another living teammate. Custom campaigns
 * retain their authored start. Original campaigns search safe native walk paths
 * near the death location, then living canonical teammates, because original
 * scripts can permanently seal the entrance. Require100-unit headroom, clear
 * landing, safe floor and no mover/unvisited-trigger crossing. Return0 while
 * waiting/blocked (including failed search allocation), -1 on
 * invalid input,1 on success. No telefrag, displacement or pickup contact query.
 * Preserve current weapons/ammo, settle original pending acquisitions on a copy
 * and choose an owned usable weapon. Reset health100/both armor banks0 and original
 * spawn timer/pose; discard pending attacks. Preserve shared world/score/counters and
 * other players. Success increments generation, leaves tick unchanged. Native
 * execution failure poisons the session; it cannot be partially retried. */
int ssa_coop_session_respawn(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned player);
/* Borrow for drawing/inspection only; never free, move, tick or change bindings.
 * Invalidated ONLY by successful next-map advance/retry/close. Terminal completion
 * retains the final world for drawing. NULL while a mutation is active. */
SsaNativeGame *ssa_coop_session_game(SsaCoopSession *);
/* Read-only eligibility for the owned map's original completion mode. Sector
 * mode accepts any canonical teammate in its named exit; Ankh mode accepts
 * shared collection observed by the next active control phase. Require an
 * active, unpaused, error-free attempt with at least one tick and all teammates
 * alive. Invalid/busy/fatal attempts return0. Does not latch, advance, freeze,
 * reward, carry or publish a completion/network/save event. */
int ssa_coop_session_at_exit(const SsaCoopSession *);
/* Same traversal result (1/0/2/-1), additionally bound to an attempt generation.
 * Fatal stops latch until explicit retry; unexpected native failure requires
 * close/open. A rejected or paused step does not change session state. */
int ssa_coop_session_step(SsaCoopSession *,uint32_t generation,uint32_t tick,
    const SsaCoopMoveCommand *,unsigned count);
/* Explicit agreed operation, not an automatic exit/network message/team vote.
 * Recheck generation/tick and exit eligibility. Return0 if not eligible, -1 for
 * stale/invalid/cancelled/failed construction,1 after publishing a fresh next
 * map,2 for terminal completion. All failures preserve old game/token/entry.
 * Next-map construction and per-player inventory settlement precede publication;
 * admitted live attacks may coincide with exit; their input/pending state is
 * validated but never carried into the newly constructed world.
 * two cancellation checkpoints surround construction. Carry honors existing
 * campaign policy: carry weapons/ammo/requested selection, health100/armor0, or
 * reset to authored destination loadouts. Shared score and per-player view carry
 * in both modes. No inventory/journal/score duplication or completion bonuses.
 * Commit increments generation without wrapping; next map starts at tick0.
 * Terminal completion has one cancellation checkpoint, keeps final world/tick,
 * increments generation and blocks further step/advance/retry until close. */
int ssa_coop_session_advance(SsaCoopSession *,uint32_t generation,uint32_t tick,const SsaLoadControl *);
/* Fatal attempts only. Rebuild this exact map/observer/team from owned admission
 * and accepted entry inventory/score/views (authored defaults before first advance).
 * Discard all progress earned during the failed attempt; reset world/clocks. Construct
 * at a new stable address; cancellation/failure preserves the old game and token.
 * On success retire old game, increment generation, reset tick to0. Never wrap.
 * Two cancellation checkpoints surround native construction. This is a local
 * explicit operation, not a team vote, network message or automatic retry. */
int ssa_coop_session_retry(SsaCoopSession *,uint32_t generation,uint32_t tick,const SsaLoadControl *);
/* Private optional music consumer; no output device, worker or launch UI.
 * Authored effects require the separate sounds_set opt-in below.
 * Serialize ALL session calls and music rendering on one thread or external lock.
 * selection: 0=map initial track, 1..64=event track+1, 65535=authored silence.
 * Cue state advances only with successful living team ticks, even when disabled.
 * Highest newly fired event index wins; a later cue for the same track restarts.
 * Retry/next-map advance atomically rebuild enabled music at the same sample rate
 * and reset to initial music. Their failure/cancellation preserves playback too. */
typedef struct SsaCoopMusicInfo {
    uint32_t generation,tick,changed_tick;
    unsigned enabled,sample_rate,selection,suspended;
    uint64_t frames;
    /* Mixer observations only. Command may precede the playing song during a fade.
     * Original fields are zero during authored music or explicit silence. */
    unsigned gameplay_music,original_command,original_song,using_replacement;
} SsaCoopMusicInfo;
int ssa_coop_session_music_info(const SsaCoopSession *,SsaCoopMusicInfo *);
/* Start only once while active; two cancellation checkpoints surround decoding.
 * Prepare this map's initial/event tracks before publication. Failed start leaves
 * the session unchanged. Late start/restart uses the current committed cue.
 * Absent initial music is silence, matching original custom-campaign playback. */
/* The admitted optional original-SFX bank is bound to each fresh mixer, including
 * retry, advance and reattachment. Missing slots use ROM; authored sounds/emitters
 * and XM are independent. No live bank replacement or extra opt-in is needed. */
int ssa_coop_session_music_start(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned sample_rate,const SsaLoadControl *);
/* Same attachment and lifecycle contract, with native level/boss/post-boss
 * playback when no initial XM or committed authored cue owns the music bus.
 * Uses the map index for original selection. Missing replacements fall back to
 * ROM. Map indices 14 and 15 have no original level song. */
int ssa_coop_session_gameplay_music_start(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned sample_rate,const SsaLoadControl *);
/* Idempotent detach. No change to gameplay or committed cue history. */
int ssa_coop_session_music_stop(SsaCoopSession *,uint32_t generation,uint32_t tick);
/* Set local bus levels before playback. New maps inherit both levels. */
int ssa_coop_session_levels(SsaCoopSession *,unsigned music,unsigned sounds);
/* Stereo signed16 PCM. 1 success,-1 invalid/stale/busy/disabled (output unchanged).
 * Paused/fatal/failed/complete sessions output zeros without advancing transport.
 * Rendering changes presentation only. All decoder ownership ends on close. */
int ssa_coop_session_music_render(SsaCoopSession *,uint32_t generation,uint32_t tick,int16_t *,size_t frames);
/* Optional authored sound events and ambient emitters mixed into music_render.
 * Requires an attached PCM consumer (music_start also works without an XM track).
 * No native gameplay SFX, device, worker or network callbacks. Defaults disabled.
 * The fixed render observer supplies the listener and event sound position.
 * History advances on accepted living ticks even when disabled: late enabling
 * never replays old event/one-shot cues; eligible loops resume on the next tick.
 * Same-tick stop beats start. Out-of-range one-shots are consumed, loops restart
 * on reentry, following ordinary campaign rules. Pause/rejection/fatal freeze it.
 * Disabling stops owned effects without touching XM. music_stop detaches both.
 * Retry/advance retains enablement, resets history and retires all old effects.
 * Presentation failure stops effects and latches error until retry/advance;
 * it never rejects an already committed gameplay tick. All calls serialized. */
typedef struct SsaCoopSoundInfo {
    uint32_t generation,tick;
    uint64_t events_seen;
    unsigned enabled,error,emitters_started,emitters_stopped;
    unsigned footsteps_enabled,footsteps_error;
    uint64_t footsteps_emitted; /* Accepted cue submissions, including mixer drops. */
    unsigned player_sounds_enabled,player_sounds_error;
    uint64_t player_sounds_emitted; /* Captured player cue submissions; loop maintenance is excluded. */
    unsigned enemy_sounds_enabled,enemy_sounds_error;
    uint64_t enemy_sounds_emitted; /* Controller PLAY submissions; distance-loop maintenance excluded. */
    unsigned mover_sounds_enabled,mover_sounds_error;
    uint64_t mover_sounds_emitted; /* Endpoint PLAY submissions; loop maintenance excluded. */
    unsigned damage_sounds_enabled,damage_sounds_error;
    uint64_t damage_sounds_emitted;
    unsigned effect_sounds_enabled,effect_sounds_error;
    uint64_t effect_sounds_emitted;
} SsaCoopSoundInfo;
int ssa_coop_session_sounds_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
int ssa_coop_session_sounds_info(const SsaCoopSession *,SsaCoopSoundInfo *);
/* Separate opt-in for original ROM footsteps (IDs13/14). Requires music_start.
 * Capture original camera cadence and grounded actual-movement filter for every
 * canonical player; publish only after a successful living tick. No gameplay
 * state, input/package/network change. Observer centered, peers use existing PC
 * positional player falloff. Disabled history still advances, without replay.
 * Disable retires only footstep sources. music_stop disables both consumers;
 * retry/advance retain enablement and reset cue count/errors. Pause/fatal/error/
 * completion suspend transport. No other gameplay sounds or replacement layers
 * are implied. Query counters through sounds_info. Calls require serialization. */
int ssa_coop_session_footsteps_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Separate original-ROM player SFX consumer: weapon play/stop/loops, pickups,
 * switch use, jump/landing and original individual death cues. Requires music_start.
 * Capture copied values during simulation; publish only after a successful living
 * tick. Rejection/pause/fatal/error publish nothing. Fixed observer is centered;
 * peers use existing PC falloff. Capacity/dispatch errors stop this consumer and
 * never reject committed gameplay. Disable stops only owned player-SFX sources.
 * Late enablement restarts eligible held weapon loops, never past one-shots.
 * Retry/advance retain enablement with fresh counters/mixer; music_stop disables.
 * No enemy/damage/impact/projectile/mover cues, replacement bank, output device,
 * worker, network or UI. External serialization remains required. */
int ssa_coop_session_player_sounds_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Original enemy controller SFX, including native PC CD/CE distance loops.
 * Requires music_start; copied cues publish only after accepted living ticks.
 * Muted ticks retain loop state; enable restarts loops, never past one-shots.
 * Sources belong to authored enemy lifetimes, never replacement projectiles.
 * Disable stops only this consumer, including retired one-shot tails. Capture
 * failures latch a separate presentation error, never reject committed gameplay.
 * Retry/advance reset history/errors/counts and retain enablement. music_stop
 * disables; pause/fatal/error/complete freeze transport. No damage/projectile/
 * mover SFX, boss music, replacements, device/network/UI. Calls serialized. */
int ssa_coop_session_enemy_sounds_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Original door/lift loops and endpoint cues, using copied callback-phase and
 * final-frame snapshots. Requires music_start and serialized generation/tick.
 * Only accepted living ticks publish; muted history advances without replay.
 * Enable resumes active loops, disable stops only owned mover sources/tails.
 * Capture/dispatch failure stops this consumer, never committed gameplay.
 * Retry/advance reset history/counters/errors and retain enablement; music_stop
 * disables. Pause/fatal/error/complete freeze PCM. No new mover behavior, map/
 * input/protocol/device/network/UI change. */
int ssa_coop_session_mover_sounds_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Original player hurt15/16, including environmental lava. Private per-player
 * presentation gates follow original hurt/bomb/Time Strike flash clocks without
 * changing damage or visible palettes. Requires PCM and exact generation/tick.
 * Only accepted living ticks publish; muted history advances, no old cue replay.
 * Capture/dispatch errors isolate this consumer; disable stops its tails only.
 * Retry/next map reset gates/errors/counts and retain enablement. Music detach
 * disables; pause/fatal/error/completion freeze PCM. Serialized, no device/UI. */
int ssa_coop_session_damage_sounds_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Detached original impact, explosion, Time Strike landing and respawn cues.
 * Requires PCM, exact generation/tick and serialized access. Publish only after
 * an accepted living tick or committed requested respawn. Original cue/knife
 * jitter rules use private storage. Visuals run independently of PCM using
 * detached native animations. Full gameplay pool suppresses particle-derived cues at
 * their callback; Time Strike landing needs no spare slot. Positions remain
 * stationary and use original play_at falloff, including the observer's shots.
 * Muted ticks retain knife RNG, never replay cues. Disable stops owned tails;
 * capture/dispatch errors isolate this consumer. Retry/advance reset history,
 * counts/errors and retain enablement; detach disables. No device/network/UI. */
int ssa_coop_session_effect_sounds_set(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned enabled);
/* Refuses during mutation. Null handle is an idempotent success. */
int ssa_coop_session_close(SsaCoopSession **);
#endif
