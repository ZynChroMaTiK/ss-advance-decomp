#ifndef SSA_COOP_LOBBY_INTERNAL_H
#define SSA_COOP_LOBBY_INTERNAL_H
#include "ssa/coop_lobby.h"
/* Called only after allocating/validating the checked owner. Atomic transfer:
 * caller gets the connected net and takes over queued reliable messages. */
SsaNet *ssa_coop_lobby_take(SsaCoopLobby *,unsigned *transport,unsigned slots[SSA_NET_PEERS]);
#endif
