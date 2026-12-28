# Co-op original cannon

Entry 17 remains partial; 17/18 retained features are delivered. The private
co-op runtime now admits original weapon 10/type67 alongside weapons 1-6. Prion,
bomb and Time Strike (7-9) remain selectable but reject fire. This adds no weapon
definitions, projectile mechanics, package format, wire command or launch mode.

## Native execution and attribution

Use the existing weapon controller, aimed creation, ballistic cannon flight,
wall reflection, rolling-floor policy, penetration budget and terminal blast.
Shared mutable-pool scheduling, authored-slot retirement, late weapon creation,
quiet presentation and full-pool recovery follow the rocket milestone. Cannon
and rocket fire both latch the private projectile phase. A read-only weapon mask
admits stored attacks for 1-6 and 10, including buffered shots, without admitting
7-9. Passive capture for map advancement still requires settled weapon state.

The original cannon runtime consumes incoming credit during penetration, before
its explosion credit phase. Project the actual cannon owner's hit counter and
credit into each private step and restore the surrounding damage fields afterward.
Keep original shared enemy rewards/counters, per-weapon hits and shot totals;
never inherit the render observer's identity. Ordinary single-player and arena
projectile execution is unchanged.

Original self-damage and the agreed Friendly fire setting apply to both contact
damage and explosions. Protected teammates retain health but still participate
in the native collision and penetration calculation. No new pass-through or
penetration rule is introduced. A fatal direct contact can leave its cannonball
alive at the team-fatal boundary; explicit retry rebuilds the entry and clears it.

Player-owned cannon contacts can also damage owned type65/67 projectiles, as the
original runtime does. These contacts earn no enemy rewards. Other source/target
pairings remain rejected. Actor activation health is canonical: a projectile hit
after its own update keeps its old cached controller health until its next step.
Preflight permits this native transition while checking canonical health bounds,
bindings, type/weapon identity and complete bounce scratch before mutation.

Static custom scenery retains the existing policy of obstructing walking bodies
without intercepting shots. Original flag1 scenery retains its native cannon
contact exemption. No scenery destruction or new collider behavior is added.

## Validation

Build `ssa_coop_cannon_check` and run `python scripts/test-coop-cannon.py`.
The gate covers 44 observer/map cases and 31,680 independent native single-player
scheduler comparisons across 2/4/16 players and BSP/convex/wide maps. Compare 352
shots, 1,922 bounces, 14,674 rolling steps and 238 contact-health reductions, including
ammo, weapon timing, flight bodies, shared kills, hits and score. All 44 cases
observe actual reuse of an authored pickup/corpse slot. Draw live cannonballs
through Original, Software and Vulkan without changing simulation state.

Another 44 teammate cases cover protected contacts and enabled direct-contact
fatality, with 22 explicit retries. Protected-contact terminal blasts also test
original self-damage. Three full-pool cases exercise real firing, no-ammo/no-shot
exhaustion, original swap-last scheduling and recovery. Six explicit projectile
contacts cover cannon against rocket/cannon, including the delayed cached-health
refresh. Unsupported player/rocket damage against these targets rejects unchanged.
The 273 atomic guards also cover source/weapon identity, bounce scratch, rolling policy,
unsupported buffered fire and paused input.

Long comparisons control target positions and replenish player health. The
single-player oracle uses its full scheduler with quiet presentation and explicit
incoming shooter credit for cannon penetration. Non-shooting teammates are placed
outside the comparison path; a first wide-map fixture exposed an actual protected
teammate contact that had no single-player counterpart. The corrected fixture
keeps those contacts in their dedicated policy cases. Floor probes place a live
ball at floor contact in both worlds; capacity fixtures park real fired bodies.
These are controlled comparisons, not uninterrupted campaign playthroughs.

Run the existing regression gates, then `python scripts/test-coop-cannon.py
--audit-only` to bind [current evidence](coop-cannon-validation.json). Component
ASan/UBSan gates retain strict flags: combat 26,435; pickups 10,015; enemy
controllers 202,356; weapons 164,997; projectiles 37,132 assertions. All 38 Windows
targets built. Existing co-op/editor/audio/arena/browser/multiplayer gates and
source/executable audits pass; 55 backend files match both distributions.
Full native-game sanitizer remains blocked
by prior unrelated portability issues.

Weapons 7-9, remaining original enemy controllers, individual lifecycle, remaining
audio/devices, networking and launch integration are still unfinished. Preserve
the 33 exclusions, installed packs, Asterion, ROM and saves. No playable-co-op or
18/18 completion claim; the replacement showcase remains later.
