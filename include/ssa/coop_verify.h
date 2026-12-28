#ifndef SSA_COOP_VERIFY_H
#define SSA_COOP_VERIFY_H
#include "ssa/player_limits.h"
#include <stddef.h>
#include <stdint.h>

/* Private, single-round digest agreement. Caller supplies a canonical 32-byte
 * gameplay digest; this component neither hashes native state nor owns a world,
 * admission or socket. Serialized owner-thread calls, reliable ordered messages,
 * and canonical source slots from admission are required. No authentication. */
enum { SSA_COOP_VERIFY_DIGEST=32, SSA_COOP_VERIFY_HEADER=20,
       SSA_COOP_VERIFY_MESSAGE=20+32*SSA_MAX_PLAYERS };
enum { SSA_COOP_VERIFY_REPORTING, SSA_COOP_VERIFY_CONFIRMING,
       SSA_COOP_VERIFY_RELEASING, SSA_COOP_VERIFY_MATCHED,
       SSA_COOP_VERIFY_DIVERGED, SSA_COOP_VERIFY_FAILED };
enum { SSA_COOP_VERIFY_OK, SSA_COOP_VERIFY_PROTOCOL, SSA_COOP_VERIFY_LOCAL,
       SSA_COOP_VERIFY_CLOCK, SSA_COOP_VERIFY_STALLED };
typedef struct SsaCoopVerify SsaCoopVerify;
typedef struct SsaCoopVerifyInfo {
    uint32_t generation,tick;
    unsigned players,local,state,failure;
    unsigned received,mismatches; /* Slot mask compared with host0, not blame. */
    unsigned first_mismatch; /* Canonical slot, SSA_MAX_PLAYERS when unavailable. */
    uint8_t expected[32],actual[32]; /* Host and first differing slot, when known. */
} SsaCoopVerifyInfo;
/* Full roster1..16, host0; generation nonzero. Any tick including UINT32_MAX.
 * One round only: never advances/wraps or infers lifecycle. Absolute30s deadline
 * starts at open; partial traffic never renews. Poll at the start of EVERY service
 * batch, before submit/receive/send/observation; calls in that batch use this time.
 * A settled result is immutable, so later polls do not retroactively time it out. */
SsaCoopVerify *ssa_coop_verify_open(unsigned players,unsigned local,uint32_t generation,uint32_t tick,uint64_t now);
void ssa_coop_verify_close(SsaCoopVerify *);
SsaCoopVerifyInfo ssa_coop_verify_info(const SsaCoopVerify *);
/*0 pending,1 matched/diverged,-1 failed. Monotonic milliseconds required. */
int ssa_coop_verify_poll(SsaCoopVerify *,uint64_t now);
/*1 copied,0 already submitted,-1 invalid/terminal. First digest is immutable.
 * Invalid local arguments do not poison a healthy round. */
int ssa_coop_verify_submit(SsaCoopVerify *,const uint8_t digest[32]);
/* Stable pending message,1 copied,0 none,-1 invalid/capacity. Output and size
 * unchanged unless1. Mark sent only after those exact bytes queue reliably. */
int ssa_coop_verify_outgoing(const SsaCoopVerify *,unsigned peer,void *,size_t,size_t *);
int ssa_coop_verify_sent(SsaCoopVerify *,unsigned peer);
/* Canonical source supplied by admitted transport, never trusted packet claims.
 * Bad length/header/role/token/stage, duplicate or changed own echo fails before
 * publication. First failure retained. Terminal calls reject without reopening.
 * Reports -> full table -> acknowledgements -> release. Host settles after every
 * release queues; guest after receiving release, not simultaneous gameplay. */
int ssa_coop_verify_receive(SsaCoopVerify *,unsigned source,const void *,size_t);
/*1 copied complete digest table in canonical slot order,0 unavailable,-1 invalid.
 * Available on divergence and later failure for diagnosis. count must be players.
 * Digests are opaque: equality is not proof of canonical/full gameplay coverage. */
int ssa_coop_verify_result(const SsaCoopVerify *,uint8_t (*)[32],unsigned count);
void ssa_coop_verify_fail(SsaCoopVerify *);
#endif
