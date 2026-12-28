# Karnak Advance 0.7.10: original exterior sand shelf

The eight-metre SandWS05 shelf from source WorldBase entities1/99 now extends
outside the enclosing walls. Its actual transformed source polygons are clipped
to X +/-31968 and Y +/-24576, then existing sectors are subtracted. It adds164
flat sectors, including103 narrow low boundary-rim sectors. The rim terminates the
bounded map without extending a wall to the common sky. Coarse subdivisions keep
line vectors within signed16-bit bounds. This does not import the full distant
TFE landscape beyond the engine's coordinate profile or change the renderer.

The original sand shelf now defines the320-unit exterior wall tops. Ordinary
outdoor sky sectors share2176 units, above the highest retained solid columns.
Windows in both switch shrines, the detailed Ra frontage, physical doorway roofs,
facade strips and remaining physical boundary exceptions keep their local heights.
All1670 previous sector floors, all physical ceilings and all151 actor records
are unchanged; actor placement stays within the original playable footprint.
There are no new gaps above indoor walls at the sand joins.

The map contains1834 cells,4835 lines and8677 wall segments. Under the user's
previous authorization for bounded wide-map growth, the segment limit increases
from8192 to9216. Coordinate,2047-cell,5120-line,8192-vertex,1MiB WOD,8MiB prepared
map and legacy-profile limits remain. Block-grid words still fit65535. Existing
movers, gameplay, palette, original sky artwork and protocols are unchanged.

Tests cover sand area/no-overlap, original source elevation, shared exterior sky,
preserved indoor and shrine geometry, malformed segment counts, all doors and
switches, and30 views across Software/Original/Vulkan including four cameras on
the newly imported shelf. Native/frontend results and preservation evidence are
recorded with the installed pack. No full manual playthrough is claimed.

# Karnak Advance 0.7.9: physical wall tops and restored Ra interior

Eighty-seven ordinary raised-floor cells now represent solid exterior wall
volumes, so their floor heights define the wall tops below the sky. The offline
converter admits only closed footprint voids wholly covered by an original flat,
opaque roof face; two unsupported voids remain omitted with recorded reasons.
Remaining one-sided exterior boundaries retain source-derived heights instead
of inheriting the common courtyard sky. This uses the existing sector renderer.
No per-wall sky trimming, slopes, stacked rooms or mesh renderer were added.

The former sourceZ1790 cutoff removed the floor immediately behind the central
Ra temple door. The importer now retains this brush down toZ1696, including its
original raised floors, inner chamber, second door, corridor and four supported
lamps. Flat source soffits retain exact heights. The first chamber is640 units
high and the corridor800; door approaches retain the higher original roof while
preserving minimum lintel clearance and full-width roofing safeguards.

The two small-shrine switches1602/1603 are mounted on the existing210-unit sphinx
supports. Their64-unit panels retain the original small square artwork with
stone margins in32x64 sheets. The other10 switches keep independent blocks;
the additional control1598 is in the restored temple area. Source event bindings,
shrine windows, flat entry stairs,70 columns and original start remain intact.
Door side walls formed by solid wall-top cells use fixed masonry; moving panel
art is restricted to the walkable front/back approaches.

With explicit user authorization, only the wide custom-map line limit rises
from4096 to5120. The2047-cell,8192-vertex/segment,1MiB WOD and8MiB prepared-map
limits remain; ordinary convex/BSP profiles, ROM behavior and protocols do not
change. The map has1670 cells,4455 lines,8012 segments,52 wall materials,
17 doors plus one lift,90 scenery and60 gameplay actors. The WOD is901376 bytes.

Validation covers source layouts/artwork, exact room heights, roof/window
protections, all17 doors closed/open both ways, all12 switches with radius32
approach and E use, a radius32 route through both Ra doorways and corridor,
high mover masks and malformed/over-limit admission, and26 views in Software,
Original and Vulkan. Game launch checks exercise the rebuilt source cache and
runtime package. See karnak-advance-validation.json and
karnak-texture-aspects-validation.json. No full manual playthrough is claimed.

# Karnak Advance 0.7.8: sky regions and independent switches

