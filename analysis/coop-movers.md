# Shared co-op lifts and event-opened doors

Current extension: [environmental hazards](coop-hazards.md) now admits original
proximity doors, water/lava and closing/void hazards through the first fatal tick.
Earlier stage restrictions below describe their delivery boundary; shared
switches and bounded movers also remain available. Co-op stays partial.

The subsequent [switch stage](coop-switches.md) adds shared original Use and
switch-opened permanent doors to this same traversal API.

The private co-op traversal API now supports existing lifts with sufficient
headroom and doors opened permanently by authored events. **Entry 17 remains
partial; 17/18 retained features are delivered.** No playable co-op session,
network mode, package kind or launch UI is enabled.

`ssa_coop_preview_traverse` admits a lift only when its highest position leaves
at least the original player's 100-unit body clearance below the ceiling. At this milestone, a door
needed an authored event reference and remained open after unlocking. Subsequent
switch and hazard stages admit original Use and proximity doors, retaining each
profile's native closing policy. Actors still reject.
The stricter movement-only API continues to reject every mover.

Each tick preserves the existing campaign phase order:

1. Advance the shared active clock, teleports and events.
2. Refresh mover contacts and select existing door/lift commands.
3. Update each player in canonical slot order.
4. Advance sector heights through the original mover routine.

Lift contact refresh now synchronizes `motion.z` for every co-op player riding
the platform. Previously it synchronized only player 0. Airborne players retain
their jump/fall state. The single-player path still updates only its original
player, and mover speed, waits, limits and commands are unchanged. This preserves
the original phase relationship: the next contact refresh consumes heights from
the preceding mover step, rather than moving the platform twice or adding a new
passenger physics rule.

All admission checks and the complete command batch precede state changes.
Pause freezes mover waits, event delays, platform heights and player motion.
Invalid commands, unsafe headroom, unsupported doors, mismatched mover counts
and active mover updates reject without mutation. Unexpected native failure
poisons the entry and requires free/rebuild, following the existing private probe
contract. Mover audio is not enabled in this stage.

## Verification

Build `ssa_coop_movers_check` and the existing regression targets, then run
`python scripts/test-coop-movers.py`. The [evidence](coop-movers-validation.json)
records 11,264 agreed steps across 44 observer/map combinations, covering 2/4/16
players and BSP/convex/wide maps. One map uses an automatic lift; the other uses
an event-unlocked lift. Both have an event-opened door.

For every observer and tick, an independent single-player world runs alongside
the co-op world. Platform heights, door heights, mover records, waits, event state
and standing passenger motion match that baseline. All co-op slots ride upward
and downward, with endpoint holds, plus a remote-player jump and landing. Tests
also check pause, invalid batches, unsafe headroom/inconsistent controller rejection,
unchanged inventory, ordinary-game isolation and Original/Software/Vulkan drawing.
These are local deterministic checks, not a new network checksum or manual
campaign playthrough.

The movement, region/teleport, frozen-entry and admission gates remain required,
along with single-player control/encounter, campaign browser, arena selection,
arena package and original replacement multiplayer regressions. After running
them, `python scripts/test-coop-movers.py --audit-only` verifies current executable
hashes and records their report hashes. All 55 backend files still match both
distributions, and source inputs remain unchanged.

## Remaining work

Environmental hazards are now available through the first fatal tick. Co-op
still needs original enemy activation
and combat, inventory rewards/carry, progression, death/retry, networking and
native/SLADE launch integration. No new mover behavior, scripting or other scrapped
feature is added. Asterion, installed packs, ROM, saves and all 33 exclusions remain
preserved; the replacement showcase is later.
