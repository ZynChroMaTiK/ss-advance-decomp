#ifndef SSA_COOP_CONNECTION_H
#define SSA_COOP_CONNECTION_H
#include "ssa/coop_agreement.h"
#include "ssa/coop_session.h"
#include "ssa/coop_relay.h"
/* Private owned native world. Default constructors admit a frozen world;
 * explicit live constructors opt into v2 command relay and owned execution.
 * All calls and borrowed drawing must be serialized on one owner thread. */
typedef struct SsaCoopConnection SsaCoopConnection;
typedef struct SsaCoopConnectionConfig {
    const void *package;size_t package_size;
    const uint8_t *rom;size_t rom_size;
    unsigned map,observer,friendly_fire;
} SsaCoopConnectionConfig;
typedef struct SsaCoopConnectionInfo {
    SsaCoopAgreementInfo agreement;
    SsaCoopSessionInfo entry; /* Accepted immutable entry, not a live world checksum. */
    unsigned local_error;
    unsigned live,stop;
    SsaCoopSessionInfo current; /* Last validated native state; entry is immutable. */
    SsaCoopRelayInfo relay; /* Live mode only; cached after transport closes. */
} SsaCoopConnectionInfo;
enum {SSA_COOP_CONNECTION_OPEN,SSA_COOP_CONNECTION_FAILED,
      SSA_COOP_CONNECTION_FATAL,SSA_COOP_CONNECTION_EXHAUSTED};
/* *out must be NULL. Builds an owned fresh session, enables individual lifecycle
 * and selected Friendly fire, then derives agreement from that exact world.
 * Host requires observer0; guest requires a nonzero authored slot. Native open
 * cancellation checkpoints plus checks around socket creation precede publication.
 * Failure leaves *out unchanged. Package bytes may be released after success;
 * ROM remains borrowed/immutable through successful close. Load callbacks must
 * not mutate inputs/output handles or reenter mutators. */
int ssa_coop_connection_host(SsaCoopConnection **,const SsaCoopConnectionConfig *,uint16_t port,uint64_t now,const SsaLoadControl *);
int ssa_coop_connection_join(SsaCoopConnection **,const SsaCoopConnectionConfig *,const char *ip,uint16_t port,uint64_t now,const SsaLoadControl *);
/* Same construction/cancellation/ownership contract, but v2 admitted UDP relay.
 * No checksum, local input sampler, lifecycle agreement or playable frontend. */
int ssa_coop_connection_host_live(SsaCoopConnection **,const SsaCoopConnectionConfig *,uint16_t port,uint64_t now,const SsaLoadControl *);
int ssa_coop_connection_join_live(SsaCoopConnection **,const SsaCoopConnectionConfig *,const char *ip,uint16_t port,uint64_t now,const SsaLoadControl *);
uint16_t ssa_coop_connection_port(const SsaCoopConnection *);
int ssa_coop_connection_info(const SsaCoopConnection *,SsaCoopConnectionInfo *);
/* Borrow for drawing/inspection only, including after failure. Never tick, free
 * or change native bindings/state. Stable until successful close. No raw session
 * mutator is exposed. Poll checks expected metadata, native idle bindings,
 * pause/error/finished state; it is not an arbitrary-memory mutation detector. */
SsaNativeGame *ssa_coop_connection_game(SsaCoopConnection *);
/* 0 live,-1 failed/reentrant/invalid. Poll before consuming agreement state.
 * Unexpected local entry changes stop transport and latch local_error; network
 * failure retains its original reason. Poll never executes gameplay in either
 * mode. Live terminal stops also return-1; inspect stop. AGREED alone is admission
 * only. Close/reopen is required after a stop; no reconnect or retry. */
int ssa_coop_connection_poll(SsaCoopConnection *,uint64_t now);
/* Live only. Exact last validated generation/tick; stale tokens reject before
 * polling. Polls transport and checks world/relay tokens before submission.
 * 1 copied,0 not admitted/already submitted,-1 invalid/stale/stopped. Invalid
 * command values do not stop a healthy connection or advance the world. */
int ssa_coop_connection_submit(SsaCoopConnection *,uint32_t generation,uint32_t tick,const SsaCoopMoveCommand *,uint64_t now);
/* Live only; polls first, takes/executes/acknowledges at most ONE full batch.
 * 0 waiting,1 tick committed,2 fatal tick committed,-1 invalid/stale/stopped/error.
 * Postconditions validate tick+1, unchanged epoch/rules/identity and stable world.
 * Unexpected native rejection/pause/error or relay commit failure stops without
 * replay/rollback. current retains the last validated native state; a failed
 * native call may have partially changed the retained world. A valid native
 * tick remains committed even if its relay acknowledgement subsequently fails.
 * Fatal or counter exhaustion closes transport and preserves the world. This is
 * a local terminal stop, NOT synchronized death/retry/advance; peers may stop at
 * earlier ticks. All subsequent mutations reject. No lifecycle action is inferred. */
int ssa_coop_connection_step(SsaCoopConnection *,uint32_t generation,uint32_t tick,uint64_t now);
/* Idempotent on NULL. Disconnects first. If native close refuses, retains handle
 * and world for retry; no memory still owned by the session is freed. */
int ssa_coop_connection_close(SsaCoopConnection **);
#endif