Ordinary sky sectors are grouped through walkable neighboring portals. Each
connected region uses its area-dominant ceiling height, with floor headroom
preserved. This normalizes275 sectors in35 regions. Physical roofs, facade
strips,70 solid column volumes, statue sectors, the Ra precinct and both detailed switch shrines
retain their authored heights. No per-wall sky trimming or renderer changes.

All11 switches now have independent64x64x64 stone sectors. The source event
bindings remain attached to their respective controls. Small32x32 off/on panels
use the original Egyptian sphinx relief at its2:1 aspect, with raised/depressed
lighting and red/green indicators. The surrounding block has ordinary masonry;
switches no longer texture a tall original wall or the sphinx support itself.
All faces use the existing lower-wall switch adapter.

Two enlarged wall variants are capped to original pixel density. All50 retained
wall materials are audited against source aspect ratios: mapped and direct
source art scale uniformly, small trims repeat, and door fills/edges tile.
See karnak-texture-aspects-validation.json. The map has1497 cells/4096 lines,
16 doors plus one lift,70 original columns,86 scenery and60 gameplay actors.
No geometry budgets, original ROM behavior or network protocol changed.

Source/native tests cover preserved shrine windows, roofs and start, switch
sector isolation/state textures/radius32 approach/E reach, doorway crossings, region relay events,
and Software/Original/Vulkan views. Not a full manual playthrough.

# Karnak Advance 0.7.7: openable rear entrance

The entrance behind the original player marker now has an openable rectangular
gate. MovingBrush leaves139/352 were saved apart; their next closed markers
recover the source aperture. It becomes a64-unit-deep,300-unit-wide opening
with the existing tiled Block01 panel, sealed jambs, fixed lintel and full-width
roofed masonry approaches. The five supplies beyond the entrance stay in place.
Proximity opens it from either side, using the existing custom-door behavior.

Wide custom maps now admit25 movers, using the engine's existing25-record
storage. Karnak uses17 (16 doors plus one lift). Extended switch/event blocks
carry32-bit mover masks; older packages retain their original bytes and remain
readable. Ordinary convex/BSP limits stay16/8. See modding-gameplay.md for exact
layouts. No original ROM, renderer, actor pool or network changes.

The offline partition reserves a128-unit square around the exact source player
marker, preventing new triangulation diagonals from violating its cell-clearance
contract. Position(21980,-7240), floor80 and west-facing heading remain intact.
The map has1440 cells,4014 lines,50 used wall materials,70 solid column volumes,
86 scenery and60 gameplay actors. Geometry and texture limits are unchanged.

Validation uses scripts/test-karnak.py and test_extended_movers.py: source routes,
roof footprints, palette/artwork checks, high-bit controls and malformed extended
blocks, native closed/open crossing and approach-triggered rear opening from
both sides, and Software/Original/Vulkan captures. This is not a full manual
playthrough. Installation evidence is in karnak-advance-validation.json.

# Karnak Advance 0.7.6: doorway roofs and texture proportions

The earlier roofed approaches covered only the aperture width, leaving sky
sectors beside their jambs. All15 door surrounds now cover the full source
cross-passage width, limited to4.8 source metres (192 SSA units) on either side
of the door center. These boundaries participate in the ordinary convex sector
partition. They roof existing floor areas without extending the walking domain;
source indoor roofs and solid columns retain precedence. Courtyards beyond the
surrounds remain outdoors.1436 cells and4016 lines stay within existing limits.
The coverage audit also caught four small angled frame-return cells and eight
facade strips appended after the main partition. Their existing cells are now
roofed explicitly; facade heights stay intact. An area guard prevents this
repair from consuming a large courtyard cell. No walking boundaries change.

Wall mapping now uses a uniform power-of-two artwork scale nearest the source
UV density. This avoids independent axis clamping and skewing rectangular art.
Sub32px repeats tile into legal sheets; large sheets reduce both axes together.
Budgeted variant reuse preserves aspect and transposition. Mirroring/density
may still be approximated within the64-texture map limit. Door stone fill and
edge strips tile at their original density instead of stretching to the panel.

