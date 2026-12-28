#ifndef SSA_COOP_RELAY_H
#define SSA_COOP_RELAY_H
#include "ssa/coop_agreement.h"
#include "ssa/coop_commands.h"
/* Private admitted command transport, protocol0x53434f02. Owns sockets/rounds,
 * not a native world. Caller keeps described world unchanged until admission,
 * then executes and commits the exact returned batches. One owner thread. */
typedef struct SsaCoopRelay SsaCoopRelay;
enum {SSA_COOP_RELAY_OK,SSA_COOP_RELAY_NETWORK,SSA_COOP_RELAY_PROTOCOL,
      SSA_COOP_RELAY_STALLED,SSA_COOP_RELAY_CLOCK,SSA_COOP_RELAY_LOCAL};
typedef struct SsaCoopRelayInfo {
    SsaCoopAgreementInfo agreement;
    SsaCoopCommandInfo commands;
    unsigned failure;
} SsaCoopRelayInfo;
/* Canonical v1 snapshot input; copied/upgraded to SSACNET2 in separate domain.
 * Same full authored roster, fresh lifecycle/FF rules and digest agreement. */
SsaCoopRelay *ssa_coop_relay_host(uint16_t,const SsaCoopAgreementDescriptor *,uint64_t);
SsaCoopRelay *ssa_coop_relay_join(const char *,uint16_t,const SsaCoopAgreementDescriptor *,unsigned,uint64_t);
uint16_t ssa_coop_relay_port(const SsaCoopRelay *);
SsaCoopRelayInfo ssa_coop_relay_info(const SsaCoopRelay *);
/*0 live,-1 failed. Poll before submit/take/commit, even when ready. Monotonic
 * milliseconds;30s absolute admission and30s per committed round thereafter.
 * Partial traffic never renews the round deadline. A paused/taken round can
 * therefore stall too. No reconnect or automatic retry. First failure retained. */
int ssa_coop_relay_poll(SsaCoopRelay *,uint64_t);
/*1 copied,0 not admitted/already submitted,-1 invalid/stale/failed. */
int ssa_coop_relay_submit(SsaCoopRelay *,uint32_t generation,uint32_t tick,const SsaCoopMoveCommand *);
/*1 batch copied once,0 waiting,-1 invalid/failed; output unchanged unless1. */
int ssa_coop_relay_take(SsaCoopRelay *,SsaCoopMoveCommand *,unsigned count);
/* Explicit acknowledgement AFTER native execution. Same exact-token contract
 * as command sequencer; no gameplay or checksum inference. Deadline restarts
 * at the last polled time. Native failure -> fail; fatal/lifecycle coordination
 * is not implemented and callers must stop rather than invent a next round. */
int ssa_coop_relay_commit(SsaCoopRelay *,uint32_t generation,uint32_t tick);
void ssa_coop_relay_fail(SsaCoopRelay *);
void ssa_coop_relay_close(SsaCoopRelay *);
#endif
