# Doom shareware campaign adaptation

`mods/doom-shareware.gro` is a local, editable nine-map conversion of Doom 1.9
shareware. It contains loose UDMF, JSON and indexed PNG files, with no nested
archives or embedded WAD. Source maps and artwork are credited to id Software.
The original SSA ROM is unchanged. Nothing is published by this workflow.

Rebuild with `editors/slade-ssa/examples/doom-shareware/create.py`, Pillow and
Shapely 2.1+. The builder requires the pinned WAD SHA256
`1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771`
and refuses to overwrite an existing pack. Its PORT-REPORT.json records map
counts, original sector IDs of route adaptations and source provenance.

All nine original layouts are decomposed into exact convex cells at 2x scale.
Boundary noding repairs the original E1M3 sector7's eight-unit dangling edge;
every original sector must survive conversion. No BSP split is rounded. Floors
and ceilings use their flat's representative color. Nukage becomes safe green
water. Original wall composites and SKY1 are converted to indexed RGB555 art;
wall dimensions are limited to the existing 32/64/128-texel profile.

The 256-color world palette retains all 226 unique original Egypt colors and
uses duplicate slots for additional Doom colors. Native original actor images
are remapped by exact color; graphics-layer actor replacements use the same
mapping. HUD/weapon object palettes remain separate. The palette test checks
all 255 opaque original indices in every imported map.

SSA enemies, weapons and pickups replace Doom actors, using the medium-skill
placements. The original 100-slot actor pool is unchanged: at most 64 authored
actors per map, with up to40 enemies and spatially distributed supplies. Keys
become supply packs, and the chainsaw is already in the starting inventory.
Each map ends through an ankh and the normal SSA completion presentation.
Phobos Anomaly gates its ankh on all adapted enemies being defeated.

Supported doors, lifts, switches, masked grilles and teleport pads are retained.
Imported proximity doors stay open once opened. Other doors start open. Missing
critical floor actions become automatic lifts in four maps, preserving their
upper stops and XY geometry. Phobos Anomaly's lowering barriers start lowered.
Military Base follows Toxin Refinery in the existing linear campaign; it is not
an optional secret branch. Doom key locks, trap scripts, animated sector lighting
and Doom AI are not emulated.

Version0.1.1 includes all nine original D_E1M1..D_E1M9 scores as self-contained
looping XM1.04 modules, mapped by map ID (E1M9 remains fourth in the campaign).
The offline renderer uses the existing local SC-55 SoundFont and pinned
TinySoundFont. Source MUS events retain their140Hz timing, velocities, panning,
pitch bends and volume automation. Mod-wheel vibrato is approximated; SoundFont
reverb/chorus are not implemented. This is a GM rendition rather than OPL emulation.

The modules contain consecutive stereo PCM phrases, not editable individual-note
patterns. Standard XM uses two hard-panned mono sample voices. Dithered8-bit PCM
at16726Hz (12530Hz for the272-second E1M3 track) keeps every file below8MiB and the
complete campaign below64MiB, without changing runtime bounds. Patterns use a20ms
row clock; only the final row is padded by up to20ms. Playback needs no SoundFont
or external MIDI driver and follows custom campaign XM selection regardless of
the original campaign's music-style option. Music volume still applies; effects
remain on their independent bus. Full-length decode, looping, non-loop finish,
stereo output and SFX mixing are tested by `ssa_doom_music_check`; see
`analysis/doom-shareware-music-validation.json`. Music-only installation preserves
every existing map geometry and artwork entry and saves a pre-update backup.

## Native format additions

Optional source map `spatialProfile: "convex-cells"` emits SSAMAP04 scene bit6
and requires `convex-cells-v1` plus `architecture-v1`. Bounds are512 sectors/
leaves,2048 lines,4096 vertices/segments,±8192 coordinates and16384-unit span.
Each leaf must exactly match its same-index closed clockwise convex sector.
Native admission still proves edge coverage, non-overlap, references, material
roles, start clearance and blockmap completeness. No BSP nodes are admitted.
Old BSP profiles retain their previous limits and validation. Large workspaces
are heap-allocated to fit the Windows frontend's normal thread stacks.

