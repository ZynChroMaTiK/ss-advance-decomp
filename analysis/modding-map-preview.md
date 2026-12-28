# Static multi-sector map preview

Current extension: gameplay profile4 can opt into `architecture-v1` for larger
convex-sector maps, geometric columns/planters and explicit surface roles. Its
limits and wire contract are in [modding-architecture.md](modding-architecture.md).
The historical profile1 limits below remain enforced when that extension is absent.

Implemented 2026-10-24, extending the earlier [single-room preview](modding-room-preview.md).
SLADE can now compile connected convex sectors, shared two-sided portals,
different floor/ceiling heights and a BSP that splits sectors when necessary.
The native game loads and plays this geometry without original map scripts,
movers, placements, progression or introductions. This remains a development
preview, not the complete `.ssamod` campaign loader.

## Workflow

Open or create a project with `edit-ssa.cmd`, draw the map, and save the map and
entries. Choose **SSA > Compile Map Preview**, select the registered map and
write the ZIP outside the project. The command-line equivalent is:

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-map path/to/project --map-id mycampaign:map/level01 --output build/my-map.zip
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --map-preview build/my-map.zip
```

The generated demonstration is `build/ssa-map-preview.zip`: three rooms joined
by portals, with the middle floor raised 16 units and ceiling lowered 32 units.
`build/ssa-map-split-preview.zip` is a five-sector layout whose BSP needs six
leaves. Recreate both with `python scripts/test-map-preview.py` after building
the Windows game. Import `build/ssa-map-preview.ssaproj` using **SSA > Import
Project ZIP** to edit the demonstration in SLADE. This is an authoring backup,
not a runtime mod package. The tests generate their own fixtures without ROM
assets. The game still requires the user's original ROM for base game resources.

Use a single linedef with front and back sides for each portal, set `twosided`
true and `blocking` false, and leave its middle texture absent. Assign a lower
texture where the neighboring floor is higher and an upper texture where the
neighboring ceiling is lower. Outer walls are one-sided and blocking with a
middle texture. Split longer boundaries at shared junctions; do not draw
overlapping duplicate lines. Texture aliases come from the map's one family.

Escape exits the preview. Campaign saves/preferences remain isolated. The
earlier `compile-room` command and room-preview/1 ZIPs remain supported; the
frontend accepts both `--map-preview` and `--room-preview` for either profile.

## Admission limits

| Area | Supported profile |
| --- | --- |
| Source topology | 1..16 connected sectors, each one clockwise convex loop; collinear boundary edges are allowed |
| Input counts | At most 96 lines and 128 distinct vertices; every side and input vertex must be used |
| Compiled limits | 96 wall segments including portal backs and BSP splits; 256 vertices; 64 leaves; BSP depth below 48 |
| Coordinate precision | Signed integer WOD0 coordinates; source coordinates −8192..8192, total span at most 4096 on each axis |
| Heights | Floors −2048..2048; each sector clearance 128..4096; portal openings must have positive height |
| Start | Exactly one floor-relative start at height zero, strictly inside one sector, 48 units from its boundaries; nonzero start sectors supported |
| Surfaces | Opaque repeated indexed PNGs, 32/64/128 pixels per dimension, two world units per texel, one family and shared RGB555 world palette |
| Planes | Solid palette colors, full lighting; original sky/hazard indices excluded as in the room profile |

The 96-segment ceiling bounds the original renderer's 100-wall workspace.
The engine's original movement clearance and step rules determine whether a
positive-height opening is actually traversable. A tall step can block walking
without being a compiler error. Custom gameplay rules are not substituted.

Unsupported: concave source sectors, holes, disconnected islands, self-referencing
lines, unsplit T junctions, overlapping/crossing boundaries, blocked two-sided
walls, closed portals, pegging flags, middle portal textures/fences, authored
mips, scripts, custom objects, movers, music, exits, sky and NETRICSA assignments.
Subdivide concave layouts into adjacent convex source sectors in SLADE. The BSP
builder rejects required off-grid intersections rather than rounding vertices.
It also rejects a leaf with no original wall segments and split texture origins
that would collide with the original zero-origin fallback encoding.

The custom world uses one palette. Base ROM weapon/HUD assets retain their
existing palette behavior, and world sprites may look recolored. Full custom
scene palette unification is still pending; this does not introduce independent
material palettes or RGB texture support.

## Compiler and native validation

`map_compiler.py` checks topology and material assignments before writing anything.
It reconstructs sector loops, checks convexity, intersections and connectivity,
then chooses deterministic BSP partitions, preferring fewer splits and balanced
children. Convex cells are clipped using exact integer intersections. Artificial
partition edges never become collision walls. Original linedefs remain the
collision authority; oriented wall segments carry their source line/side,
heading and continuous horizontal texture origin across BSP splits.

Leaves and nodes are emitted in postorder, with conservative bounding boxes and
sector leaf lists. The compiler writes zero REJECT bits and conservative blockmap
cells containing every source line. Upper/middle/lower textures are independently
assigned through sidedefs. Texture mip generation and native static initialization
reuse the room-preview path. The player's starting floor is taken from the
containing sector rather than sector zero.

The native loader independently reconstructs the source sector boundaries. It
checks connectivity, intersections, heights, material slots, source-line coverage,
segment direction/heading/texture origin, leaf lists, blockmap contents and a
single-parent BSP tree. For every leaf, it clips every source sector against the
ancestor partitions: any nonempty region must belong to that leaf's declared
sector, and the node bounding boxes must contain it. This detects inconsistent
WOD geometry even after an archive's CRCs and WOD hash have been recomputed.

The development ZIP still contains exactly `map.wod`, `preview.json`, `scene.bin`
and uses the earlier strict stored-entry reader. Its profile line is exactly
`{"format":"ssa.map-preview","version":1}` plus LF. The scene header magic is
`SSAMAP01`; all other scene fields match the room-profile binary layout. The
two formats have separate signatures and validation paths. Neither is final
`.ssamod` v1, and `scene.bin` remains an internal development cache rather than
a new authoring asset format.

## Evidence

The Python suite has 58 passing tests, including five new compiler tests covering
determinism, portal textures/heights, malformed topology, starts, triangle maps,
integer BSP splits and off-grid rejection. The native tests run 360 frames each
in the three-sector corridor, a raised start sector, the five-sector split layout,
and a triangular sector. They verify movement, wall blocking, all corridor sector
transitions, both rendering paths, jumping and stable palette indices. Twelve
packages with recomputed checksums/hash test inner admission failure. Truncations
also fail cleanly. Original room-profile regression checks remain separate.

Frontend software and original-renderer snapshots of the corridor were inspected.
The Windows game/editor builds and the native editor save/compile integration
passed. The loader also compiles with GCC C11 and all strict warnings as errors.
The original 16 focused native regressions passed. No full campaign playthrough,
physical LAN test or manual SLADE editing session was performed in this milestone.
See [map validation](modding-map-preview-validation.json),
[editor validation](slade-ssa-validation.json) and
`build/native-windows/focused-tests.xml` for recorded results.

The subsequent [campaign preview](modding-campaign-preview.md) implements linear
progression and content/save identity. Remaining work includes the package
dependency/override resolver and asset execution adapters.
Full `.ssamod` export/loading, custom sprites/colliders, fences, tracker playback,
cutscenes and NETRICSA execution remain pending.
