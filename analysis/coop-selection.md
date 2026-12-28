# Agreed co-op weapon selection

Entry 17 remains partial; 17/18 retained features are delivered. Private traversal
now accepts original weapon IDs in each canonical player's command, including
carried weapons on maps without weapon pickups. This is a local simulation API,
not a network command, playable co-op mode or editor/launch integration.

## Contract

`SsaCoopMoveCommand.weapon` is zero for no choice or 1..10 for an original weapon.
The entire batch is validated before mutation. Out-of-range IDs reject the batch;
strict movement-only traversal rejects selections and activated selection phases.
Unowned or empty weapons,
disabled controls and the player's existing blocked-view flag make a valid-ID
choice a no-op. Ownership and ammo are evaluated before movement, so a weapon
collected later in the same tick is handled by the original acquisition queue.
Pause neither applies nor remembers the choice. A later active batch must supply
it again. This adds no input queue, cycling algorithm or alternate weapon modes.

An accepted choice sets the existing requested weapon and lower/switch/raise
flags before movement. Existing pickup acquisition and automatic PC priority then
run in their normal weapon phase. Repeated choices and reversals while lowering
follow the original direct selector. Selection itself grants no ownership or ammo.
The existing unlimited-ammo HUD normalization remains part of the passive phase.

The first accepted choice activates passive weapon phases for the whole team
until the attempt is rebuilt. This lets a one-tick command finish its animation on
maps without pickups; subsequent zero choices do not disable it. Maps without
weapon definitions or accepted choices retain their previous traversal behavior.
The activation bit is private native attempt state, not a saved field or new asset
format. Explicit fresh-entry retry clears it and restores authored weapon state.

Observer-local `ssa_native_game_select_weapon`, `cycle_weapon` and `previous_weapon`
now reject private co-op entries without mutation. Co-op callers must submit the
complete agreed batch, bound to the session's generation and tick. Ordinary
single-player and competitive selector behavior remains unchanged.

All earlier no-fire admission checks, queue bounds, fatal-batch rules and save/
carry/reload isolation remain in force. Firing, enemy combat, friendly-fire policy,
progression and network authority are not enabled by selection.

## Verification

Build `ssa_coop_selection_check` and the existing regression targets, then run
`python scripts/test-coop-selection.py`. The [evidence](coop-selection-validation.json)
compares 33,440 steps with independent single-player worlds across 44 observer/map
views, 2/4/16 players and BSP/convex/wide maps. It covers all ten IDs, repeated and
reversed switches, unavailable/empty choices, disabled controls, blocked views,
pause, whole-batch rejection and the observer-local API guards.

Twenty-two cases select a carried weapon while collecting a new one, then compare
the acquisition queue, automatic priority, inventory and equip animation with
single-player. Other players retain their inventories. Full canonical state is
observer-independent; only the legitimate teammate aim flag is excluded from the
single-player comparison. Original, Software and Vulkan drawing preserve state.

Three session-owner cases submit simultaneous distinct player selections, reach
the fatal boundary and explicitly retry. They verify reset of the activation bit,
rejection of stale-generation selection commands and selection in the new attempt.
The void floor is injected only into the test world, not an authoring/reload feature.

All earlier co-op gates and the single-player control/encounter, arena, browser
and multiplayer compatibility gates are rerun. Run their evidence audits in
dependency order, then `python scripts/test-coop-selection.py --audit-only` to bind
current reports and executable hashes. All 55 backend files match both packages;
source fixtures, installed packs, ROM and saves remain preserved.

The later [direct-damage adapter](coop-damage.md) supplies campaign accounting
for registered targets. Weapon attacks still need dispatch, blast and team damage
rules; the competitive arena path remains unsuitable. Enemy gameplay, carry/progression, Ankh completion, individual
death/respawn, audio, authority/admission and launch integration remain. Preserve
Asterion and all 33 exclusions; the replacement showcase is later.