Owned per-cell bounding boxes accelerate exact half-plane point location.
The shared scene renderer builds planes directly from validated cells. Original
display uses its existing indexed architecture path; this does not mean these
larger maps fit original GBA hardware. Software and Vulkan share the same geometry.
Cell maps admit up to16 custom movers and128 masked portals; old profiles retain
8 movers and16 portals. Switch masks remain16 bits. Original arena protocol and
ROM actor/mover data are unchanged.

`gameplay.teleports` contains at most16 unique `{sector,x,y,angle}` records.
SSAGAME1 flag5 appends `SSATELE1`, u16 count/reserved, then records
`u16 sourceSector, i16 x, i16 y, u16 heading`. SSAMAP04 bit7 and the exact
`sector-teleports-v1` runtime capability must agree. Destinations must be strictly
inside a different stationary sector with dry ground and192 units of headroom.
The runtime transfers world membership at the next simulation poll, resets
motion, applies heading and waits30 ticks before another transport. No executable
mod scripting or multiplayer transport behavior is added.

## Validation scope

The generator verifies sector-graph exit connectivity with48-unit steps,100-unit
player clearance, switch reachability and mover ranges. This is not a complete
collision/navigation proof or manual playthrough. Optional secrets and combat
balance still need playtesting.

`ssa_convex_cells_check` checks all nine native admissions, exact original actor
colors, every cell's spatial membership, simulation, indexed/software rendering,
teleports and actual ankh pickup contacts. Malformed scene/cell/teleport records
and missing capabilities must fail admission. Backend tests cover old BSP
compatibility and source teleport bounds. Existing map/runtime/custom-gameplay
regressions and frontend renderer smoke tests supplement these checks. See
`analysis/doom-shareware-validation.json` for actual results.

## Wall-contact repair (2026-10-28)

The automatic 64-unit interaction probe could end beyond an outer wall, where
the convex map has no cell. Treating that as a failed sector lookup aborted the
player hazards stage and ended the game (native line822, entry08005CCC).
Interaction scanning now accepts those endpoints and still detects boundary
switches. Movement outside the cells returns blocked; hazard samples outside
the cells return no hazard. Invalid spatial metadata still fails.

Convex admission also corrects shallow positive-slope classifications used by
wall box tests, without altering the recovered BSP preprocessing. Custom cells
above255 no longer enter the original fixed-size sector-script visited table;
custom entry flags remain zero and encounters use their separate adapter.

The expanded native suite passes34,636 checks: all nine maps,600 additional
forward/diagonal/strafe movement ticks per map, outer-wall movement rejection,
switch detection with endpoints outside cells, every cell-entry callback, and
the existing admission/render/teleport/exit checks. Hangar passes660 frontend
frames in Software, Vulkan and Original modes, including third-person toggles.
The legacy four-layout BSP movement/render suite also passes. Evidence is in
`doom-shareware-validation.json` and `doom-wall-frontend-validation.json`.
The installed executable is rebuilt; the editable pack and its music are unchanged.

## Details and performance revision0.2.0 (2026-10-28)

The installed GRO now imports119 decorative billboards from the shareware patch
lumps: lamps, columns, candles/torches and remains, at authored positions with
the current16-object-per-map limit. Flames remain single frames. The64 gameplay
actor limit is unchanged. There are46 two-sided middle segments. Same-sector
middle lines now split convex cells instead of disappearing during polygonization;
E1M1 has180 cells instead of178. Masks retain original patch transparency; short
panels use bottom-pegged fence geometry. Paired faces still use one selected
texture, reflecting the current masked-portal contract.

In shared polygon rendering, door upper-face UV origins follow the moving back
ceiling, while one-sided inner jambs remain anchored to the door's fixed upper
stop. Software now consistently uses polygon rendering for convex maps, including
zero pitch. Sky depth masks are submitted before opaque planes, preventing a
near sky opening from retaining a previously drawn distant roof. Every imported
ceiling sky flag matches its original WAD sector; no authored sky was relabeled
speculatively. The later pool-entrance investigation below resolves the reported
solid bands above the doorway.

E1M2's initial simulation measured15.275ms/tick before repair. Its source
blockmap listed every wall in every cell, so ray queries repeatedly scanned
already-visited walls. A derived conservative block index accelerates movement,
slide and interaction queries; ray collectors preserve the complete original
wall set but collect it only once per query. Spatially pruning ray candidates
was rejected by equivalence tests because recovered fixed-point overflow changes
intercepts on large maps. Original BSP maps and their query order stay unchanged.
Final measurements with the new props:3.000ms/tick and1.733ms/frame for Software
at480x320, versus2.600ms/frame before. These are local timings, not universal FPS
guarantees. The optional `--bench` argument to ssa_convex_cells_check reproduces
the120-tick/30-draw measurement.

