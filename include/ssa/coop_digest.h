#ifndef SSA_COOP_DIGEST_H
#define SSA_COOP_DIGEST_H
#include <stdint.h>
enum { SSA_COOP_DIGEST_RULES,SSA_COOP_DIGEST_PLAYERS,SSA_COOP_DIGEST_ACTORS,
       SSA_COOP_DIGEST_WORLD,SSA_COOP_DIGEST_CONTROLS,SSA_COOP_DIGEST_SESSION,
       SSA_COOP_DIGEST_SECTIONS };
typedef struct SsaCoopDigest {
    uint8_t value[32],sections[SSA_COOP_DIGEST_SECTIONS][32];
} SsaCoopDigest;
struct SsaCoopSession;
/* Private canonical value digest at an owned, idle session boundary. Exact token
 * required; active/fatal/complete allowed, paused or failed/error/busy rejected.
 *1 copied,-1 invalid/allocation/bounds failure with output unchanged. Read-only;
 * no native callbacks, simulation, audio consumption or network exchange.
 * Explicit LE fields and stable entity IDs, never host addresses/struct padding.
 * Immutable admitted content/ROM and runtime bindings must remain valid. This
 * is a divergence diagnostic, not arbitrary-memory validation or authentication.
 * Serialize with all session calls and drawing. No save/restore representation. */
int ssa_coop_session_digest(const struct SsaCoopSession *,uint32_t generation,uint32_t tick,SsaCoopDigest *);
#endif