The generated map references50 wall materials. Two generated variants lose all
references after doorway masonry substitution and are removed with their PNGs
and definitions; editor resources are regenerated from the retained aliases.
Pressed switch states remain reachable references. Source tests reject orphan
materials/images/editor textures, distorted artwork aspect, stretched short
trims and sky sectors intersecting doorway roof footprints. Native capture adds
upward-looking views on both sides of every door. Original geometry/renderers,
palette and engine limits are unchanged. No full manual playthrough claimed.

## Previous 0.7.5: light sprites and door audit

The six masked light-holder fences are removed, including their artificial cell
splits. Source FireHolder16/FireHolder51 models now supply three indexed banks of
eight directional views.22 holders fit supported source floor positions, including
all six former fences;20 unsupported upper/wall placements remain omitted and
are listed with reasons in PORT-REPORT.json. Bottom pivots and source scale are
retained, with8-unit collision radii. No engine or palette changes are needed.

Fixed door recess faces now use consistent base masonry with continuous course
phase, replacing unrelated fragments selected by nearest source-face matching.
Moving panels retain their own aligned texture phase. Door geometry remains one
rectangular mover with sealed jambs; tests verify both approach floors meet its
threshold and the fixed lintel clears its fully open top by at least32 units.
Native render probes capture every door closed and open from both sides and
dedicated light views in Software, Original and Vulkan.

The pack contains1429 cells/3985 lines,70 solid column volumes,86 scenery and60
gameplay actors. Six cells and30 lines are removed. The wide-map256 scenery
limit is unchanged. Original ROM/renderer behavior and source world are unchanged.
Validation evidence is in karnak-advance-validation.json. No full manual
playthrough is claimed.

## Previous 0.7.4: actual column volumes and sector-only walls

The previous0.7.2 revert did not restore many columns: the importer connected
an unordered WLD polygon vertex table as a boundary loop, producing no closed
cross-section for the round supports.0.7.4 uses source convex footprints reduced
to four-sided solid raised-floor sectors:70 column/obelisk volumes, including
merged upper/lower support tiers. These have actual map collision and lower
wall faces, with original column materials. Very tall obelisks retain their
footprints but cap at the unchanged2048-unit floor limit. No column sprites.

The map has1435 cells/4015 lines, within the unchanged2047/4096 limits,
with70 column volumes,64 scenery and60 gameplay actors. Six masked lamp fences are retained. Native limits and original ROM geometry are unchanged.

All per-wall sky trimming support is removed from source parsing, compilation,
capability negotiation, native scene admission and rendering. Scene bit10 and
SSASKYW1 are rejected; only sector floor/ceiling heights determine wall geometry.
The old trim estimator also joined unordered vertices, inventing slanted tops;
its replacement selects a stable source face extent for the whole boundary
sector. This does not make the large map stock-GBA compatible: Original display
still uses the PC port's shared indexed renderer and bounded wide-map profile.

Only fully roofed room groups receive exterior envelopes. Ra's colonnade and
both switch shrines are explicitly excluded. The Ra side/front sills were above
the generic4.1m ground cutoff; explicit window sectors now bridge their simplified
plinths, with200-unit sills and720-unit lintels. Shrine windows keep their authored
160-unit sills and360/400-unit lintels. Removing their sloped bases had left
voids in the exterior ground: flat apron sectors now fill those voids, so
solid boundary walls cannot seal the windows from outside. Entry stairs retain
priority; two120-unit landings join the final treads to the doorways. The slopes
themselves remain omitted.

Validation checks the source column centers, raised-floor collision, player-radius
routes, door/switch/event behavior, open Ra side spans, absent per-wall heights,
and rejection of the removed source property/capability/scene flag. Runtime
sector counts and all floor/ceiling pairs must match the source under test.
Render probes include exterior views of both temples. No full manual playthrough
is claimed. See karnak-advance-validation.json and build/karnak-advance logs.

## Historical revert (superseded)

### Karnak Advance: attempted solid-sector revert

