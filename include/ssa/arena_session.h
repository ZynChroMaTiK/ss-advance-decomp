#ifndef SSA_ARENA_SESSION_H
#define SSA_ARENA_SESSION_H
#include "ssa/net.h"
#include "ssa/pc_input.h"
#include "ssa/arena_rules.h"
#include "ssa/multiplayer_content.h"
/* Bump for changes to canonical simulation or the wire format. */
#define SSA_ARENA_PROTOCOL UINT32_C(0x5353410f)
enum { SSA_ARENA_WAITING=0,SSA_ARENA_LOADING,SSA_ARENA_RUNNING,SSA_ARENA_FAILED };
enum { SSA_ARENA_FAILURE_NONE=0,SSA_ARENA_FAILURE_NETWORK,SSA_ARENA_FAILURE_PROTOCOL,
    SSA_ARENA_FAILURE_TIMEOUT,SSA_ARENA_FAILURE_LEFT,SSA_ARENA_FAILURE_STALLED,SSA_ARENA_FAILURE_DESYNC,SSA_ARENA_FAILURE_CONTENT };
typedef struct SsaArenaCommand {SsaPcInputSample input;uint8_t weapon,variant,free_aim;} SsaArenaCommand;
typedef struct SsaArenaSession SsaArenaSession;
typedef struct SsaArenaLobbyPlayer {char name[SSA_PLAYER_NAME_BYTES];unsigned color;} SsaArenaLobbyPlayer;
/* Joined players in stable lobby-slot order, including host; 1 row,0 absent. */
int ssa_arena_lobby_player(const SsaArenaSession *,unsigned row,SsaArenaLobbyPlayer *);
typedef struct SsaArenaInfo {unsigned state,players,local,map,frag_limit,connected;uint32_t tick;
    unsigned countdown,can_start,min_players;uint32_t lobby_revision;unsigned rules,failure;
    unsigned content_required,content_verified;
} SsaArenaInfo;
/* The host is player0 and relays ordered inputs. The caller validates its ROM
 * and supplies the same simulation/protocol compatibility ID on every peer.
 * One session/map per socket. No join in progress or host migration. */
SsaArenaSession *ssa_arena_host(uint16_t port,uint32_t compatibility,unsigned players,unsigned map,unsigned limit,uint64_t now);
/* Menu lobby: limit is capacity. Start locks the currently connected roster. */
SsaArenaSession *ssa_arena_host_lobby(uint16_t,uint32_t,unsigned,unsigned,unsigned,uint64_t);
/* Lobby minimum, including host; 1..capacity. Start begins ten-second countdown. */
int ssa_arena_min_players(SsaArenaSession *,unsigned minimum);
/* Host lobby only; flags are immutable once Start locks the roster. */
int ssa_arena_set_rules(SsaArenaSession *,unsigned rules);
/* Returns1 when countdown begins,0 unavailable/already counting,-1 invalid. */
int ssa_arena_start(SsaArenaSession *);
SsaArenaSession *ssa_arena_join(const char *address,uint16_t port,uint32_t compatibility,uint64_t now);
/* Separate transport domain plus mandatory full-content exchange before lobby
 * start/configuration/ready. No asset download, fallback or join in progress. */
SsaArenaSession *ssa_arena_host_content(uint16_t,uint32_t,unsigned,unsigned,unsigned,uint64_t,const SsaMultiplayerContent *,unsigned lobby);
SsaArenaSession *ssa_arena_join_content(const char *,uint16_t,uint32_t,uint64_t,const SsaMultiplayerContent *);
uint16_t ssa_arena_port(const SsaArenaSession *);
SsaArenaInfo ssa_arena_info(const SsaArenaSession *);
/* First local failure is retained. Static text remains valid after close;
 * diagnostics do not alter packets, compatibility or canonical simulation. */
const char *ssa_arena_failure_message(const SsaArenaSession *);
int ssa_arena_poll(SsaArenaSession *,uint64_t now);
int ssa_arena_ready(SsaArenaSession *); /* Call after constructing the arena. */
/* Up to four local commands ahead;0 means backpressure, caller keeps input. */
int ssa_arena_can_submit(const SsaArenaSession *);
/* Normalize local mouse input to the wire: yaw wraps modulo65536, pitch
 * saturates to -32768..32767. Does not mutate the caller's command. */
int ssa_arena_submit(SsaArenaSession *,const SsaArenaCommand *);
/*1 complete agreed tick,0 waiting,-1 failed. Never synthesize missing input. */
int ssa_arena_next(SsaArenaSession *,SsaArenaCommand commands[SSA_MAX_PLAYERS]);
/* Record after consuming a tick. A disagreement terminates the session. */
int ssa_arena_verify(SsaArenaSession *,uint32_t checksum);
/* Printable ASCII, up to24 characters; empty names use Player N. Set before ready. */
int ssa_arena_set_name(SsaArenaSession *,const char *);
int ssa_arena_set_color(SsaArenaSession *,unsigned);
unsigned ssa_arena_color(const SsaArenaSession *,unsigned);
const char *ssa_arena_name(const SsaArenaSession *,unsigned player);
void ssa_arena_close(SsaArenaSession *);
int ssa_arena_ping(const SsaArenaSession *,unsigned player,unsigned *milliseconds);
#endif
