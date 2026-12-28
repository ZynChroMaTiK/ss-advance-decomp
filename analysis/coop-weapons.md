# Original co-op weapon acquisition

Entry 17 remains partial; 17/18 retained features are delivered. Private traversal
now accepts the nine original weapon pickup definitions: slots 26..29 and 31..35
(E1 animations 0x20..0x29 except 0x24). Slot 30 is the original chainsaw placeholder,
not an added collectible. This adds acquisition and passive equip timing, not firing.

The later [selection stage](coop-selection.md) adds canonical per-player choices
and activates passive phases on maps without pickups after an accepted choice.
Observer-local selectors reject private co-op entries.

## Runtime contract

The shared pickup adapter applies the original PC campaign rules to the first
eligible canonical player. Original cell-based contact, shared removal and existing
sector/event/switch/delay activation remain unchanged. New weapons enter the
original LIFO pending queue; the original weapon controller grants ownership and
ammo, selects weapons by existing PC priority, and lowers, switches and raises
them. Duplicate guns retain original ammo collection rules. No new weapon mechanics,
pickup effects, alternate modes, sound, notice or network request are introduced.

Before any batch mutation, each player's pending queue plus all still-owned weapon
items must fit the existing ten-entry queue. This deliberately conservative private
admission also counts duplicate and inactive items. It is not a new source-format
or compiler limit. Invalid pending IDs, stale firing/recovery or buffered-fire
state, alternate weapon modes and inconsistent runtime bindings reject unchanged.
Fire command bits remain disallowed; passive steps supply zero held/pressed fire.
Unexpected attack callbacks are errors and poison the entry under the existing
native-failure contract.

This acquisition stage runs passive phases for maps authored with weapon pickup definitions and
continues after those pickups are consumed. Maps without them retain the earlier
traversal behavior until the later selection stage accepts an explicit choice. Each controller uses its own player view gate; temporary combat
observer state is restored after every call. Original weapon animation runs once
per active tick. The original HUD's inventory rule sets requested knife/Colt ammo
to 999 for every player without constructing HUD objects. Ordinary single-player
and arena controller behavior is preserved.

Pause consumes no clocks or items. Strict movement-only traversal still rejects
actors. Existing fatal-batch and explicit fresh-entry retry contracts remain;
there is no carried inventory, checkpoint, automatic respawn or progression.

## Verification

Build `ssa_coop_weapons_check` and the regression targets, then run
`python scripts/test-coop-weapons.py`. The [evidence](coop-weapons-validation.json)
covers 44 observer/map views across 2/4/16 players and BSP/convex/wide maps.
It compares 32,560 shared steps against independent single-player worlds, including
all nine weapons, duplicate ammo and ten overlapping pickups exercising LIFO order.
Original removal ends each contact scan; collection spans successive scans.
Complete inventories and pending stacks, ownership, current/requested weapons,
lower/switch/raise timing and animation frames match. The aim-target flag is excluded
from the single-player comparison because teammates are legitimate ray targets;
the full canonical observer comparison retains it.

Checks also cover unchanged teammate inventories except original unlimited-ammo
normalization, queue overflow rejection, stale fire rejection, invalid batches,
pause, shared collection counts, no attacks/audio/score and all three renderers.
Three session-owner cases reach the fatal boundary with weapon requests still
queued, reject further steps, explicitly retry, verify the exact authored inventory
and all pickups are restored, then collect again. The legacy void floor is injected
only into the test world; this is not support for runtime map edits.
Source fixtures remain unchanged and all 55 backend files match both packages.
The earlier co-op gates and single-player control/encounter, arena, browser and
multiplayer compatibility gates are rerun. Run the earlier evidence audits in
dependency order, then `python scripts/test-coop-weapons.py --audit-only` to bind
their current reports and executable hashes.

## Remaining work

Weapon attacks, enemies/combat, carry-aware progression, Ankh completion, individual
death/respawn, audio, network authority/admission and native/SLADE launch integration
remain. This is not playable or networked co-op. Asterion, installed packs, ROM,
saves, existing features and all 33 exclusions are preserved; showcase work is later.
