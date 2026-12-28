#ifndef SSA_COOP_TRANSITION_INTERNAL_H
#define SSA_COOP_TRANSITION_INTERNAL_H
#include "ssa/coop_session.h"
#include "ssa/coop_digest.h"
/* Owned by the serialized session owner. While staged, keep the source
 * session alive and frozen. Discard before closing or replacing the session.
 * Prepare returns the native advance/retry result and never publishes a world.
 * Commit consumes the handle on success with no load, allocation or callback. */
typedef struct SsaCoopTransition SsaCoopTransition;
int ssa_coop_prepare(SsaCoopSession *,uint32_t generation,uint32_t tick,unsigned advance,
                     const SsaLoadControl *,SsaCoopTransition **,SsaCoopDigest *);
int ssa_coop_publish(SsaCoopSession *,SsaCoopTransition **);
void ssa_coop_discard(SsaCoopTransition **);
#endif
