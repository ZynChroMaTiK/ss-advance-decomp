#ifndef SSA_COOP_LOBBY_H
#define SSA_COOP_LOBBY_H
#include "ssa/net.h"
#include "ssa/multiplayer_config.h"
/* Host-owned preflight on a separate protocol domain. No package/ROM transfer.
 * The same reliable socket is handed to the checked owner at host Start. */
#define SSA_COOP_LOBBY_PROTOCOL UINT32_C(0x53434c01)
typedef struct SsaCoopLobby SsaCoopLobby;
typedef struct SsaCoopLobbyConfig {
    uint8_t identity[32];
    char title[128];
    unsigned players,maps,friendly_fire;
} SsaCoopLobbyConfig;
enum { SSA_COOP_LOBBY_WAITING,SSA_COOP_LOBBY_STARTING,SSA_COOP_LOBBY_FAILED };
typedef struct SsaCoopLobbyInfo {
    SsaCoopLobbyConfig config;
    unsigned state,host,connected,local,roster,ready,can_start;
    unsigned min_players,max_players,sealing,launch_roster,countdown;
    char names[SSA_MAX_PLAYERS][SSA_PLAYER_NAME_BYTES];
    uint8_t colors[SSA_MAX_PLAYERS];
} SsaCoopLobbyInfo;
SsaCoopLobby *ssa_coop_lobby_host(uint16_t,const SsaCoopLobbyConfig *,const char *,unsigned,uint64_t);
/* Range lobbies admit up to config.players; Start requires at least minimum
 * and matching content from every connected guest. Equal limits retain C/L/P/G. */
SsaCoopLobby *ssa_coop_lobby_host_range(uint16_t,const SsaCoopLobbyConfig *,unsigned minimum,const char *,unsigned,uint64_t);
SsaCoopLobby *ssa_coop_lobby_join(const char *,uint16_t,const char *,unsigned,uint64_t);
uint16_t ssa_coop_lobby_port(const SsaCoopLobby *);
SsaCoopLobbyInfo ssa_coop_lobby_info(const SsaCoopLobby *);
/* 1 ready,0 different content or still connecting,-1 invalid state. */
int ssa_coop_lobby_content(SsaCoopLobby *,const uint8_t identity[32]);
int ssa_coop_lobby_poll(SsaCoopLobby *,uint64_t);
/* Only host, full authored roster and all content matches. Guests reject. */
/* Optional host launch countdown (0..10 seconds); configure before Start.
 * Frontend sessions use ten seconds. Legacy/headless callers default to zero.
 * Nonzero countdowns require peers supporting the appended T status message. */
int ssa_coop_lobby_countdown(SsaCoopLobby *,unsigned seconds);
int ssa_coop_lobby_start(SsaCoopLobby *);
/* Host Start with a partial roster: bind the exact observed roster and derived
 * package identity, freeze admission, compact slots, and recheck guest content
 * before automatically completing this explicit Start request. */
int ssa_coop_lobby_finalize(SsaCoopLobby *,unsigned roster,const uint8_t identity[32]);
void ssa_coop_lobby_close(SsaCoopLobby *);
#endif
