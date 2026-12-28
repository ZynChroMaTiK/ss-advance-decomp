# Stationary kamikaze death explosions — 2026-12-26

Classic kamikazes now clear horizontal knockback when health reaches zero or
their detonation state begins. Their own death sprite supplies the explosion
animation, so carrying lethal-hit velocity made the explosion slide. A shared
internal helper clears existing momentum after damage, prevents lethal blasts,
shotgun hits and werebull contacts from adding it back, and runs before both
singleplayer and co-op enemy movement. The controller's event bridge also clears
momentum on proximity detonation, which can begin while health is still positive.

Living kamikazes retain knockback. Other enemies and player corpses retain their
lethal-hit motion. Damage, health, blast ranges, chain bonuses, animation timing,
vertical motion, corpse lifecycle and the 60 Hz simulation remain unchanged.
Rendering, audio and menu code are untouched by this task.

Gameplay revision9 uses private SSACSP13/SSACOR11 descriptors. SSACSP12/COR10
retain revision8, including its shotgun impulses and moving kamikaze deaths.
Earlier revisions retain their behavior. The guest catalogue includes an
explicit revision8 group, and package round trips and identity matching cover
both base and custom campaigns. New-policy co-op sessions require updated peers.
Saved preferences, entity fields and command/wire layouts are unchanged.

Both main and no-Vulkan Release games build. Each build passes:

- 37,048 kamikaze checks, including six difficulties, chain order, prior momentum,
  proximity detonation, fixed death positions, co-op observers and Friendly fire.
- 10,627 explosion checks, including living/lethal actors, size scaling, walls,
  player deaths, old revision behavior and actual rocket-triggered explosions.
- 39,239 shotgun checks for Original/Enhanced weapons and old/current policies.
- 14,949 werebull checks, retaining old lethal kamikaze motion explicitly while
  verifying the new exception and unchanged player kicks.

Linux ASan/UBSan/leak runs pass all four suites. Native corpse lifecycle passes
10,086 checks. The full co-op frontend passes, including catalogue revisions,
launch/admission, controls, solo and base-campaign transitions, loaded content,
84 renderer checks, 140 resident draws and 686 borrowed-world checks. These are
controlled fixtures, not physical display/LAN/listening or input-only campaign
playthrough acceptance. No full-engine sanitizer or performance claim is made.

The initial stationary test incorrectly pinned every victim to its pre-combat
position. Living victims may survive an earlier blast and move; the corrected
test fixes each victim's first death position and verifies subsequent ticks.
The first werebull test still expected the old moving death; its exact old-policy
assertions are retained alongside the new-policy stationary assertion. Both
failure logs remain archived. Initial projected-target initialization warnings
were resolved with explicit zero initialization; the diagnostics are preserved.

All 525 protected ROM/mod/save inputs and the 122-file shotgun evidence archive
match their hashes. Before/after sources and executables, checks and diagnostics
are in `build/stationary-kamikaze-2026-12-26`. Its `seal.py --check` verifies the
manifest without rewriting it. Detailed results are in
`analysis/stationary-kamikaze-validation.json`.