The column-sprite experiment is reverted at the user's request. The installed
pack returns to the verified0.7.2 source geometry:31 column/obelisk footprints,
1392 convex cells and4000 lines. Column and pillar brushes again participate in
floor/roof extraction and wall mapping; sprite-only roof clearances are removed.
The40 palms and24 statues retain their original sprite decorations. Other0.7.2
map features are preserved byte-for-byte. The generator follows this restored
path. The later heap-admission fix and bounded wide-map compatibility remain.
The current game passes Software, Original and Vulkan launch smoke checks.
Source/native regression evidence is in karnak-advance-validation.json; the
checks also require zero column sprite placements in this restored revision.
No full manual playthrough is claimed.

## Historical sprite experiment (reverted)

### Karnak Advance 0.7.3

## Sprite columns

All freestanding column/pillar brushes are omitted from ground/roof extraction,
wall matching and exterior-envelope sampling. Nine obelisks remain sector
geometry. Column07's36 source models are restored as static single-view sprites;
another32 pillars are rasterized offline from their actual brush triangles,
per-face textures and source UV mappings. The game receives only indexed sprites,
with identical brush art shared in eight banks to retain the map-size bound,
never mesh geometry. Source-size solid cylinders use radii28..128. Upper hall
columns retain Z730; small roof clearances inside their solid shafts admit their
upper images without stacked world geometry. The palette and all40 palms and24
existing statues are retained:132 scenery instances,60 gameplay actors.

The wide-map scenery bound is256, with radius128; ordinary convex/BSP admission
stays64/16 and radius32. Image-bank6MiB, map8MiB, all placement/headroom checks and
the100-slot simulation pool remain unchanged. Wider world queries admit only
wide-map static props outside the original32-unit collection margin; pickups
and script touch ranges do not expand. Renderers retain their existing sprite
paths and Original's32-projection limit. Map:1370 cells,3904 lines,48 materials.
Native tests include large-cylinder perimeter contacts, ownership, doors,
switches, routes, malformed prop counts/radii and15 views across all renderers.
Decoded map admission and custom-game entry now allocate their large previews
on the heap, avoiding a launch-time stack overflow with the expanded scenery
bound. All five frontend smoke runs (three Karnak renderers and two original
campaign cases) pass. The installed editor/game source backends share the bounds.
No full manual playthrough is claimed.

## Previous 0.7.2

## Exterior enclosure

The offline importer adds81 narrow ordinary sky cells around12 source-derived
room/building outlines. TFE's portal visibility previously hid interiors from
outside; SSA's inward-facing room walls alone could not do so. Exterior shells
provide the opposite-facing masonry surfaces using existing sector rendering.
They are outside the original playable floor union, with a two-unit separation,
and are too narrow to admit the player's32-unit radius. Original floor coverage,
room ceilings, actors, doors and windows remain intact. Source roof maxima plus
a two-metre rim bound each facade; stacked roof tiers have a conservative flat
outer silhouette, not an exact reconstruction of TFE's stacked exterior mesh.
The long connecting tunnel outlines merge before enclosure. Small courtyard roof
trims and the separately adapted open switch shrines do not become solid boxes.

Map:1392 cells,4000 lines,49 materials. No runtime renderer, protocol, admission
limits or original campaign changes. Source tests check non-overlap, narrowness,
actor exclusion and the tall hall's facade height. Native views now include three
additional courtyard headings in all three renderers, alongside existing door,
switch, actor-route and music checks. No full manual playthrough is claimed.

## Previous 0.7.1

## Omitted slopes, rectangular surrounds and direct campaign flow

The two shrine ramps and tapered cheeks are omitted from source extraction.
Four broad30-unit flat entry steps and a flat apron preserve the route to each
120-unit terrace. Slanted source faces are excluded from wall matching globally;
visible tops sample the nearest vertical face's profile at the boundary instead
of taking the maximum height of all nearby faces. No renderer geometry changes.

All294 source doorway-art mappings use plain base masonry instead of TFE's
arched door/side atlases; moving leaves keep the rectangular Oasis stone block.
Both shrine plinth switches now use the same red unpressed/green pressed states
as the other switches. EyeOfRa replacement assets are removed from this build.
The campaign has no chapter events, intro/ending definitions or story image;
NETRICSA, map transition, music and completion tally remain available.

Map:1311 cells,3730 lines,49 materials,64 scenery,34 enemies,26 pickups.
Validation additionally checks every new tread height, absence of boundary walls
through the replaced slope areas, absence of cutscene assets and compiled
presentation, and absence of source arch atlases in the wall material catalogue.

