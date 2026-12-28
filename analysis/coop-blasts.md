# Shared campaign blast planning

Entry 17 remains partial; 17/18 retained features are delivered. The private
campaign combat adapter supports enemy-owned and player-owned blasts with the
chosen [self-damage/friendly-fire policy](coop-friendly-fire.md). This is a damage-boundary implementation, not
weapon firing, projectile delivery, enemy AI or a playable co-op loop.

## Contract

Source/owner registration and original class restrictions follow the
[direct-damage adapter](coop-damage.md). Origin must be the registered source.
`include_players` must be exactly zero or one. Player-owned blasts may include
players: original self-damage stays enabled and teammate damage follows the
friendly-fire toggle, default off. The earlier blanket rejection was superseded
by the [friendly-fire milestone](coop-friendly-fire.md). Direct/scoped damage
shares the same policy; no attack dispatcher is implied.

For admitted blasts, retain original active-pool order, source exclusion, hidden
body filtering, strict squared-radius bounds, zero-radius reject-table checks and
boss exclusion, wrapped attenuation, and boss immunity to its own projectile.
Radial blasts do not gain a new line-of-sight check. Damage then uses the existing
co-op campaign rules for armor, difficulty, immunity, statistics and shared rewards.

Co-op evaluates the original single-player formula independently for each target.
The original 0x67 radial player reduction applies once to each player. It cannot
compound through earlier players, reduce later enemies or depend on an out-of-range
player's position in the pool. This deliberately removes cross-target coupling
from the new team mode; it is not a claim of byte-identical whole-pool single-player
execution. The original helper and existing modes retain their original running
damage behavior. No author-configurable projectile behavior or new asset format is
introduced.

Build a bounded, read-only plan of at most 100 target/amount pairs before applying
any hit. Validate all selected target projections and player eligibility, including
late invalid targets and reject-table failures. No health, score or damage counters
change if planning fails. No allocation or external callback occurs during planning
or application. Application follows the planned order under the existing combat/
player/spawn locks. Unexpected native failures retain the existing partial-effect
error contract; no rollback or automatic retry is inferred.

Malformed player bodies cannot bypass enemy-only admission by claiming an enemy
type. Actor or projectile dispatch, deaths/group release, session fatal transitions,
audio, saves, progression and network authority remain outside this API.

## Verification

Build `ssa_coop_blasts_check`, then run `python scripts/test-coop-blasts.py`.
The [evidence](coop-blasts-validation.json) covers 44 observer/map views with 2/4/16
players and BSP/convex/wide maps: 50,864 blast plans, 790,704 original single-target
evaluations, 616 rejection guards, 88 boss-immunity cases and 44 reversed-pool
comparisons. Direct and scoped calls both run. Health, inventories, timers, body
flags, score and counters match independent calls to the original blast and damage
routines. Observer/frag/winner fields stay untouched; no audio/network callback fires.

Fixtures cover zero/strict-radius boundaries, maximum unsigned radius, hidden and
immune targets, armor/difficulty/god mode, enemy rewards, synthetic registered 0x67
source attribution, late malformed sectors/targets, invalid origins/owners/options,
and both friendly-fire settings for player-owned blasts including players. Synthetic projectile
sources test damage attribution only. Original, Software and Vulkan drawing preserve
the compared state. Fire commands remain excluded; later milestones admit selected original enemy
controllers.

The original combat ASan/UBSan gate passes 26,435 assertions on all 16 original maps
with its strict compiler flags unchanged. All prior co-op and editor/arena/browser/
multiplayer gates are rerun. Audit their reports in dependency order, then run
`python scripts/test-coop-blasts.py --audit-only` to bind current executable hashes
and the sanitizer report's current source hashes. All 55 backend files match both
packages; source fixtures, Asterion, installed packs, ROM and saves remain preserved.

Weapon/projectile dispatch, other enemy controllers,
individual death/respawn, audio, network admission and launch integration remain.
All 33 exclusions remain intact; the replacement showcase is later.
