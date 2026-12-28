#ifndef SSA_COOP_CHECKED_H
#define SSA_COOP_CHECKED_H
#include "ssa/coop_connection.h"
#include "ssa/coop_lobby.h"
#include "ssa/coop_digest.h"
#include "ssa/coop_verify.h"
#include "ssa/coop_audio_device.h"

/* Private v4 live owner, serialized on one thread. Same fresh-session config,
 * immutable borrowed ROM and owned package as the earlier live connection.
 * NULL ip hosts as slot zero. Otherwise supply numeric IPv4 and a guest slot.
 * The transport never transfers ROM, assets or native state. */
typedef struct SsaCoopChecked SsaCoopChecked;
enum { SSA_CHECKED_ADMITTING, SSA_CHECKED_VERIFYING, SSA_CHECKED_INPUT,
       SSA_CHECKED_DIVERGED, SSA_CHECKED_FATAL, SSA_CHECKED_EXHAUSTED, SSA_CHECKED_FAILED,
       SSA_CHECKED_EXIT, SSA_CHECKED_COMPLETE };
enum { SSA_CHECKED_OK, SSA_CHECKED_NETWORK, SSA_CHECKED_PROTOCOL, SSA_CHECKED_LOCAL,
       SSA_CHECKED_CLOCK, SSA_CHECKED_TIMEOUT, SSA_CHECKED_DRIFT };
typedef struct SsaCoopCheckedInfo {
    unsigned state,failure,submitted;
    unsigned requested,respawned; /* Slot masks from the last committed batch. */
    /* FATAL and EXIT freeze at a verified boundary. Attempt starts at 1.
     * rejected is the last aborted attempt's cancellation/load-failure mask. */
    uint32_t attempt;
    unsigned voted,rejected;
    SsaCoopSessionInfo current;
    SsaCoopAgreementInfo admission;
    SsaCoopVerifyInfo verification;
    SsaCoopDigest local;
} SsaCoopCheckedInfo;
int ssa_coop_checked_open(SsaCoopChecked **,const SsaCoopConnectionConfig *,const char *ip,
                          uint16_t port,uint64_t now,const SsaLoadControl *);
/* Adopt a started lobby's reliable socket. Success consumes its transport;
 * close the empty lobby afterwards. Failure leaves the lobby owned by caller. */
int ssa_coop_checked_open_lobby(SsaCoopChecked **,const SsaCoopConnectionConfig *,
                                SsaCoopLobby *,uint64_t,const SsaLoadControl *);
uint16_t ssa_coop_checked_port(const SsaCoopChecked *);
int ssa_coop_checked_info(const SsaCoopChecked *,SsaCoopCheckedInfo *);
/* Optional owner-thread output. Attach during admission or at a verified input
 * boundary. NULL sink selects Windows waveOut. An explicit sink transfers on
 * success only. The owner enables gameplay music and all seven sound consumers.
 * Poll/frame services local playback during input and checksum waits; audio
 * clocks/cursors are never synchronized with peers. A changed generation,
 * exit, wipe or failure flushes it. Gameplay agreement is unchanged.
 * Device failures are local and never change gameplay or network decisions. */
typedef struct SsaCoopCheckedAudioInfo {
    SsaCoopMusicInfo music;
    SsaCoopSoundInfo sounds;
    SsaCoopAudioDeviceInfo device; /* Token of last device pump. */
    unsigned native_error;
} SsaCoopCheckedAudioInfo;
int ssa_coop_checked_audio_open(SsaCoopChecked *,uint32_t generation,uint32_t tick,
                                unsigned rate,unsigned gain,const SsaCoopAudioSink *);
int ssa_coop_checked_audio_open_buffered(SsaCoopChecked *,uint32_t generation,uint32_t tick,
                                unsigned rate,unsigned gain,const SsaCoopAudioSink *,unsigned buffers);
int ssa_coop_checked_audio_info(const SsaCoopChecked *,SsaCoopCheckedAudioInfo *);
int ssa_coop_checked_audio_gain(SsaCoopChecked *,unsigned gain);
int ssa_coop_checked_audio_levels(SsaCoopChecked *,unsigned music,unsigned sounds);
/* Detach at admission/input only. Owner close always closes the device first.
 * Failed close retains ownership and buffers for retry. */
int ssa_coop_checked_audio_close(SsaCoopChecked *);
/* Complete current table, 1 copied, 0 unavailable, -1 invalid. Retained on stop. */
int ssa_coop_checked_table(const SsaCoopChecked *,uint8_t (*)[32],unsigned count);
/* Borrow for drawing/inspection only until the next owner call. Successful
 * transitions can replace the game. Never mutate, free, move or tick it. */