## Previous 0.7.0

## Small switch temples and wall repairs

The two source Small Temple brushes (3893/3931) now explicitly separate their
solid shells, eleven window openings each, entrance, perimeter roofs and central
sky opening. Their local sky is560 units (14 source metres), instead of extending
indoor/outdoor upper walls to the surrounding court's virtual sky. Sill/header
heights are taken from paired source horizontal faces. Original sphinx models
1395/1545 sit on210-unit raised masonry sectors at their source XY and scale.
Switches1602/1603 mount on those plinths, using the source EyeOfRa artwork.

The existing native switch adapter admits stationary lower-wall panels on wide
maps as well as its original one-sided panels. Source/native checks require
a64-unit minimum step, equal ceilings, no middle/upper panel, no mover on either
side and opaque matching state textures. The state change updates only the
front lower texture; original ROM switches retain the middle-texture path.
SSASWCH1 records remain unchanged; older consumers reject this geometry.
The editor/game backends are synchronized and cache hashing includes both
changed compilers. This does not add a world rendering path or slopes.

Door jamb closures use the full adjacent room height instead of a nearby source
trim's height. Material selection favors coverage of the actual wall span;
detail-overlay layers cannot replace masonry. Plinths and jambs use source
base masonry, and the generic switch's off/on UV atlas is separated correctly.
Uncommon UV variants and stacked wall bands remain bounded approximations.

Installed pack:1320 cells,3759 lines,57 materials,64 scenery,16 movers,
34 enemies and26 pickups. Tests include both shrine panels, source window and
plinth geometry, source/native malformed-input rejection, player-radius routes,
all15 doors closed/open in both directions, and8 views in all three renderers.
No full manual playthrough is claimed.

## Previous 0.6.0

## Door volumes, sky bounds and statues

All 15 doors use one rectangular sector at least64 units deep, with a sealed
bar across the containing floor cross-section. Flat approach rooms preserve
walking clearance and a consistent lintel/ceiling; their floor area is retained
even at a clipped source-ground boundary. Panel U offsets remain continuous
across adjacent cells. The lift remains separate. Native tests close every door,
verify blocking, open it, then walk a radius32/height64 body through both ways.

Outdoor ceilings are floor+1024 instead of floor+4096, constraining visible
walls and indoor/outdoor upper faces without changing the renderer. The original
Egypt sky includes its upper extension. More generally, custom-map initialization
now disables that extension only for an authored sky. Default original sky banks
are remapped through the custom palette's original-color map when needed.
Original/GBA projection still uses its lower-bank framing. The custom-sky test
checks the default banks and six authored Asterion panoramas byte-for-byte.

Source model rasterization now flips screen X to account for the TFE X/Y/Z to
SSA X/Z/Y handedness change; the existing direction-bank selection is retained.
This corrects sphinx views and also applies to seven Amon statues and the Toth
Monkey. Forty palms,14 sphinxes,7 Amons and1 monkey total62 scenery objects.
Palms have8 distinct outward-sway poses and a reverse sequence,14 steps over360
active ticks, instead of only5 unique poses spread over20 seconds. Pause freezes
the clock; tests verify that rendered actor-source frames follow that clock.

Current map:1312 cells,3740 lines,56 materials,31 brush columns,16 movers,
34 enemies,26 pickups and6 masked light holders. Existing map/image/prop budgets
and sector-only rendering remain unchanged. Source geometry, full-radius routes,
all-door clearance and Original/Software/Vulkan render checks pass. No full
manual campaign playthrough is claimed.

## Previous 0.5.0 sector rebuild

The 0.5.0 importer reads transformed WorldBase and static MovingBrush ground
faces, retaining their actual footprint instead of closing/smoothing a rough
outline. Slopes become horizontal stairs; small floor/roof details use 16-unit
height bands and shared two-unit XY boundaries. Three bounded convex merge
orders retain the same footprint while fitting existing limits. Source columns
and obelisks contribute their cross-sections as sector boundaries. No renderer,
world-mesh format, slope support or geometry limit expansion is involved.

