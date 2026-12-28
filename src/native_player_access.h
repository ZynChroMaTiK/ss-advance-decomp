#ifndef SSA_NATIVE_PLAYER_ACCESS_H
#define SSA_NATIVE_PLAYER_ACCESS_H

#include "ssa/native_game.h"

/* Internal storage mapping for an already validated canonical player slot.
 * The observer occupies the dedicated local members; other players keep their
 * canonical index in the remote arrays (there is no packed/shifted index).
 *
 * Callers own lifetime, roster bounds and runtime-binding validation. These
 * accessors also serve construction and teardown, so they must not require a
 * loaded world or fully initialized bindings, mutate state, or remap slot IDs.
 * Returned pointers are borrowed from g. Const access never casts away const.
 */
static inline SsaPlayerRuntime *ssa_native_player_runtime(SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->player:&g->remote_players[slot];}
static inline const SsaPlayerRuntime *ssa_native_player_runtime_const(const SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->player:&g->remote_players[slot];}

static inline SsaPlayerGameplay *ssa_native_player_gameplay(SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->gameplay:&g->remote_gameplay[slot];}
static inline const SsaPlayerGameplay *ssa_native_player_gameplay_const(const SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->gameplay:&g->remote_gameplay[slot];}

static inline SsaWeaponRuntime *ssa_native_player_weapon(SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->weapon:&g->remote_weapons[slot];}
static inline const SsaWeaponRuntime *ssa_native_player_weapon_const(const SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->weapon:&g->remote_weapons[slot];}

static inline SsaAlternateWeapons *ssa_native_player_alternates(SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->alternates:&g->remote_alternates[slot];}
static inline const SsaAlternateWeapons *ssa_native_player_alternates_const(const SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->alternates:&g->remote_alternates[slot];}

static inline SsaActorAnimation *ssa_native_player_animation(SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->player_animation:&g->remote_animation[slot];}
static inline const SsaActorAnimation *ssa_native_player_animation_const(const SsaNativeGame *g,unsigned slot)
{return slot==g->local_player?&g->player_animation:&g->remote_animation[slot];}

#endif
