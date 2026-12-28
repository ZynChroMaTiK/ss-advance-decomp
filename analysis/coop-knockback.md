# Private co-op original CE knockback

Entry 17 remains partial; 17 of 18 retained features are delivered. Private
traversal now admits original CE/thing11 alongside CD/thing9, D0/thing7 and
D5/thing6. It uses the existing CE activation, navigation, contact damage,
knockback, pain, death, group release and corpse controller. No new enemy AI,
attacks, projectile behavior, animation schedule or source/package format is added.

## Contact and movement

The existing shared enemy phase runs in authored order after player movement
and before sector movers. Pursuit selects the nearest living canonical teammate;
ties retain the lowest slot. CE damage and push instead use the player body that
actually blocks movement. A retained waypoint can lead into a teammate other
than the current pursuit target. The original heading/cone/speed calculation is
unchanged. A separate private contact flag selects that body without enabling
Prion targeting or converted combat. Ordinary single-player and arena settings
remain unchanged.

CE's push is written after player movement and is consumed at the next active
player phase. A per-player transient tag lets this enemy impulse survive the
ordinary multiplayer peer scan. Existing ordered peer pushes retain priority:
the last nearby teammate wins, clears the enemy tag and supplies its original
push. Untagged peer impulses still reset at the following scan. With no nearby
peer, enemy impulses use the original decay and movement-vector calculation;
the tag clears when the impulse reaches zero. This is transient simulation state,
not input, a network protocol field or saved campaign state.

Pause and whole-batch rejection preserve pending impulses. Preflight rejects
invalid tags before changing any player. Fatal contact finishes the existing
batch and freezes stepping; explicit session retry creates fresh controllers,
players and zero pending impulses. Existing encounter counts, spawn clearance,
health overrides and shared rewards apply to CE just as to other admitted enemies.
Loop-sound ownership is maintained by the controller, but private traversal
still suppresses presentation audio.

## Verification

`python scripts/test-coop-knockback.py` preserves its source fixtures and covers
2/4/16 players, BSP/convex/wide geometry and Original/Software/Vulkan drawing:

- 48,400 single-player comparison steps over 44 observer/map cases;
- 264 contact-damage ticks, 44 corpse releases and mixed CE/CD dispatch;
- 44 all-teammate spawn-clearance boundary cases;
- 22 contact-versus-pursuit fixtures, next-phase impulse consumption, pause,
  late-command/tag rejection, peer priority and subsequent peer-impulse reset;
- three actual-contact fatal/retry cases, including fresh impulse state.

The long baselines reset target position and impulse before each tick because
ordinary single-player and private co-op place enemies on opposite sides of the
player phase. They replenish health and inject direct damage for pain/death.
Separate controlled-waypoint fixtures exercise actual contact and movement
without resetting the push. These are bounded integration checks, not an
uninterrupted campaign playthrough or a claim about every natural approach path.

Original CE/D3/D4/D5/D6 tests pass 11,994 ROM comparisons and 180,884 sanitizer
assertions. Generic enemy integration passes 202,356 assertions on all 16 maps;
player integration passes 188,189 and combat integration passes 26,435.
The generic sanitizer harness now compiles its actual component dependencies
instead of globbing unrelated frontends; strict warnings and sanitizers remain
enabled. Test projections include the added native fields, and old omitted
initializer fields are explicitly zeroed. No production validation was relaxed.

The [delivery report](coop-knockback-validation.json) binds sources, native
executables, prior co-op/editor/arena/browser/multiplayer regression evidence and
the unchanged 55-file backend distributions.

Remaining enemy controllers, weapon/projectile dispatch, conversion,
team/self-damage rules, Ankh, individual player lifecycle, carry/progression,
audio, co-op network admission and launch remain unfinished. Asterion, installed
packs, ROM, saves and all 33 scrapped exclusions remain intact.