Current counts: 1,389 cells, 4,040 lines, 31 brush columns, 16 doors/lifts,
48 animated palms, 14 directional sphinxes, six masked-wall light holders,
34 enemies and 26 pickups. Original start XY/facing remain unchanged; its source
two-metre elevation now consistently maps to 80 SSA units. Door widths follow
the actual paired slabs, with rectangular single-block art padded outside the
visible region rather than shrinking the passage to a power-of-two texture.

Wall matching uses transformed faces, normal alignment and height coverage.
Original texture axes and phase are translated into ordinary SSA sidedefs,
orthogonalizing unusual mappings and choosing a bounded power-of-two repeat
size. The 64-texture budget still applies; uncommon variants of the same source
material reuse a close prepared variant. Layered wall bands and unsupported
stacked spaces remain adaptations, not exact TFE geometry. Advance's original
Egypt sky and 256-entry palette remain unchanged.

Palms use eight full directions and eight interpolated source poses across the
original 20-second cycle, with fixed scale/pivot. Sphinxes use eight full views.
Shared `decorative-sprites-v1` banks keep image memory bounded and do not consume
simulation slots. Six source ground fire bowls use existing masked portal walls;
unsupported elevated holders are omitted. See modding-static-sprites.md.

The new layout exposed an existing wide-map collision-order edge case: a step
could raise the accumulated floor above a closed door's ceiling, bypassing the
old equality-only early block. Wide maps now reject both equal and inverted
clearances. Original maps retain their previous collision branch.

Validation: 12,059 Karnak checks, including 1,045 boundary probes, 256 indexed/
full-list query comparisons and 660 active walking ticks; source player-radius
and height routes; four views in all three renderers; switch/lift/spawn adapters;
84-second XM loop and independent effects. All nine Doom maps pass 41,418 checks.
Five 180-frame normal frontend runs pass (Karnak in Original/Software/Vulkan,
original Egypt in Vulkan and Rome in Original). Animated-bank admission and
clock tests are recorded separately in decorative-sprites-validation.json.
The installed 0.4.0 pack was backed up and hash-rechecked before atomic 0.5.0
publication. No full manual playthrough is claimed; source scripting, stacked
spaces, uncommon texture mappings and unsupported elevated props remain adapted.

## Previous revisions and renderer constraint

Renderer constraint, 2026-10-30: the experimental arbitrary brush-mesh renderer
has been removed. Larger maps and variable outdoor wall heights remain. Karnak
uses the existing sector renderer with horizontal floors/ceilings and vertical
walls; slopes must be adapted offline. The experimental `brush-surfaces-v1`
capability and scene bit are rejected by native admission. The installed 0.4.0
pack is unchanged; the discarded brush-visual draft is not a released update.

Rollback verification: the rebuilt game passed Karnak's source/native admission,
player-radius routes, 12,473 collision/runtime checks, switch/lift/spawn tests and
four views in Original, Software and Vulkan. All nine Doom maps passed 41,418
checks. Five 180-frame frontend runs passed (Karnak in all three renderers,
original Egypt in Vulkan, original Rome in Original). This is regression evidence,
not a full manual playthrough or a claim that Karnak's remaining mapping issues
are fixed. See karnak-advance-validation.json and
../build/karnak-advance/frontend-results.json.

One continuous editable adaptation of the user's Classic TFE
`Levels/KarnakDemo.wld`, installed as `mods/karnak-advance.gro`. The builder is
`editors/slade-ssa/examples/karnak-advance/create.py`. Original files are read-only;
the pinned WLD SHA256 is
`bafcd338f11e783b1d792748ffee547f8e28a7f00d9b0b98904c0e63591da7ee`.

The importer reads 551 brush sectors and 4,389 entities. It reconstructs the
selected ground footprint at 40 SSA units per TFE metre, covering 62600 by 34840
units in one level. The default PlayerMarker 1569 supplies exact XY (21980,-7240)
and west-facing start. Two-metre terraces use floor 64 with 16-unit stair bands.
Small pools follow the height of their banks, retaining shallow, walkable water.

