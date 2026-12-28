# Shared original co-op consumables

Entry 17 remains partial; 17/18 retained features are delivered. Private traversal
now supports the 20 original health, armor and ammunition pickup definitions:
slots 36..44, 46..47 and 54..62, corresponding to original E1 items 0x2A..0x3D.
This does not add new pickup effects or scenery rewards.

## Runtime contract

Every canonical player may collect an eligible shared item through the original
world contact query. The first eligible player in update order consumes it; a
player already at the applicable cap leaves it available for another player.
Removal uses the existing owned actor/pool release path and happens once.
Collection is independent of the render observer. Original cell-based E1 contact
semantics remain unchanged; there is no new radial pickup distance or line-of-sight
rule. Close items can be collected in the same movement query.

A dedicated private adapter applies the existing PC campaign pickup rules to
each contacting player. This retains original amounts, caps, protection banks,
health bonuses, ammo fill and unowned-ammo storage. It bypasses serial-link pickup
requests without enabling arena authority. Shared collection counts and each
player's health mirror update normally. It adds no score, packet, pickup sound,
notice or alternate-weapon change. Ordinary single-player and competitive pickup
adapters retain their existing behavior.

Existing sector, switch, event and delay conditions may schedule these items.
Any living teammate can arm a sector condition. Conditions arm once, delays use
active ticks and continue after leaving the sector; event/switch timing remains
the existing pre-player phase. The original E1 timer runs before player movement,
and surviving item animations advance in the post-player animation phase.
Consumed items do not respawn during an attempt.

Whole-batch preflight checks pickup/runtime bindings, all admitted actors, original
definition types, condition references, script triggers, ownership and animation
state before mutating anything. Pause and invalid batches consume no clocks or
items. Enemies, kill prerequisites, scripted pickup triggers and Ankh completion
still reject. The later [weapon milestone](coop-weapons.md) adds bounded original
weapon acquisition and passive equip timing.
Strict movement-only traversal still rejects authored gameplay actors.

The first-fatal-tick boundary and [explicit team retry](coop-retry.md) remain in
force. A fresh-entry retry restores original items and authored inventories; it
does not carry collected rewards or a changed runtime map into the new attempt.
Normal game ticks, carry/checkpoint/save, exits and live reload remain blocked.
There is no co-op launch UI, admitted network mode or playable campaign claim.

## Verification

Build `ssa_coop_pickups_check` and the existing regression targets, then run
`python scripts/test-coop-pickups.py`. The [evidence](coop-pickups-validation.json)
records 44 observer/map combinations for 2/4/16 players in BSP/convex/wide maps,
6,160 steps against independent single-player worlds, 880 item visits, and 132
isolated health/armor/ammo contention cases.

Checks compare inventories, collected counts, actor removal, activation clocks,
timer flags and animation state. They cover remote-only sector/switch/event
activation, delayed appearance after leaving the sector, caps, untouched teammates,
invalid content/bindings, pause and observer independence. The contention fixture
moves unrelated items to a distant sector through native world registration so
the original cell-based scan cannot collect neighbors. No contact rule is changed.
Original, Software and Vulkan drawing preserve the compared state.

Three session-owner cases collect an item, reach the fatal boundary using a
legacy void floor injected into the mutable test world, and retry. The new world
restores every original item, the entry inventory and unmodified admitted map;
the same item can then be collected again. This is a retry integration check,
not support for gameplay map edits or live reload.

Movement, controls, movers, switches, hazards, retry, frozen-entry and admission
gates are rerun, along with single-player control/encounter inspectors, arena
selection/packages, campaign browser and multiplayer content agreement. Run their
motion/control/mover/switch/hazard/retry evidence audits in that order, then
`python scripts/test-coop-pickups.py --audit-only` to verify current executable
hashes and bind the regression reports. All 55 backend files match both packages;
source fixtures remain unchanged. These are local native checks, not network
determinism or a manual campaign playthrough.

## Remaining work

Enemy activation/combat, weapon attacks, carry-aware progression,
Ankh completion, individual death/respawn, audio, network authority/admission and
native/SLADE launch integration remain. Asterion, installed packs, ROM, saves,
existing features and all 33 exclusions remain preserved; showcase work is later.
