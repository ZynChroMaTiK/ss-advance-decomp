# Native custom room preview

Historical room-profile milestone. The editor now offers **Compile Map Preview**
with [connected sectors, portals and BSP splits](modding-map-preview.md).
The `compile-room` CLI and room-preview/1 loader remain supported; the notes
below describe their narrower profile, not the current editor menu.

Implemented 2026-10-24. This is the first end-to-end custom-map path:
SLADE source ZIP → WOD0 compiler → native geometry, collision and rendering.
It is a constrained development preview, not completed campaign/mod support.
The user's original ROM supplies math, player, weapon, HUD and other base assets
and is read without modification. Custom rooms do not inherit its level scripts,
switches, movers, entity placements or introductions.

## Using it

Build the game with `scripts/build-windows.ps1 -StaticRuntime` and the editor
with `scripts/build-slade-ssa.ps1 -SkipDependencies` after dependencies exist.
Launch `edit-ssa.cmd`, create a project and map, save edits, and choose
**SSA > Compile Map Preview** for the current profile, or the `compile-room`
command below for this historical profile. Save the ZIP
outside the authoring directory.

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-room path/to/project --map-id mycampaign:map/level01 --output build/my-room.zip
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --room-preview build/my-room.zip
```

The preview starts directly in the room. Normal movement, mouse aiming, jumping
and third-person controls use the existing native player implementation.
Escape exits. Campaign menus/NETRICSA and progression are unavailable. The preview
does not read or write campaign saves or saved preferences. Death or completion
ends the preview instead of loading an original level. Software rendering is the
preview default; `--original-renderer` exercises the recovered rendering path.

`python scripts/test-room-preview.py` builds an isolated test project and writes
`build/ssa-room-preview.zip`, two rendered snapshots and validation evidence.
The checked-in script is the reproducible fixture; generated build assets are
not required source files.

## Supported authoring profile

- One strictly convex clockwise closed sector, 4–64 vertices, one unique front
  side per edge, no back sides, all walls blocking. No holes or internal walls.
- Coordinates −8192..8192, maximum span 4096 on each axis. Floor −2048..2048;
  ceiling clearance 128..4096. Full sector light level 255.
- Exactly one floor-relative player start at height zero, at least 48 units
  from every wall. Integer source heading 0..359 degrees is converted to SSA's
  clockwise-from-positive-Y heading, retaining 16-bit precision for initial spawn.
- Solid palette-color floor and ceiling. Floor indices 0, 35 and 255 and ceiling
  index 0 are unavailable because of original sky/hazard semantics.
- One texture family and one shared 256-entry RGB555 palette. Opaque repeating
  middle textures, dimensions independently 32, 64 or 128, two world units per
  texel. Signed side offsets are retained. No upper/lower textures or authored mips.
- Indexed PNG authoring remains canonical. Three native mip levels are generated
  by nearest sampling. Palette indices remain unchanged throughout conversion.

Unsupported geometry, placements, material semantics, scripts, sky, music,
NETRICSA, exits and other gameplay assignments fail compilation. Earlier draft
materials defaulted to one world unit per texel; explicitly change them to two
to use this preview. New material templates now default to two. The broader
material schema still permits other scales for future compiler implementations.

The preview's world palette is custom and remains stable during simulation.
Original HUD/weapon assets still retain the engine's recovered OBJ palette
behavior, and original world sprites can look recolored. This diagnostic reuse
does **not** implement the final requirement that all custom assets visible
together share one palette. No independent custom palettes or RGB textures are
introduced. Palette damage flashes are disabled in the preview.

## Development ZIP and compiled data

The archive contains exactly three sorted, stored entries: `map.wod`,
`preview.json`, `scene.bin`. It is bounded to 8 MiB. The native loader reads it
in memory, verifies CRC32, local/central agreement and exact membership, and
rejects compression, encryption, ZIP64, data descriptors, links, duplicate paths,
extra fields, comments and trailing payloads. No extraction occurs. This narrow
reader is not the future general SSA ZIP package resolver.

`preview.json` contains exactly `{"format":"ssa.room-preview","version":1}`
followed by LF. `scene.bin` is a private development cache:

| Offset | Encoding | Meaning |
| --- | --- | --- |
| 0 | 8 bytes | `SSAROOM1` |
| 8 | 32 bytes | SHA-256 of raw WOD0 before line preprocessing |
| 40 | two little-endian int16 | Start X/Y |
| 44 | uint16 | Initial heading |
| 46 | uint16 zero | Reserved |
| 48 | uint16 | Texture count, 1..64 |
| 50 | uint16 zero | Reserved |
| 52 | 256 little-endian uint16 | RGB555 palette, high bit clear |
| 564 | repeated records | 8-byte zero-padded uppercase alias, uint16 width/height, uint32 pixel count, column-major indexed pixels |

Aliases and dimensions must match WOD0 descriptors. The loader owns its copied
map, texture images and mip levels; ZIP buffers can be released after loading.
Compilation is deterministic and writes the output atomically after validation.
It never writes `.ssamod` or overwrites a source inside the project.

WOD0 retains its original 72-byte header and record encodings. The compiler
canonicalizes the polygon loop, emits all boundary segments, and splits it along
vertex 0→2 into two BSP leaves under one node. There are no legacy things;
explicit start metadata is authoritative. The sector has its own leaf list,
REJECT is zero, and every blockmap cell conservatively lists every boundary line.
This is bounded and correct for the room profile, not a general optimized BSP
builder. Segment headings use SSA's coordinate convention. The native loader
applies original line preprocessing after validating and hashing the raw data.

## Validation and remaining work

Both Windows builds passed. The 53 authoring tests include deterministic WOD0,
BSP/heading layout, unsupported-feature rejection and failed-output preservation.
SLADE's native integration opens/saves the source map through its real editor
and invokes compilation through its installed Python bridge.

The native room check verifies 180 movement/collision frames each in rectangular
and eight-sided rooms, a jump, stable
palette, no original movers/scripts/placements, positive visible-wall distances
and rendered wall pixels in the original and PC software paths. Eight malformed
packages with recomputed ZIP CRCs exercise inner hash/profile/geometry admission;
sampled truncations and byte mutations additionally exercise failure cleanup.
Real frontend smoke runs cover 180 software frames and one original-renderer
frame with BMP snapshots. Both snapshots were visually inspected. The existing
16 focused native regressions passed, including arena and frontend checks.
No complete campaign playthrough, manual editing session or physical LAN test
was performed for this milestone.

Evidence: [room validation](modding-room-preview-validation.json),
[editor validation](slade-ssa-validation.json) and
`build/native-windows/focused-tests.xml`.

The subsequent [static map milestone](modding-map-preview.md) adds multi-sector
compilation and provider validation. Custom campaign progression and saved-content
identity remain pending. Full dependency/override
resolution and `.ssamod` export, sprite objects/colliders, masked fences,
custom gameplay, XM playback, cutscenes and NETRICSA execution remain pending.
Authoring templates for those features are not evidence of runtime support.
