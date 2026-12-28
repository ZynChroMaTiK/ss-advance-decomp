# Private shared co-op traversal

The subsequent [shared-control stage](coop-controls.md) adds a separate extended
traversal API for region events and per-player teleports. The movement-only API
documented here keeps its original restrictions.

Entry 17 now has a tested shared movement step after team-spawn admission and
frozen-world construction. It remains **partial; 17/18 retained features are
delivered**. This is a private traversal probe, not a playable co-op campaign.
No menu mode, package format, network command or authoring feature is added.

## Supported step

`ssa_coop_preview_move` operates on an independently constructed co-op entry.
The caller supplies one command for every canonical player slot, plus the exact
expected `frame_game.counter`. Each accepted batch advances one 60 Hz movement
step. Commands contain only the original forward/back, strafe and keyboard-turn
bits (`0x3f0`), bounded relative yaw, jump and controls-enabled booleans. There is
no attack, weapon selection, use, pitch or camera-mode command in this probe.

All 2..16 slots move in ascending canonical order. Each slot is authoritative
for its own existing native motion routine. The original ordered peer-push rule
is retained; the render observer does not select which player can move or push.
Each runtime maintains its own camera, jump state and original idle/walk body
animation. Wall sliding and authored scenery collision use the existing native
world queries. Disabling controls uses existing movement decay and jump-edge
handling. The observer selects only the rendered view.

The complete batch, runtime bindings and supported content are checked before
slot 0 changes. Unknown input bits, invalid booleans/yaw/count, stale/future tick
numbers, terminal counter overflow and invalid player bindings reject without
mutation. Pausing returns 0 without consuming input edges or advancing any clock.
Successful calls return 1; invalid input or a native failure returns -1.

An unexpected failure inside native movement/animation can follow changes to
earlier slots. It sets `error_line` and prevents further steps. Free and rebuild
that entry; never retry a partially executed batch. This is consistent with the
existing lower-level movement failure contract, not transactional rollback.

## Admission and isolation

Only dry custom maps without gameplay actors, movers, switches, teleports,
events or Ankh completion are accepted. Authored starting inventory and passive
scenery are retained. Maps containing unsupported gameplay reject as a whole;
the probe never silently freezes an authored encounter while allowing movement.
This restriction applies only to this development API, not to the retained
campaign scope or previously implemented single-player features.

Player movement/body animation, decoration time and material animation clocks
advance. Weapons, combat, pickups, encounter/event clocks, audio, scoring, inventory
carry, story and campaign progression do not run. Ordinary game `tick`/`step`,
arena rules, carry/checkpoint/exit progression and artwork reload remain blocked
by `coop_entry`. The Original renderer skips unallocated HUD/OAM storage for
private co-op entries after their movement counter starts; ordinary games keep
their existing render path and HUDs.

## Verification

Build `ssa_coop_motion_check`, `ssa_coop_entry_check`, `ssa_coop_preview_check`
and `ssa_native_game`, then run:

```powershell
python scripts/test-coop-motion.py
python scripts/test-coop-entry.py
python scripts/test-coop-admission.py
```

The [movement gate](coop-motion-validation.json) covers 2/4/16-player BSP,
convex-cell and wide convex-cell fixtures, two maps per profile and every observer:
44 observer/map combinations and 26,400 agreed movement steps. It compares body,
motion, camera, jump, animation, inventory and shared state after every step,
with independent wall/scenery collision bounds, airborne/landing checks and a
separate close-peer push case for every observer. Invalid batches, unsupported
content, pause, unchanged inventories and ordinary-game isolation also pass.
Original/Software/Vulkan drawing leaves the compared state unchanged.

The initial test exposed an unallocated Original-renderer HUD buffer when the
private counter first advanced; only the co-op render path was corrected. A
collision fixture initially assumed source angle 0 meant native heading 0;
the test now applies the actual source-to-native heading conversion explicitly.
No collision or input rule was weakened to satisfy the fixture.

Source inputs remain unchanged, and all 55 backend files match both installed
build distributions. Frozen-entry and admission gates plus campaign browser,
arena selection/packages and original replacement multiplayer regressions are
recorded with current executable/report hashes in the movement evidence.
After running those gates, `python scripts/test-coop-motion.py --audit-only`
checks their current executable hashes and records the report hashes.
The test fingerprint is a local diagnostic, not a new network checksum or a
claim of cross-machine campaign determinism.

## Remaining co-op work

Before enabling normal campaign simulation, remove observer/player-0 coupling
from supported encounter regions/spawns, teleports and lift passenger syncing,
then verify existing enemy controllers, damage and shared updates. Inventory/
pickup rewards, progression, death/retry and authority contracts still need
implementation and tests. Network admission, transport and native/SLADE launch
integration remain after those semantics are established. The separate showcase
is later; Asterion, installed packs, ROM, saves and all 33 exclusions are preserved.
