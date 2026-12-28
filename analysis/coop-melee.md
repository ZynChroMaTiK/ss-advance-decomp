# Private co-op original melee enemies

Entry 17 remains partial: 17 of 18 retained features are delivered. The private
co-op traversal/session probe now supports original D0/thing7 and D5/thing6
controllers alongside CD/thing9. It is not a playable or networked co-op mode.

The native generic enemy runtime performs activation, movement, contact damage,
pain, death, group release and corpse removal. D5 keeps its original jump and
hide/emerge states. No new enemy attacks, authored AI or animation schedules are
introduced. Other generic controllers, including projectile users and bosses,
remain rejected in the complete traversal preflight.

## Shared phase and ownership

All admitted enemies run in authored order after player movement/contact hazards
and before movers. They share the original movement-call counter and existing
nearest-living-teammate projection: squared XY distance at 1/256-unit precision,
with lowest canonical player slot breaking ties. Native queries, collision and
controller attack rules remain authoritative. The render observer has no role
in simulation targeting. Removing an actor cannot skip the next authored slot.

D0/D5 use existing stable `SsaEnemyControlRuntime` storage; CD retains its owned
CD controllers. Preflight checks native bindings, controller state, animation,
idle guards, group state and health overrides before any batch mutation. Generic
target pointers, XY projections and movement-counter bindings are restored after
each step, including errors. Original health overrides apply once after activation.
Converted/draining actors and kill prerequisites remain excluded. The projectile
runtime remains a required native binding, but these admitted controllers do not
create or dispatch projectiles. Presentation callbacks suppress audio.

Contact attacks use the existing private campaign damage adapter. They can reach
the fatal-team boundary; the full tick finishes and future commands reject until
explicit retry rebuilds the authored entry. Pain/death and shared kill rewards
also work when damage is supplied through the existing direct combat adapter;
this does not enable weapon firing. Unexpected runtime failures poison the
session and retain prefix effects rather than allowing a partial-tick retry.

## Enemy activation clearance

The mixed-controller baseline exposed a missing rule in earlier private co-op
activation: ordinary custom campaigns defer an enemy spawn when the player is
strictly within 128 XY world units. Co-op now applies that same rule to every
living teammate. A blocked actor stays dormant, retaining its armed time and
elapsed delay. Clearing one teammate is insufficient while another remains too
close; exactly 128 units permits activation. Pickups are unaffected.

This correction also applies to CD. Its fatal-blast fixture now activates the
enemy outside the clearance radius before moving teammates into blast range.
No single-player behavior or package format changes.

## Verification and remaining scope

`python scripts/test-coop-melee.py` creates source-preserving fixtures for
2/4/16 players, BSP/convex/wide geometry and two maps per controller. The native
gate compares 96,800 steps across 88 observer/map cases, including mixed CD
dispatch, delayed activation, contact damage, pain, shared rewards, death,
corpse removal and D5 hide/emerge. It checks 88 two-teammate clearance boundaries
and six natural melee fatal/retry attempts, plus pause, unsupported actors and
late invalid commands. Original, Software and Vulkan drawing must preserve
simulation state.

The long comparisons replenish target health and inject direct damage at fixed
ticks to reach pain/death. They are controlled integration fixtures, not a full
moving-team campaign playthrough. Fatal tests use natural pursuit/contact.
The [validation report](coop-melee-validation.json) binds current sources,
executables, all 55 matching backend files and regression evidence.

Other enemies, weapon firing/projectile delivery, conversion, kill encounters,
team/self-damage rules, individual player lifecycle, Ankh, carry/progression,
audio, network admission and launch remain unfinished. All 33 scrapped features
stay excluded. Asterion, installed packs, ROM, saves and the later showcase
remain unchanged.
