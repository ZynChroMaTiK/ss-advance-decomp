# Original items in custom arena previews

Entry 16 remains partial. Private compiled arenas now support placed original
pickups and the original multiplayer item-pad replenishment controller. Runtime
mod registration and SLADE Compile/Play Arena controls
remain pending. The roadmap remains 16/18 delivered; co-op is still pending.
The later [source-launch milestone](custom-arena-source.md) supports saved
folders/GRO with an explicit arena map ID.

## Authoring

Use type **102, Pickup**, with a registered `ssa.pickup` definition and an existing
supported `baseType`. The original amounts, eligibility, animations and effects
apply. The campaign Ankh (base type 48), custom effects/artwork bindings and
encounter groups are rejected. Placements are floor-relative at height zero,
strictly inside a cell, with the existing pickup headroom and 64-actor limits.
Placed pickups begin active and are consumed normally. They do not each acquire
a new respawn timer.

For replenishment, place type **3, Arena item spawn pad**, and select one original
ROM schedule in the map definition:

```json
"gameplay": {
  "title": "My arena",
  "arenaRespawn": 12
}
```

Schedules 12, 13, 14 and 15 select the four original arena schedule rows. This
choice is independent of texture family. It changes neither the actual custom
map nor its protocol slot. There are no custom schedule entries or new pickup
effects. Omit `arenaRespawn` when there are no pads; an explicit zero also means
disabled. A nonzero schedule requires 1..64 pads. Pads may exist without initial
pickups, and initial pickups may exist without pads.

Pad order follows saved UDMF order. Every pad must be floor-relative at height
zero, strictly inside a sector with 48 units of boundary clearance and clear of
solid scenery. Duplicate pad XY positions are rejected. Existing native map
headroom checks still apply. Pads may coincide with player starts; the original
occupancy check then determines whether an item appears.

SLADE's placement list includes the pad marker. Original pickup and scenery
bindings now use the [arena-aware asset inspectors](arena-editor-validation.md).
The item schedule still uses the map's JSON definition.
Compile using `ssa_tool.py compile-arena`, then launch the compiled ZIP with
`--host`/`--join` and `--arena-preview`, as described in
[the networking guide](custom-arena-network.md). Saved sources can also use
`--arena-source` with `--arena-id`; the integrated editor launch controls remain pending.

## Runtime behavior

The existing original controller cycles its ROM delay/item pairs across the
authored pads. Elapsed time must exceed the original threshold. The sequence and
pad advance even when the pad is occupied or the shared actor pool is full.
Occupancy retains the original exact whole-X/Y rule, including players and other
active entities. Spawned items retain the original 60-tick hidden timer, animation,
floor placement and particle behavior. No per-item fixed respawn policy is added.

The arena initializer adopts original pickup actors without the campaign
encounter-hiding step. Item pads populate the original spawn plan's item-marker
array. An explicitly admitted schedule selects the original replenishment row;
the game remains on its custom map. Original arenas retain their level-selected
schedule and original initialization. A solo custom-arena host still uses arena
pickup rules. The campaign controller does not tick in arenas, so replenishment
continues independently of player 0's death or viewpoint.

## Private format and compatibility

The four ordered STORED ZIP members and 8 MiB limit are unchanged. Geometry-only
previews retain `SSAAST01` and capability 16. Previews containing placed pickups
or pads use `SSAAST02` in `starts.bin`:

| Offset | Encoding | Meaning |
| --- | --- | --- |
| 0 | 8 bytes | `SSAAST02` |
| 8 | u16 | Admitted player limit, 1..16 |
| 10 | u16 | Player start count, limit..16 |
| 12 | u16 | Item pad count, 0..64 |
| 14 | u16 | Original schedule 12..15 with pads; otherwise zero |
| 16 | 8 bytes each | Player starts, followed by item pads |

Each marker remains signed i16 X/Y, u16 heading 0..255 and reserved u16 zero.
Length is exact. A v2 extension must contain pads or placed pickups. Existing
`SSAGAME1` actor records carry the original pickup bindings; native admission
rejects enemies, Ankh, activation sectors, kill/delay/health overrides and event/
switch conditions. The v1 reader's arena subset still rejects all actors.

Mode 2 advertises capabilities **48 = MAP (16) | ARENA_ITEMS (32)** for this
extension. Exact mode/capability/capacity/full-identity agreement is required.
Older geometry-only clients reject the new capability before play. Item bindings,
pad coordinates/order and schedule bytes are included in the existing logical
identity. Original replacement mode 1, the stock protocol constant and gameplay
packet layouts are unchanged. Existing no-save, no-live-reload and sealed-byte
ownership rules remain in force.

## Verification

Run `python scripts/test-custom-arena-items.py`. The gate covers 14 source tests,
BSP/convex fixtures for all four schedules, elevated floors, movement-contact
collection by canonical player 15, 1/4/16-player viewpoint agreement, replenishment
while player 0 is dead, hidden-item activation and occupied-pad skipping. It also
checks all three renderers, 16 malformed native inputs, folder/GRO and CLI byte
equivalence, two/four separate game processes for 1,000 synchronized ticks, and
schedule/capability mismatch rejection before play. Evidence is recorded in
[custom-arena-items-validation.json](custom-arena-items-validation.json).

These are local UDP automated checks, not an internet transport or manual
playthrough claim. Enemies, movers, switches, teleports, hazards, loadouts,
campaign presentation and authored arena audio remain outside this private
preview subset. No scrapped mechanics are reinstated.
