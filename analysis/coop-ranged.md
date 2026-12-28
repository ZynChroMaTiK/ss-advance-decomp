# Co-op original ranged enemies

Entry17 remains partial;17/18 retained features are delivered. Private traversal
now admits all ten original non-boss controllers, adding CF/D1/D2/D3/D4/D6 to
CD/CE/D0/D5. Existing native66,67 and6B projectiles provide their attacks. Bosses
D7/D8 remain rejected. No new AI, attacks, projectile mechanics, authored effects,
source/package/wire/save format or launch mode is introduced.

## Shared execution

An authored ranged controller enables native mutable-pool scheduling at the first
active control tick, even with no player weapon input. Full admission and pause
checks precede that change. Original spawn clearance and event/switch/sector/delay/
kill conditions remain. Created projectiles follow native active-pool order and
can execute in that same enemy phase; swap-last removal retains its original skip.

Before Prion intent, choose the existing nearest living canonical player by XY,
with lowest player slot for ties. Ranged navigation.target is explicitly bound to
that selected player, using the native target-change reset, so original projectile
creation reads the correct body center for pitch. Prion intent retains the existing
native3D hostile-target policy for the attempt. All ten admitted enemies support
the original conversion health boost, drain, speed/range changes and double
controller/animation updates. Contact, bobbing, burst animation events, damage,
pain/death, group release and corpse expiry use existing controllers.

Projectiles keep original zero player owner/weapon and the original shooter in
source. Private combat.coop_enemy_sources[100] records its stable actor slot+1
only during genuine native enemy projectile creation. Allocation/release clears
it. Admission checks projectile class, authored shooter/type mapping, active pool,
canonical bindings and metadata before any batch mutation. The shooter address
remains valid after its actor is cleared or reused. Preserve that native address
semantics; the tag does not freeze the old actor type for damage statistics or
make the reused slot into a player owner.

Campaign combat accepts that proven original source address, independently of
whether it still holds a registered enemy. Enemy shots never acquire player kill
credit, score, hits or Friendly fire protection from a reused slot. Native blast
math still applies independently per player. Player cannon contacts also accept
native66/6B projectile health, alongside existing65/67/69. Enemy cannon contacts
keep their original owner0 termination behavior. Clear incoming player credit
before stepping enemy shots; restore observer/source projections afterward.

Particles4/15, sounds and other presentation remain quiet at the private boundary.
The renderer uses existing assets and animation. Full native pool exhaustion
still advances enemy attack/animation with no allocated projectile; a later attack
can use released capacity. Unexpected native failure poisons the entry rather
than retrying a partial tick. Explicit session retry rebuilds authored/accepted
entry state and clears all shooter provenance. Cancellation preserves the old
fatal world and token. No automatic or individual respawn is inferred.

## Validation

Build ssa_coop_ranged_check and run python scripts/test-coop-ranged.py. The gate
compares264 observer/map cases and290400 independent full single-player scheduler
steps, with1254 observed projectile births,418 damage ticks,132 actual Prion
conversions,264 corpse releases and1848 pause/rejection
guards. It compares enemy bodies, health/drain, state/animation, projectiles and
source correspondence, player inventories and campaign counters. Coverage spans
all six added controllers,2/4/16 players, BSP/convex/wide maps, every observer and
Original/Software/Vulkan rendering.

Additional cases exercise18 projectile hits after shooter retirement,18 after
its slot is reused by a genuinely fired player rocket,18 actual ranged-projectile
fatalities/team retries and36 retry cancellations. Nine full-pool cases cover
all three projectile classes and team sizes, including failed allocation and
later recovery. Canonical provenance clears on release and remains absent on
the player projectile reusing the shooter slot. Eighteen real player-cannon
contacts cover all three enemy projectile classes without granting enemy rewards.

Fixtures reset actor positions and replenish target health in both baseline
worlds; they are not uninterrupted playthroughs. Direct original player damage
initiates death at the first eligible post600 tick, respecting native pain-hit
immunity and difficulty arithmetic. Lifetime tests park a genuine enemy shot
until its shooter expires, then arrange a real collision; they do not extend its
native timeout. Capacity fixtures temporarily freeze the enemy, fill the pool
with real parked player rockets, remove incidental enemy shots through the native
release API, then resume the enemy and release one slot for recovery. These are
explicit fixtures, not altered gameplay or new attacks. Cannon-contact cases
position genuinely fired projectiles to exercise their original collision path.

All 45 Windows targets build. Strict GCC production and new-gate syntax checks
pass. Component ASan/UBSan checks pass: combat 26435, projectiles 37132, enemy
controllers 202356, pickups 10015 and weapons 164997 assertions. The original
native Prion/special-weapon/arena gates and prior co-op/editor/audio/arena/browser/
multiplayer checks pass; the report links audited current regression evidence.
All 55 backend files match both distributions. Unsupported-content probes now
use a still-rejected boss instead of a newly admitted ranged enemy, including
the unsupported destination-advancement case. Test statement formatting was
clarified for strict warnings without changing assertions or compiler flags.
Full native-game sanitizers retain the existing unrelated portability limitation.
Component validation does not claim full-game sanitizer coverage.

Remaining: bosses, individual player lifecycle, remaining audio/device integration,
co-op network admission/synchronization, launch integration and end-to-end play.
Asterion, installed packs, ROM, saves and all33 excluded features remain preserved.
