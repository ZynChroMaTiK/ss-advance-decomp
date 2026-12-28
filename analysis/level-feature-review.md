# SSA level feature review

**19 December 2026** · 89 kept, 7 retired, 0 undecided.

[Open the editable checklist](level-feature-checklist.html). Its original 96
numbers are stable. The seven retired rows remain visible for review. The
checklist preserves choices already saved in this browser.

This decision supersedes earlier level and modding guides, including the original
18-feature delivery checklist. Roadmap items 1, 2 and 11 are retired. Scenery
animation, the sprite timeline and pivots, palette editing, map-entry checkpoints,
player loadouts, original AI, campaigns, co-op and arenas remain in scope.

## What changed

| ID | Retired feature | Migration and current behavior |
| --- | --- | --- |
| 21 | Convex map cells | Replace `convex-cells` with `sector-tree`. Recompile the original sector loops, preserving their indices, vertices, lines, placements and references. The existing `bsp` profile remains available. |
| 30 | Composite textures | Bake each layered base image into a new indexed PNG once. Preserve the original source PNGs. An already flattened image needs no conversion. |
| 31 | Animated walls | Use the static base, which matched the first frame in the former compiler. Later frames and timing stop affecting playback. |
| 34 | Passable screens | Clear the two middle textures, leaving an open portal. This removes the visible screen and preserves traversal. |
| 35 | Low railings | Remove bottom pegging. A blocking masked middle now covers the full opening. A passable low screen follows rule 34. |
| 36 | Animated fences | Freeze the base artwork. Blocking fences retain index-0 transparency and whole-line movement blocking. |
| 55 | Enemy health overrides | Restore original health for each enemy type, including bosses and reinforcements. The zero in enemy definition version 1 means inherited health. The last two bytes of each compiled actor record must be zero. Player health and armor remain editable. |

Review sight lines, fence artwork and combat balance after conversion. A boss that
formerly had 50 HP can now have 3,000 HP. The migration preserves the author's
loadouts, pickups and encounter timing. It does not rebalance maps automatically.

## Dependencies resolved

Large maps (#22), directional scenery (#40), animated scenery (#41) and
step-mounted switches (#45) now use the sector tree where the old profile was
required. The tree stores a hierarchy of bounding boxes over whole sectors.
A point-in-polygon test resolves candidate sectors, with shared edges assigned
to the lowest sector number. Concave boundaries work without cutting rooms
into convex pieces. Keep a single simple clockwise boundary per sector.
Original-map import can still split original geometry when preparing playable
sectors. The draft import records removed pegging and screen texture names
in its import report.

The map compiler uses scene bit 13 and the runtime capability
`sector-tree-v1`. Each internal node is a 32-byte `SSABOX01` record with
two child bounds, two child references and four reserved zero bytes. The
additional storage budget is 32 bytes per internal node. Ordinary and wide
maps retain their sector limits of 512 and 2,047 respectively. Original BSP
maps retain their previous limits. Legacy scene bits 3, 6 and 12, low-rail
line flags, passable masked middles and nonzero actor overrides fail native
admission. Sprite animations use their existing separate data.

## Convert another project

Run the converter from the repository root with a source directory or an
editable GRO and a new output filename. For example

```powershell
python -B scripts/migrate-level-features.py "D:\SSA\old-project" "D:\SSA\converted.gro"
```

The converter validates the resulting project and verifies the archive
round trip. It refuses to replace an existing output. Changed UDMF files are
serialized again, so retain the original for comments and formatting.
Re-export compiled campaigns, co-op packages and arenas from their source.
A compiled-only file cannot restore source artwork or authoring metadata.
Existing checkpoints are tied to their original build. Keep the old build
and save if you need to resume it. Use identical rebuilt content on all peers.

## Local migration

Only the map definition changed in the active editable `mods/karnak-advance`.
The original GRO files remain in `mods-disabled`. Converted copies are in
`mods-disabled/migrated`. Keep only one copy of a mod ID active.

| Source | Sector trees | Baked images | Frozen materials | Opened screens | Removed bottom pegs | Restored enemy definitions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Karnak Advance | 1 | 0 | 0 | 0 | 0 | 0 |
| Asterion Signal | 0 | 0 | 0 | 0 | 14 | 0 |
| Doom Shareware | 9 | 0 | 0 | 1 | 18 | 0 |
| Copper Tide | 3 | 1 | 2 | 2 | 20 | 4 |
| Dry Dock | 1 | 1 | 2 | 2 | 0 | 0 |

## Verification

Run `python -B scripts/test-level-features.py` after building
`ssa_level_features_check` in the Windows Release build. It checks a concave room,
shared-edge ownership, BSP blocking fences and ten rejection cases. Pass additional
compiled campaign files or arena preview ZIPs as arguments for native admission.

The migration check loaded four campaign builds and one arena. The scripted
co-op campaign uses the original boss health and equips the first two players
to fight together on both boss maps. A successful scripted run checks the
team lifecycle and matching simulation state. It does not establish that every
migrated level is balanced or playable to completion.

[Validation results](level-feature-review-validation.json) record the SHA-256
digests of each original and migrated archive, the conversion counts and the
six networked runs. All 190 tests across 23 focused editor and compiler suites
passed. The folder and GRO editor checks covered materials, actors and encounters.
Karnak's 17 doors, 12 step switches and 30 views passed native checks. Separate
loopback processes completed 2,790 ticks for each team size of 2, 4 and 16 with
Friendly fire both enabled and disabled. The earlier whole-project regression
reports describe the previous profile and have not been recertified.
