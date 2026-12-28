# Private co-op session ownership and team retry

The subsequent [consumable stage](coop-pickups.md) admits original health/armor/
ammo items and verifies their restoration on explicit retry. Enemy gameplay, weapon attacks, carry and progression remain outside private
traversal. Bounded weapon acquisition is described below.


Entry 17 remains partial; 17/18 retained features are delivered. The private
`SsaCoopSession` API now owns an admitted campaign/team-start snapshot and one
stable-address native game. It adds explicit retry after the first fatal tick,
building on the [hazard boundary](coop-hazards.md). It does not enable a playable
co-op mode, campaign progression, network messages or a launch/retry menu.

Current extension: [original weapon acquisition](coop-weapons.md) now supports
nine original pickups and passive equip timing within the ten-entry queue bound.
Weapon attacks and playable co-op remain unfinished.

## Contract

Open takes a private co-op preview, map index, observer and borrowed immutable ROM.
It copies and validates the campaign/starts, then constructs the native entry
before publishing the opaque session handle. The caller may release the preview
bytes immediately after success. Cancellation, invalid content or construction
failure leaves the output handle empty. The ROM must remain alive until close.

Every step carries both an attempt generation and an expected simulation tick.
Generations start at 1; each successful retry increments the generation and
resets the tick to 0. Stale generations and ticks reject unchanged. Generations
never wrap. They are scoped to the local session handle, not a wire protocol or
a global session identity; future networking still needs its own admission and
session binding.

Traversal retains its complete-batch, pause and first-fatal-tick behavior.
The wrapper latches a fatal state, stopping further steps. An explicit retry may
then rebuild this exact map, observer and team from the owned admission. It
restores each player's authored starting loadout and canonical start, resets
the entire world and its clocks, and carries no inventory or mid-level state.
Retry is unavailable while alive or after an unexpected native simulation error.
An error requires close/open; it is never disguised as a player death.

Retry constructs the candidate at a separate stable address while keeping the
old game alive. Cancellation checkpoints run before construction and after the
candidate is complete. Until both pass, the original game, its allocations,
identity, generation and tick remain unchanged and can still be inspected or
drawn after the call. Success publishes the candidate and retires the old world;
there is no structure copy that could invalidate native internal pointers.
Borrowed game pointers expire only after successful retry or close.

The owner rejects mutating reentry, including step/retry/close from cancellation
callbacks. Read-only session information remains available during construction;
the game accessor is unavailable while mutation is active. Calls are synchronous
and require external thread serialization. This is a local explicit operation,
not an automatic respawn, host authority rule, team vote or checkpoint system.

Low-level `ssa_coop_preview_traverse` remains unchanged. Its callers may still
manage their own explicit free/rebuild. The owner does not add actor support or
bypass ordinary tick, carry, save, exit or reload guards. Admitting a map with
unsupported actors does not make it traversable.

## Verification

Build `ssa_coop_retry_check`, then run `python scripts/test-coop-retry.py`.
The [evidence](coop-retry-validation.json) covers 44 observer/map combinations
for 2/4/16 players in BSP, convex and wide convex profiles. It runs 10,604 steps
and 88 successful retries, with 88 retry cancellations, all 12 open cancellation
checkpoints and six native construction failures injected into a test-owned ROM
copy. The actual ROM file is never modified.

Each case kills a remote player through actual lava or the native closing hazard
list while another teammate remains alive. It then verifies fatal latching,
unchanged failed/cancelled attempts, reentry rejection, a different native game
address on success, unchanged content identity and exact fresh-entry map/player/
inventory/clock fingerprints. Two consecutive retries exercise generations 1,
2 and 3; an old tick-0 command cannot run in the next attempt. Invalid opens,
attempting to overwrite a handle, live retry, stale ticks, invalid commands,
pause, poisoned-game rejection and idempotent close are also checked.

The session continues after freeing and overwriting the caller's source buffer.
Original, Software and Vulkan rendering pass after replacement; failed attempts
retain a drawable world. All 55 backend files match both packaged distributions,
and source fixtures remain unchanged. A transient Windows journal rename denial
during fixture creation was resolved by moving the temporary source outside the
build tree; compiler and transaction validation were not weakened.

The hazard gate is rerun against its unchanged implementation. The new owner is
an additive core module; prior gameplay, renderers, package formats and tools are
unchanged. The audit checks current executable hashes for all earlier co-op,
single-player editor, campaign browser, arena and multiplayer evidence. Run the
hazard audit, then `python scripts/test-coop-retry.py --audit-only` after producing
the reports. No network determinism or manual campaign playthrough is claimed.

## Remaining work

Original enemy activation/combat, pickup rewards and carry, shared campaign
progression, individual death/respawn handling, audio, network authority/admission
and native/SLADE launch integration remain. The explicit fresh-entry retry policy
does not settle those contracts or any future carry-aware retry. Asterion,
installed packs, ROM, saves, existing features and all 33 exclusions remain
preserved; the replacement showcase is later.