Validation:39,290 native checks across all9 maps, including256 optimized/full
ray and movement comparisons per map, outside-wall switch probes,600 walking
ticks per map, palettes, exits and malformed package rejection. The legacy BSP
and static-object suites pass. Hangar and Nuclear Plant each pass180 frontend
frames in Software, Vulkan and Original modes. Music bytes remain identical to
0.1.1. See doom-details-validation.json, doom-details-frontend-validation.json
and doom-shareware-validation.json. No full manual playthrough is claimed.

## Sky boundaries and ceiling coverage (2026-10-28)

The reported central-pool entrance in Hangar has low authored sky sectors next
to higher sky sectors. The importer correctly retained F_SKY1, but the renderer
painted the intervening upper walls. Doom suppresses those walls when both
ceilings are sky (see id Software's original
[r_segs.c](https://github.com/id-Software/DOOM/blob/master/linuxdoom-1.10/r_segs.c)).

For admitted convex maps, the shared polygon path now submits those height
steps as depth-only sky curtains before opaque surfaces, and skips their wall
textures. This also prevents distant geometry showing through the sky band.
Physical heights, door motion/collision, indoor lintels, lower walls and masked
middle fences remain unchanged. Software, indexed Original, Vulkan and their
reflected views share the change. Original BSP maps retain their wall behavior.

The all-map inventory identifies63 boundaries: E1M1=8, E1M2=10, E1M3=4,
E1M9=16, E1M4=0, E1M5=8, E1M6=9, E1M7=5, E1M8=3. This is a boundary
inventory, not a claim of a visual playthrough of every outdoor area.

An additional software rasterization bug rounded shared diagonal crossings in
opposite directions, leaving a sky pixel between roof triangles. Both triangles
now evaluate the crossing from the lower-Y endpoint. Reproduction: Hangar cell47,
camera(1184,-736,-112), upward90 degrees,65x65 viewport; the central pixel was
sky with untouched FLT_MAX depth instead of ceiling color247.

`ssa_doom_roofs_check --audit` checks five interior positions in each open solid
ceiling cell:11,605 samples across2,321 cells in all nine maps. It also checks the
reported pool entrance in Software, indexed Original and Vulkan: the band above
the doorway is sky and the indoor lintel remains solid. Zero failures, no Vulkan
validation errors. The legacy four-layout BSP movement/render suite passes.
`python scripts/test-doom-roofs.py --runtime <prepared-content.bin>` records this
in `doom-roofs-validation.json`; the boundary inventory is in
`doom-details-validation.json`. The installed executable is rebuilt; the GRO,
ROM, music and source map geometry were not changed by this repair.

## Complete decorative placement revision0.3.0 (2026-10-28)

All378 medium-difficulty decorative things in the nine source maps are now
present, versus119 in0.2.0. This includes barrels omitted by the previous type
mapping, the correct PLAYW corpse for thing12, and the barrel on E1M3's adapted
lift. No extra gameplay actors were discarded to make room. Exact per-map
counts are33,52,60,39,57,30,37,36,34 in campaign order.

Doom's `info.c` MF_SOLID flags define295 solids: lamps, pillars, candelabra,
red torches and barrels. Scaled cylinders use radius32/height32 for the static
ornaments and radius20/height84 for barrels. The83 corpses, gib piles and loose
candles remain nonblocking. Barrels currently have static artwork and movement
collision; their shooting/explosion behavior is not ported. Flames remain static.

Convex scenery uses a separate64-entry owner outside the simulation pool and
shared renderer source capacity164. This preserves the existing64 authored
gameplay-actor quota and projectile/effect space. See modding-static-sprites.md
for admission and lifecycle details. Music, palette, map geometry, weapons,
enemies and selected gameplay placements remain byte/logically unchanged.

Validation:41,530 native checks,16 malformed packages, all378 collision probes,
660 simulation ticks per map, indexed/software drawing, and180 frontend frames
in each renderer for E1M1 and E1M3. The legacy static-prop suite and five authoring
tests pass. All11,605 roof samples and the three-renderer sky/lintel regression
pass with the expanded scenery. No full manual playthrough is claimed.
