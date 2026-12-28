# Gradual lava damage

Implemented 2026-10-28 in the native campaign simulation.

Original Rome floor color35 and authored architecture surface2 use 10 base
damage per30 active simulation ticks (half a second at60Hz), replacing instant
death. This is a shared pulse clock, not a render-frame clock or an exposure
timer per actor. Normal combat difficulty scaling, armor absorption, god mode,
hurt gating, feedback and death controllers still apply. The clock resets with
level construction and stops during pauses and completion.

Only living players and owned CD..D8 enemies whose feet touch the live lava
floor receive damage. Airborne actors, dead actors, hidden encounters, pickups,
projectiles and external scenery are excluded. Player body flag80 remains valid;
only enemies use that bit for dormant visibility. No extra simulation slots or
world bodies are allocated.

The damage call temporarily clears shot-hit and player reward credit, then
restores both even on failure. Enemy deaths still increment enemy defeat counts
and run normal controller/group handling. Lava therefore supports kill-gated
custom progression without claiming that the player's weapon hit the victim.

An explicit floor policy reaches both player and enemy hazard adapters. Zero
preserves recovered behavior for standalone callers; the campaign policy defers
lava to the host. Authored architecture additionally bypasses palette-derived
floor hazards in favor of explicit materials. Original black255 pits and mover
hazard samples remain lethal. The four original arenas contain zero floor35
sectors; their simulation policy and network protocol remain unchanged.

Validation:

- Release game and `ssa_native_lava_check` builds passed.
- CTest `native_lava`, `native_lava_ce`, `native_lava_d1` passed, exercising both
  CD and generic enemy controller paths with real Praetorian Fort pools69/75.
- Checks cover repeat pulses, player/body health synchronization, airborne and
  dry-floor protection, paused clocks, armor, authored dry/water/lava tags,
  enemy deaths without score, player death lifecycle, recovered default instant
  death, preserved pit/mover deaths, and all four arenas' lack of lava sectors.
- Authored material tests use controlled tags on the native fixture; they are
  not a complete custom-campaign playthrough.
- Installed game passed a60-frame hidden-window Vulkan launch smoke at480x320.

The ROM, installed mod archives, cache formats and arena protocol are unchanged.
