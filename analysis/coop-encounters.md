# Private co-op shared encounter progress

Entry 17 remains partial: 17 of 18 retained features are delivered. Existing
`afterKills` conditions now work in private co-op traversal for supported
CD/D0/D5 enemies and fixed original pickup placements. The source format,
SLADE encounter inspector and compiler already support these conditions; their
contracts and package formats remain unchanged.

## Counting and activation

At the active control phase, each activated authored enemy contributes at most
one defeat. An existing native actor with an initialized controller and health
at or below zero is defeated; its latched flag survives corpse removal. Dormant
actors and pickups never count. Progress uses authored actor slots, independently
of player credit, score, frag storage and damage statistics. CD self-detonation
therefore counts even though it gives no credited kill or shared score reward.

The count follows the ordinary custom-campaign rule. A death during enemy
simulation becomes visible at the next active control phase; damage applied
between ticks is observed at the upcoming phase. Pausing does not latch deaths,
arm dependants or consume delays. Rejected batches change none of these fields.
The complete preflight accepts only the existing 0..64 threshold range and
validates defeat flags, rejecting false defeated flags on dormant actors,
healthy enemies or pickups before applying any progress.

Thresholds combine with the existing event, switch and sector conditions. Any
living teammate may satisfy a sector condition. Once armed, the existing active-
tick delay continues; enemy spawn clearance still waits until every living
teammate is at least 128 XY units away. Clearing that obstruction retains the
armed time. Counts cannot increase again when a corpse expires, and thresholds
above the available count remain dormant rather than being silently reduced.

These are existing bounded encounter conditions, not new objectives, object
drops, rewards, scripting, branching or persistent campaign variables. Pickups
remain at authored positions and retain original effects and shared collection.
Supported enemy controllers, damage, animations and rewards remain unchanged.

## Session boundaries

A fatal tick still completes the batch and freezes further stepping. Explicit
retry rebuilds the exact authored entry: defeat flags, armed times, waves,
collected pickups and shared score reset with the rest of the native world.
There is no individual respawn, mid-level save, carry or campaign advancement.
Unexpected runtime failures retain the existing poisoned-session contract.
Ordinary single-player and arena control paths are unchanged.

## Verification

`python scripts/test-coop-encounters.py` creates source-preserving fixtures for
2/4/16 players and BSP/convex/wide geometry. Across 44 observer/map cases, its
native gate compares 44,000 steps against ordinary single-player simulation:

- 132 defeated enemies, including 44 uncredited CD self-detonations;
- exact defeat flags, activation/armed times, actor state, score and pickup effects;
- 22 combined switch/event/sector/delay/clearance cases;
- 44 conditional pickup contacts, with unreachable thresholds 4 and 64 staying dormant;
- preserved counts after every corpse is removed;
- paused and rejected batches with pending deaths, and invalid defeat flags;
- three fatal/retry cases after shared progress and pickup collection;
- Original, Software and Vulkan drawing without simulation mutation.

The fixtures replenish player health and use direct credited/uncredited combat
calls to exercise later waves. They do not implement weapon firing or establish
a full campaign playthrough. The [validation report](coop-encounters-validation.json)
binds current sources, executables and regression evidence, and verifies all 55
backend files still match both native/editor distributions.

Other enemies, weapon/projectile dispatch, conversion, team/self-damage rules,
individual player lifecycle, Ankh, carry/progression, audio, co-op network
admission and launch remain unfinished. All 33 exclusions remain; Asterion,
installed packs, ROM, saves and the later replacement showcase are preserved.
