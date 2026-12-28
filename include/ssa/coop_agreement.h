#ifndef SSA_COOP_AGREEMENT_H
#define SSA_COOP_AGREEMENT_H
#include <stddef.h>
#include <stdint.h>
/* Private admission only: no simulation/input exchange, lobby UI or asset transfer.
 * This domain is independent of competitive arenas; bump for incompatible changes. */
#define SSA_COOP_NET_PROTOCOL UINT32_C(0x53434f01)
enum {SSA_COOP_AGREEMENT_BYTES=96};
typedef struct SsaCoopAgreementDescriptor {uint8_t bytes[SSA_COOP_AGREEMENT_BYTES];} SsaCoopAgreementDescriptor;
typedef struct SsaCoopSession SsaCoopSession;
/* Copy a descriptor from an active, unpaused, error-free tick0 native session with
 * individual lifecycle enabled and generation exactly2+FriendlyFire (no prior
 * retry, advance or intervening rule changes). Binds package/ROM digests, map, authored
 * player count, generation and Friendly fire. Observer is deliberately excluded.
 * Calls must be serialized with ALL session mutations; output unchanged on error.
 * Snapshot only: do not mutate/step/retry the session while admitting it. */
int ssa_coop_agreement_describe(SsaCoopSession *,SsaCoopAgreementDescriptor *);
enum {SSA_COOP_AGREEMENT_WAITING=0,SSA_COOP_AGREEMENT_AGREED,SSA_COOP_AGREEMENT_FAILED};
enum {SSA_COOP_AGREEMENT_OK=0,SSA_COOP_AGREEMENT_NETWORK,SSA_COOP_AGREEMENT_PROTOCOL,
      SSA_COOP_AGREEMENT_CONTENT,SSA_COOP_AGREEMENT_SLOT,SSA_COOP_AGREEMENT_TIMEOUT,
      SSA_COOP_AGREEMENT_LEFT,SSA_COOP_AGREEMENT_CLOCK};
typedef struct SsaCoopAgreement SsaCoopAgreement;
typedef struct SsaCoopAgreementInfo {unsigned state,failure,players,local,connected,matched;} SsaCoopAgreementInfo;
/* Descriptor is copied. Host owns authored slot0; guests explicitly claim1..N-1.
 * All N authored slots must match before the confirmation/ready/commit barrier.
 * No partial roster, replacement peers, join-in-progress or host migration.
 * Caller supplies monotonic milliseconds; all calls use one owner thread. */
SsaCoopAgreement *ssa_coop_agreement_host(uint16_t,const SsaCoopAgreementDescriptor *,uint64_t);
SsaCoopAgreement *ssa_coop_agreement_join(const char *,uint16_t,const SsaCoopAgreementDescriptor *,unsigned slot,uint64_t);
uint16_t ssa_coop_agreement_port(const SsaCoopAgreement *);
SsaCoopAgreementInfo ssa_coop_agreement_info(const SsaCoopAgreement *);
/* 0 live,-1 failed. Continue polling after agreement to detect departures.
 * Admission has a30s absolute deadline; malformed/out-of-order application data
 * fails closed. Transport retransmits reliable packets; backpressure is retried.
 * First failure is retained. Agreement alone must never be treated as gameplay. */
int ssa_coop_agreement_poll(SsaCoopAgreement *,uint64_t);
void ssa_coop_agreement_close(SsaCoopAgreement *);
#endif
