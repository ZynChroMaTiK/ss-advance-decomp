# Shared co-op region events and teleports

Current extension: [environmental hazards](coop-hazards.md) now admits original
proximity doors, water/lava and closing/void hazards through the first fatal tick.
Earlier stage restrictions below describe their delivery boundary; shared
switches and bounded movers also remain available. Co-op stays partial.

The subsequent [mover stage](coop-movers.md) extends the same traversal API with
safe lifts and event-opened doors, while preserving the event/teleport contract
described here.

Entry 17 has progressed from movement-only traversal to existing shared region
events and per-player teleports. **Co-op remains partial; 17/18 retained features
are delivered.** This is a private native development API, not a playable campaign
or a new package/network mode.

`ssa_coop_preview_traverse` accepts the same complete, numbered movement batch as
`ssa_coop_preview_move`. It additionally advances the existing custom active-tick
clock, teleports and one-shot events before moving players, matching the original
campaign phase order. The movement-only API retains its stricter admission and
rejects entries whose custom clock has already advanced.

Any living, registered team player may arm a region. Events keep their authored
order, inclusive bounds, all/any dependencies, delays and one-shot semantics.
Leaving an armed region does not cancel its delay; reentering a completed region
does not refire it. This reuses the existing event evaluator. Ordinary
single-player evaluation continues to use player 0.

Teleport state is independent for each canonical player slot. Successful arrivals
retain the existing authored destination/heading and 30-active-tick cooldown.
The original single-player teleport and its global cooldown are unchanged.
For co-op traversal, a destination must pass the native destination collision
query and explicit player-cylinder clearance. The query checks the destination,
not the route between source and destination. Scenery or another player can
block an arrival; the player then waits in the source sector without consuming a
cooldown. Simultaneous arrivals are resolved in ascending canonical slot order.
No telefrag, damage, new collision shape or player displacement is introduced.

The complete command batch and supported map content are checked before any
clock, event or teleport changes. Pause advances nothing, including cooldowns.
Unexpected native failure poisons the entry via `error_line`; free/rebuild it,
never retry a partially applied step. The new cooldown array is private native
memory and is not serialized into any source, package, checkpoint or protocol.

## Boundaries

Actors/encounters and Ankh completion still reject; the later hazard stage
admits environmental surfaces through the first fatal tick.
Subsequent mover/switch stages admit bounded lifts, original switches and doors
that remain open after their authored switch/event unlocks them.
This stage does not run AI, combat, rewards, audio, campaign progression,
death/retry or inventory carry. Ordinary tick/step, save/checkpoint/exit and live
reload guards remain. Source maps and existing single-player features retain
their full supported scope; this restriction is specific to the private probe.

Closing doors, actor activation and combat need a coordinated update before
they can be admitted. Lift passenger synchronization is now covered by the mover
stage; encounters still have player-0 spawn/activation coupling.
Their damage, death and reward semantics must be settled before networking and
native/SLADE launch integration. No scrapped feature is restored.

## Verification

Build `ssa_coop_controls_check` and the existing native regression targets, then
run `python scripts/test-coop-controls.py`. The [evidence](coop-controls-validation.json)
records 7,920 agreed steps across 44 observer/map combinations: 2/4/16 players,
BSP/convex/wide profiles, two maps each, and Original/Software/Vulkan rendering.

The native checks cover remote-player region activation, all/any dependencies,
delays after leaving a region, one-shot reentry, independent cooldowns, blocked
scenery/player arrivals, ordered contention, unchanged inventory, invalid batches,
pause and ordinary-game isolation. BSP scenery in the original actor pool and
convex scenery in separate static storage are both exercised. The local test
fingerprint includes the shared event state and every teleport cooldown; it is
not a network checksum or a full campaign determinism claim.

Movement-only, frozen-entry, admission, campaign browser, arena selection/package
and original replacement multiplayer regressions remain required. The existing
single-player control and encounter gates also verify unchanged doors, lifts,
switches, teleports, activation delays and pause. After those gates pass,
`python scripts/test-coop-controls.py --audit-only` verifies current executable
hashes and records regression report hashes. All 55 backend files still match
both distributions. Asterion, installed packs, ROM, saves and all 33 exclusions
remain preserved; the replacement showcase is later.
