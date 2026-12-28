# Private co-op environmental hazards

The subsequent [consumable stage](coop-pickups.md) admits original health/armor/
ammo items and verifies their restoration on explicit retry. Enemy gameplay, weapon attacks, carry and progression remain outside private
traversal. Bounded weapon acquisition is described below.


The subsequent [session/retry stage](coop-retry.md) owns the admitted content and
provides an explicit atomic fresh-entry team retry after this fatal boundary.
The low-level traversal API and its free/rebuild requirement stay unchanged.

Entry 17 remains partial; 17/18 retained features are delivered. This extends
`ssa_coop_preview_traverse`, not ordinary game ticks or a playable/networked mode.

Current extension: [original weapon acquisition](coop-weapons.md) now supports
nine original pickups and passive equip timing within the ten-entry queue bound.
Weapon attacks and playable co-op remain unfinished.

## Runtime boundary

Every canonical player runs the original closing-door hazard sampler after
movement and interaction, using the original next-frame counter. Legacy void
floors retain their instant-kill policy; authored surface tags take precedence
over palette indices. The native eight-entry closing list, including its existing
reopening/duplicate behavior, is unchanged. Original proximity doors are admitted:
BSP doors can close after their wait, while convex doors retain their existing
stay-open rule. Event/switch-controlled doors still remain open after unlocking.
Lifts still require full player headroom; no crushing lift behavior is added.

After players and sector movers, one shared lava clock pulses every 30 active
ticks. Each grounded living player in lava receives the original campaign damage
calculation independently: difficulty, armor order, invulnerability and god mode
are retained. Water and airborne players receive no lava damage. This uses the
campaign damage primitive, not the original linked/arena damage branch. It does
not send packets or award score, kills or weapon accuracy; audio and observer
hurt presentation remain outside the probe.

The first fatal tick completes the entire canonical batch, including all players,
movers and artwork clocks, and returns `SSA_COOP_TRAVERSE_FATAL` (2). Every later
traversal call rejects without mutation because a player is dead. This is a
deliberate stop boundary, not a native error: `error_line` remains clear. Only an
explicit free/rebuild restores the admitted entry loadout and zeroed clocks.
No arena-style automatic respawn, death animation, team retry, progression or
checkpoint is inferred. Strict `ssa_coop_preview_move` retains its dry-map scope.

Complete command/player/surface/hazard-list admission still precedes mutation.
Pause consumes no clocks or damage. Unexpected native failure still poisons the
entry and requires rebuild. Actors, unsafe lifts and Ankh completion remain
rejected; normal tick, carry, save/checkpoint, exit and live-reload guards remain.

## Verification

Build `ssa_coop_hazards_check`, `ssa_native_lava_check` and the existing regression
targets, then run `python scripts/test-coop-hazards.py`. The
[evidence](coop-hazards-validation.json) records 9,922 shared steps against an
independent single-player world, covering 44 observer/map combinations with
2/4/16 players, BSP/convex/wide maps, and Original/Software/Vulkan rendering.
Each combination reaches a fatal boundary, rejects another tick unchanged and
explicitly rebuilds the original loadout.

The gate compares every exposed player's inventory and damage timer against the
single-player baseline, preserves the dry player's inventory, and checks shared
map heights and hazard counts. It covers airborne pulses, water, pause, invalid
batches, invalid list counts/sectors and surface tags. Another 154 single-tick
probes compare all four difficulty values, god mode, timed invulnerability and
legacy void floors. The original ROM lava regression also passes.

Door coverage includes a natural BSP proximity open/close cycle and the convex
stay-open rule. An explicit native CLOSE test command then exercises the existing
closing hazard list on every profile. That test command is not a new authored
convex closing behavior. Reopening retains the native hazard list until its
existing removal condition; the co-op result matches single-player.

Earlier co-op gates, single-player controls/encounters, campaign browser,
competitive arena selection/packages and multiplayer content agreement remain
required. After those pass, run the earlier motion/control/mover/switch audits,
then `python scripts/test-coop-hazards.py --audit-only` to bind current executable
and regression report hashes. All 55 backend files match both distributions;
source fixtures are unchanged. These local checks do not prove network determinism
or constitute a manual campaign playthrough.

## Remaining work

Original enemy activation/combat, rewards/carry, shared campaign progression,
individual death/respawn and carry-aware retry policy, audio, network admission
and native/SLADE launch
integration remain. No scrapped feature is restored. Asterion, installed packs,
ROM, saves and existing features remain preserved; the replacement showcase is
still separate and later.
