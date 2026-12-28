# Shared campaign direct damage

Entry 17 remains partial; 17/18 retained features are delivered. Private co-op
entries now bind a separate direct-damage policy in the existing combat runtime.
This is a foundation for shared enemy and weapon dispatch, not an enabled combat
loop or a playable co-op campaign.

## Runtime contract

`SsaCombatRuntime.coop_campaign` requires 2..16 registered players and excludes
both arena authority and arena damage mode. The actual runtime and shared damage
record retain their team size. Each accepted hit uses a separate projection of
the original single-player damage routine, preserving its difficulty scaling,
god mode, both armor banks, wrapped arithmetic, body immunity and player timer.
Player inventory health remains canonical and the body health mirror is updated.

Targets must be registered players or owned original enemy types 0xCD..0xD8.
Sources and optional owners must be registered in the same world. Direct sources
are players or original enemies and have no owner. Registered projectile types
0x65..0x69 require a registered player/enemy owner. This only admits attribution
at the damage boundary; projectile allocation, motion, collision and delivery are
not enabled. Existing boss immunity to its own projectile remains intact.

Player-source or player-owner credit produces original campaign rewards in the
shared score and original enemy counters. Enemy-source damage earns no player
reward, even if the surrounding damage record contains stale player credit.
The original target immunity prevents repeat damage/rewards. Source and owner
attribution, shot-hit counts and zero-damage behavior retain original semantics.
Enemy death/group release belongs to actor dispatch, outside this damage API.

The adapter merges enemy hit/kill counters while retaining observer fields,
source globals, player count, frag storage, winner and kill-limit state. It emits
no sound, network packet or presentation callback. Original single-player and
competitive paths continue to use their existing implementation.

The later [friendly-fire policy](coop-friendly-fire.md) supersedes the original
player-hit rejection: self-damage uses original campaign rules, while teammate
hits are successful no-ops by default and use original rules when friendly fire
is enabled. The blast adapter shares this policy, with full read-only preflight.
No arena authority or competitive rewards are inherited.

Both ordinary direct-damage calls and locked combat scopes use the adapter.
Null targets retain the original no-op. Invalid bindings, foreign source/owner,
unsupported classes or conflicting modes reject without damage. Fire commands remain excluded; later milestones admit selected original enemy
controllers. Direct calls in a test world do not run
the session owner's fatal-batch transition, death lifecycle or retry workflow;
the future dispatcher must compose those phases explicitly.

## Verification

Build `ssa_coop_damage_check` and run `python scripts/test-coop-damage.py`.
The initial gate recorded 179,420 comparisons with the
original single-player routine and 968 rejection guards across 44 observer/map
views, 2/4/16 players and BSP/convex/wide maps. It covers difficulty/god mode,
both armor banks, immunity, zero/extreme unsigned damage, all 12 enemy target
types, rewards, repeated hits, owner attribution and locked melee composition.

The fixture temporarily projects registered actor slots as projectile source
types to test attribution only. It does not claim projectile delivery or enemy
AI testing. Inventories, health/body flags/timers, shared score and statistics
match the original routine. Observer state, frag/winner storage and callbacks
remain untouched. Canonical results agree across observers; Original, Software
and Vulkan drawing preserve the compared state.

The existing combat sanitizer suite passes 26,435 assertions on all 16 original
maps, including controller damage, explosions, rewards, death/group release and
callback failures. Two old test initializers now explicitly retain floor policy
zero, and independent map-bound checks were split onto separate lines to satisfy
the existing strict GCC warnings. No warning or sanitizer flag was relaxed.

All earlier co-op, control/encounter editor, arena, browser and multiplayer gates
are rerun. Their audits, followed by `python scripts/test-coop-damage.py --audit-only`,
bind current executable hashes and the sanitizer report's current source hashes.
All 55 backend files match both packages. Asterion, installed packs, ROM, saves,
implemented features and all 33 exclusions remain preserved.

Weapon/projectile dispatch, other enemy controllers, individual death/respawn,
remaining audio, network authority/admission and launch integration remain. The replacement showcase is later.

The current [evidence](coop-damage-validation.json) expands the original gate to
2,325,596 comparisons plus 715,612 protected teammate hits; see
[the friendly-fire milestone](coop-friendly-fire.md) for coverage and limitations.