Version 0.3.0 replaced the broad invented door sectors with transformed source
MovingBrush wing footprints. Thin paired slabs become SSA vertical doors; the
original horizontal leaf movement is adapted. Source downward brush faces supply
ceilings and lintels. Door panels stop at their authored upper height, while
masonry above them remains stationary. The wide native mover now honors that
upper stop instead of the original fixed 224-unit opening. A shared planar
arrangement prevents independently rounded ceiling/door boundaries from crossing.

The map has 1425 convex cells, 3807 lines, 15 mover records (including the
entrance lift), 48 palms, 12 additional decorations, 34 enemies and 26 pickups. The
bounded wide profile now admits this detail; see wide-custom-maps.md. Original
and ordinary custom-map limits remain unchanged.


Version 0.4.0 replaces the perspective-painted door atlases with opaque,
single rectangular blocks from the original TFE `Textures/Levels/Oasis/Block01.tex`.
A nine-slice conversion preserves the border thickness. Power-of-two opening sizes match the texture dimensions;
solid side posts close the source passage around each opening, threshold passages
restore omitted moving-brush floor spans, 16-unit approach steps maintain walking
access, and a low solid
lintel caps the frame. Frames are real map geometry, not transparent sprite art.
The floor is divided along seven source material regions and receives seven
palette-derived flat colors. This retains original floor patterns as sector
boundaries without adding textured floors.

Outdoor sectors have varying virtual sky heights. One-sided outdoor walls also
use the new bounded visible-wall-height adapter, allowing short decorative
boundaries and taller buildings alongside lower indoor roofs. The original
Advance sky remains in use. Twelve extra source models (sphinx statues and two
brazier types) are rasterized as bottom-centered, solid sprites at original XY
placements. Unsupported elevated props are omitted; imported decorations stand
on the adapted floor. The sprite converter also reads AV17 16-bit model frames.

The custom panorama is removed: sky sectors use the original Advance Egypt sky.
Palms are rasterized from the first displayed AFVX frame of the user's Palm10
model and its texture, rather than the model editor's reference pose. The crown
is approximately 5.79 metres wide and the tree 13.13 metres tall. Its 264-square
billboard is bottom-centered, with a 24-unit collision radius. Wall materials
retain rectangular aspect ratios and two world units per texel; door panels
are packed at their slab dimensions. The original Egypt palette is unchanged.

The new bounded region-events-v1 adapter imports 21 source touch regions and
11 wall-mounted switches. The four Amon switches unlock their source door; the
entrance pair unlocks its lift. Source counted relays, activation prerequisites
and delays are represented by one-shot dependencies. Twenty-nine source enemy
or spawner representatives use these events; five genuinely placed enemies fill
the roster. The final ankh still requires all 34 defeats. The former invented
3/6/12-kill east/west/north encounters are removed.

This remains an adaptation, not the complete TFE script interpreter. Source
spawner populations are condensed to fit the actor budget. Death relays, keys,
rotating obelisks, trap-close actions, stacked secrets and swimming are not fully
imported. Some switch panels move to nearby walls where SSA lacks their original
raised supports. Unsupported relay outputs do not gain invented effects. Source
IDs, selected spawners, counts and omitted fields are recorded in PORT-REPORT.json.
The entrance lift cycles from its lower stop instead of reproducing the source
upper-start sequence. These limits should not be described as full TFE fidelity.

The soundtrack remains an 84-second sampled stereo XM of local Karnak Enter
Complex Medium. Dynamic combat music transitions are not reproduced. Intro,
NETRICSA, loadout, score tally and ending reuse the existing campaign adapters.

The editable GRO contains flat UDMF, JSON definitions, indexed PNGs, XM and loose
SLADE resources, with no nested archives, WLD or ROM. The builder refuses to
overwrite existing packs. Native admission, hashing and cache invalidation remain
mandatory. The installed previous pack is backed up before replacement.

Validation: python scripts/test-karnak.py. This checks the exact start, palette,
player-radius routes including palms, height connectivity, malformed map/event
admissions, wall contacts, all-cell placement and a defeat-injected final ankh.
The native probe checks four views in Original, Software and Vulkan, four-switch
gate ordering, two-switch lift ordering, a delayed region spawn, wide arithmetic,
full XM looping and independent SFX. See karnak-advance-validation.json for the
actual run results. No complete manual playthrough is claimed.
