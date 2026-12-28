#ifndef SSA_MULTIPLAYER_CONFIG_H
#define SSA_MULTIPLAYER_CONFIG_H
#include <stdint.h>
#include <stddef.h>
#include "ssa/player_limits.h"
#include "ssa/arena_rules.h"
typedef struct SsaMultiplayerConfig {
    char name[SSA_PLAYER_NAME_BYTES],address[16],port[6];
    unsigned color,map,players,kills,min_players,rules;
} SsaMultiplayerConfig;
enum { SSA_MULTIPLAYER_CONFIG_BYTES=64 };
void ssa_multiplayer_defaults(SsaMultiplayerConfig *);
int ssa_multiplayer_equal(const SsaMultiplayerConfig *,const SsaMultiplayerConfig *);
int ssa_multiplayer_valid(const SsaMultiplayerConfig *);
/* Hosting uses the local UDP port; the saved Join address is not an input. */
int ssa_multiplayer_host_valid(const SsaMultiplayerConfig *);
int ssa_multiplayer_encode(const SsaMultiplayerConfig *,uint8_t *,size_t);
int ssa_multiplayer_decode(SsaMultiplayerConfig *,const uint8_t *,size_t);
#endif