SsaNativeGame *ssa_coop_checked_game(SsaCoopChecked *);
/* Poll never steps gameplay. 0 running, 1 frozen/terminal, -1 failure/invalid.
 * Poll also drives agreed transitions. Reacquire the game after every poll.
 * Continue polling terminal worlds until close to service reliable releases.
 * All times are monotonic milliseconds. Each pending phase has a 30s limit. */
int ssa_coop_checked_poll(SsaCoopChecked *,uint64_t now);
/* Explicit vote per peer, including in scheduled mode. FATAL retries this map,
 * EXIT advances or completes. accept=0 declines. Borrow control only during
 * synchronous preparation. A cancelled/failed load votes against publication.
 * 1 prepared, 2 negative vote recorded, 0 already voted, -1 invalid/failure.
 * A veto preserves the old world on every peer and increments attempt.
 * A positive vote is binding. Keep polling until release or failure. */
int ssa_coop_checked_transition(SsaCoopChecked *,uint32_t generation,uint32_t tick,
                                uint32_t attempt,unsigned accept,uint64_t now,const SsaLoadControl *);
/* Exact token required. 1 copied, 0 waiting/already copied, -1 invalid/stopped.
 * Inputs are only accepted after verification of the current boundary. */
int ssa_coop_checked_submit(SsaCoopChecked *,uint32_t generation,uint32_t tick,
                            const SsaCoopMoveCommand *,uint64_t now);
/* Manual mode only. Submit a neutral command with a respawn request for this
 * dead slot. Same once-per-tick rules as submit. Requests are evaluated after
 * the agreed tick, in canonical order. A blocked request is consumed. */
int ssa_coop_checked_respawn(SsaCoopChecked *,uint32_t generation,uint32_t tick,uint64_t now);
/* 1 committed, 2 fatal committed, 0 waiting, -1 invalid/stopped/error.
 * Every commit including a fatal one requires another checksum agreement.
 * No rollback, resynchronization or automatic lifecycle action. */
int ssa_coop_checked_step(SsaCoopChecked *,uint32_t generation,uint32_t tick,uint64_t now);
/* Failed native close retains handle and diagnostics for a close retry. */
int ssa_coop_checked_close(SsaCoopChecked **);

/* Optional PC scheduler. Enable once before the first poll. From then on only
 * frame may submit or step. All event functions use the existing PC input
 * conventions. Focus loss clears unsampled actions. A local overlay blocks
 * controls until released, while neutral commands keep the team running.
 * Already committed inputs cannot be withdrawn. Host rules gate vertical aim,
 * enhanced weapons and reload. Wheel/number/Q selections share the native policy. R requests respawn while dead. H switches the local camera. */
int ssa_coop_checked_controls(SsaCoopChecked *,int32_t sensitivity);
int ssa_coop_checked_focus(SsaCoopChecked *,int focused);
int ssa_coop_checked_overlay(SsaCoopChecked *,int open);
int ssa_coop_checked_key(SsaCoopChecked *,int key,int down,int repeat);
/* Same owned/ammo/Colt ordering as solo and deathmatch; queue until submission. */
int ssa_coop_checked_cycle_weapon(SsaCoopChecked *,int steps);
int ssa_coop_checked_button(SsaCoopChecked *,unsigned button,int down);
int ssa_coop_checked_relative(SsaCoopChecked *,int32_t dx);
int ssa_coop_checked_relative_xy(SsaCoopChecked *,int32_t dx,int32_t dy);
int ssa_coop_checked_aim_mode(SsaCoopChecked *,unsigned enabled);
typedef struct SsaCoopFrame {
    unsigned state,sampled,advanced,draw_failed;
    uint32_t generation,tick;
    SsaCoopMoveCommand command; /* Valid only when sampled. */
} SsaCoopFrame;
/* Poll every call. Submit once at a 60Hz deadline, advance at most one tick,
 * then optionally draw even while waiting. No catch-up burst after stalls.
 * Callback receives borrowed world, must return 1 and never mutate gameplay
 * or reenter. Draw failure is reported separately from any committed tick.
 * 1 frame processed including waits/terminal results, -1 invalid/failure. */
int ssa_coop_checked_frame(SsaCoopChecked *,uint64_t now,
                           int (*draw)(void *,SsaNativeGame *),void *context,SsaCoopFrame *);
int ssa_coop_checked_ping(const SsaCoopChecked *,unsigned player,unsigned *milliseconds);
#endif
