# Shared original switches in co-op traversal

Current extension: [environmental hazards](coop-hazards.md) now admits original
proximity doors, water/lava and closing/void hazards through the first fatal tick.
Earlier stage restrictions below describe their delivery boundary; shared
switches and bounded movers also remain available. Co-op stays partial.

The private traversal API now supports the existing line switches from every
canonical player slot. **Entry 17 remains partial; 17/18 retained features are
delivered.** This does not enable a playable co-op campaign, network mode or
native/SLADE launch UI.

`ssa_coop_preview_traverse` accepts the original Use bit, `0x10000`, alongside
its existing movement keys. The movement-only API keeps its old `0x3f0` mask.
Commands still require every player slot, the exact expected tick and complete
preflight before state changes. Disabled controls suppress Use, and pause consumes
neither the command nor any simulation clock.

Use runs at the original post-movement interaction phase. Each player uses its
own interaction scratch, facing and view gate. The existing native 64-unit query
provides ordered line contacts, including the original sweep behavior around
solid walls; this stage does not add a different line-of-sight rule. Contacts
are dispatched through the existing level runtime and one-shot switch latch.
The native latch updates the admitted on-texture slot and invokes the existing
custom map trigger once. Held or repeated Use, including simultaneous users,
cannot fire an already latched switch again. Players execute in canonical slot
order, independently of the render observer.

Doors controlled by either switches or events are admitted because the existing
custom controller keeps them open after unlocking. Lifts retain the previous
headroom restriction. Switch-dependent events and mover decisions run at the next
pre-player phase, preserving the single-player timing. The immediate PC Use policy
does not wait for a weapon attack animation. No switch sound, custom actor
interaction, scripting or new mover behavior is introduced.

## Verification

Build `ssa_coop_switches_check` and the existing regression targets, then run
`python scripts/test-coop-switches.py`. The [evidence](coop-switches-validation.json)
records 7,920 shared steps and 7,920 corresponding single-player baseline steps,
covering 44 observer/map combinations, 2/4/16 players and BSP/convex/wide maps.

Checks include remote-only and simultaneous activation, insufficient reach,
facing away, disabled controls, each player's own view gate, held/repeated Use,
exactly one trigger callback, invalid-batch/pause isolation and interaction-scratch
admission. On-texture indices, the complete mutable map, switch records and mover
records match the independent single-player world after every tick. A switch
opens a door directly and releases a lift through an existing delayed event.
Original/Software/Vulkan render without changing the compared state. Inventory,
ordinary tick/carry isolation and existing map-controller contracts are preserved.

The earlier co-op admission, entry, movement, region/teleport and mover gates
remain required, alongside single-player control/encounter, campaign browser,
arena selection/packages and original replacement multiplayer regressions.
After they pass, `python scripts/test-coop-switches.py --audit-only` checks current
executable hashes and records the report hashes. All 55 backend files match both
distributions, and the source fixtures stay unchanged. These are local native
checks, not a manual campaign playthrough or a network determinism claim.

## Remaining scope

The later hazard stage admits original proximity/closing doors and environmental
damage. Insufficient lift clearance, actors and Ankh completion still reject. Combat, enemy activation, rewards/carry,
progression, death/retry, audio, network admission and launch integration remain.
Ordinary game ticks, checkpoints/saves, exits and live reload stay blocked for
these private entries. Asterion, installed packs, ROM, saves, existing features
and all 33 exclusions remain preserved; the replacement showcase is later.
