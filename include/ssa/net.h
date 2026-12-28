#ifndef SSA_NET_H
#define SSA_NET_H
#include <stddef.h>
#include "ssa/player_limits.h"
#include <stdint.h>
/* UDP connection layer. Call only from one thread. Caller supplies monotonic
 * milliseconds and a compatibility ID covering simulation version/settings.
 * Messages are ordered and reliable, with explicit backpressure; no pointers,
 * native structs or ROM bytes are transmitted. Remote peers must be trusted. */
enum { SSA_NET_PEERS=SSA_MAX_PLAYERS-1, SSA_NET_MESSAGE=1024 };
typedef struct SsaNet SsaNet;
enum { SSA_NET_LEFT=1, SSA_NET_TIMED_OUT };
typedef struct SsaNetEvent {
    enum { SSA_NET_CONNECTED=1, SSA_NET_MESSAGE_RECEIVED, SSA_NET_DISCONNECTED,
           SSA_NET_DATAGRAM_RECEIVED } type;
    unsigned peer;
    /* Local diagnostic only, set for DISCONNECTED; never sent on the wire. */
    unsigned disconnect_reason;
    size_t size;
    uint8_t data[SSA_NET_MESSAGE];
} SsaNetEvent;
/* Host binds local_port (0 chooses an ephemeral port). Join accepts a numeric
 * IPv4 address and host port. NULL on socket/random/address failure. */
SsaNet *ssa_net_host(uint16_t local_port,uint32_t compatibility,uint64_t now);
SsaNet *ssa_net_join(const char *host,uint16_t port,uint32_t compatibility,uint64_t now);
uint16_t ssa_net_port(const SsaNet *);
/* 1 event,0 none,-1 socket/clock error. Drain until0 each frame. */
int ssa_net_poll(SsaNet *,uint64_t now,SsaNetEvent *);
/* 1 queued,0 busy/not connected,-1 invalid. Max1024 bytes; copies payload. */
int ssa_net_send(SsaNet *,unsigned peer,const void *,size_t);
/* Sequenced, unreliable state updates: newer packets supersede older ones.
 * No retransmission/backpressure. Use reliable messages for session control. */
int ssa_net_send_datagram(SsaNet *,unsigned peer,const void *,size_t);
/* Optional diagnostics, separate from reliable/datagram sequence spaces.
 * Host binds transport slots to canonical player IDs. Milliseconds to host;
 * 1 valid,0 unavailable/stale. No effect on game state or admission. */
void ssa_net_player(SsaNet *,unsigned peer,unsigned player);
int ssa_net_ping(const SsaNet *,unsigned player,unsigned *milliseconds);
void ssa_net_close(SsaNet *);
/* Drop one connection without closing the listening socket. */
int ssa_net_disconnect(SsaNet *,unsigned peer);
#endif
