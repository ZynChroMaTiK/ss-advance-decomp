# Karnak Advance

A local, editable adaptation of Classic TFE's Karnak Demo for Serious Sam Advance.
Enable it in Options > Mods, then Single Player > Custom campaigns. Explore the
temple wings, defeat every defender and collect the sanctuary's golden ankh.
Use E on the small stone sphinx switches. Most use their own64-unit solid sector; the two shrine panels use the existing sphinx plinths.
The relief depresses and its indicator changes from red to green. Four Amon switches unlock its gate; the entrance
pair operates the lift. Source touch regions schedule enemy encounters.

Version 0.7.10 uses a floor footprint from transformed source brush faces,
including separate static ground brushes and architectural columns. One
continuous level retains 40 SSA units per TFE metre and the original player
start/facing. The two-metre starting terrace is now 80 SSA units high. Source
slopes become flat stairs; small elevation details use 16-unit bands and XY
boundaries share a two-unit grid. No world meshes or sloped surfaces are rendered.
The original Advance Egypt sky, its extended upper bank and palette remain in
use. Exterior wall volumes use ordinary raised-floor sectors to define their tops independently of the sky. Per-wall sky trimming is not
supported; outdoor boundary sectors use stable source-derived heights. The two
small switch temples use their source 14-metre outer height, 11 real windows
each, perimeter roofs and open sky over their central sphinx plinths. Both
small sphinx models use their source scale and directional views. Their switches
use narrow panels on the original masonry supports; no additional pedestal blocks their approach. Shrine ramp slopes
and tapered cheeks are omitted in favor of four broad flat entry steps. Slanted
source faces cannot become walls; wall heights sample the nearest actual face
at the boundary rather than inheriting a nearby building's tallest point.

Exterior-facing sector shells are limited to fully roofed rooms. Partly roofed
halls, both small shrines and the central Ra colonnade remain open. Ra's raised
side/front sills form ordinary window sectors, joined to the surrounding ground.
The small shrine windows retain their original sill and lintel heights.
Eighty-seven wall-top cells fill only closed voids fully covered by an original
flat opaque roof face. Remaining exterior boundary heights remain source-derived.
The central Ra temple includes its restored inner chamber, second doorway and
corridor; the old import crop no longer ends the map behind its entrance.
Flat source ceilings retain their exact heights, including 640/800-unit temple
rooms. Door surrounds keep the higher original ceiling when present and retain
the established minimum lintel clearance. Wide custom maps support5,120 lines and9,216 wall segments;
other geometry, archive and runtime limits remain unchanged.

The original eight-metre exterior sand shelf now continues beyond the enclosing
walls. Its real source footprint is clipped to the bounded map and never replaces
existing rooms or courtyard floors. The164 flat sectors include narrow,
low boundary rims that terminates the map without a tall wall against the sky.
Ordinary outdoor skies share a2,176-unit ceiling above the highest solid columns;
shrine windows, the detailed Ra frontage, roofed doorways and remaining physical
boundary exceptions retain their local heights. No renderer change is needed.

The rear entrance behind the original player start is now openable from either
side. Its source leaves 139/352 are recovered at their closed markers, with the
same roofed masonry surround as the other doors. All five supplies beyond it
remain accessible. This pack requires the updated wide-map mover reader: it has
17 doors and one lift; wide custom maps now support up to25 movers.

Doors use one rectangular moving sector, sealed jambs across the containing
passage, and simple approach rooms with consistent floors/ceilings. Their source
widths remain independent of texture dimensions. One original TFE Oasis/Block01
block fits each opening, with continuous texture phase across split faces.
Source arched door/door-surround atlases are replaced with plain base masonry.
Fixed door recesses use continuous masonry courses on both sides, avoiding
isolated painted trim fragments. Each threshold meets both approach floors;
fixed ceilings leave at least 32 units above the fully open leaf.
Roofed surrounds cover the full original passage width for 192 units on either
side of each door, closing the sky strips beside the narrow walking lane.
The courtyard beyond each surround retains its sky.
Small angled frame returns and adjacent facade strips are roofed too; they keep
their existing sector boundaries and facade heights.
Original wall faces provide materials, texture orientation, approximate
repeat size and phase through ordinary SSA sidedefs. Artwork is uniformly scaled
to preserve rectangular proportions; short trims tile into the minimum texture
size. Door fill and edge strips repeat at their original density. Floors retain
palette-derived source material colors. Bounded variants approximate unusual UV
mappings and layered wall bands. Outdoor walls use their owning sector heights.
Only referenced materials, including pressed switch states, are packaged.

The map contains 1,834 convex cells, 4,835 lines, 52 wall materials, 70 solid column/obelisk volumes and
18 doors/lifts. It includes 40 animated palms, 16 directional sphinxes, seven
Amon statues and one Toth Monkey, rasterized from local TFE models. Fixed scale
and bottom pivots are preserved. The eight-direction views correct the handedness
change from TFE to SSA. Palm sway uses eight distinct sampled source poses,
reusing reverse poses for a visible six-second wind cycle (adapted from 20 seconds).
There are 90 scenery objects within the existing wide-map 256-prop limit.
26 light holders use source-model sprites with eight directional views and small
solid footprints. This includes all six former fence placeholders, whose portal
cuts have been removed. Unsupported elevated holders are omitted rather than
left floating; their source IDs and reasons appear in PORT-REPORT.json.
There are 34 enemies and 26 pickups. Touch regions and switches feed event relays.
Original spawner counts are condensed to representatives; full death/key scripts,
rotating obelisks, trap-close actions, stacked spaces and swimming remain adapted
or omitted. Some switch outputs remain unsupported. Door leaves rise vertically
rather than sliding sideways. This is not a complete TFE gameplay interpreter.
See PORT-REPORT.json for source IDs and adaptations.

NETRICSA data and the original completion tally are included; there are no intro
or ending cutscenes. Local Karnak Enter Complex Medium plays as sampled stereo XM, without
dynamic music changes. No full manual playthrough has been claimed.

The .gro is the editable source: mod.json, plain maps/karnak.udmf, definitions,
indexed PNGs, XM and loose resources. Open it directly in SLADE SSA. There are no
nested archives; edits invalidate the disposable game cache.

Rebuild from your own installation (Pillow, Shapely 2.1, NumPy and SoundFile):

    python editors/slade-ssa/examples/karnak-advance/create.py --world "C:/Program Files (x86)/Steam/steamapps/common/Serious Sam Classic The First Encounter/Levels/KarnakDemo.wld" --output mods/karnak-advance.gro

The builder refuses to overwrite existing packs. Preserve your edited source.
Croteam owns the original artwork and level; this locally generated pack is not
a redistribution grant. Original TFE files and the SSA ROM remain unchanged.

Column footprints are real raised-floor sectors, simplified to four straight
sides at their source positions. Very tall obelisks are capped to the existing
2048-unit floor limit. Original brush vertex tables are unordered and are no
longer mistaken for edge loops. Partly roofed halls and the Ra colonnade are
not enclosed by generated facade envelopes. This is a PC custom-map adaptation,
not a stock-GBA-compatible map, even in Original display mode.

Version0.7.8 normalizes sky heights across connected ordinary walkable areas,
using the area-dominant height within each region. Real roofs, facade strips,
solid columns, Ra's detailed precinct and both small switch temples retain their
local heights. All11 switches use separate64x64x64 stone sectors and32x32 state
textures; the original sphinx relief keeps its2:1 proportions. No source wall
artwork is enlarged; short trims repeat and panel fills tile. The existing
geometry caps and all renderers are unchanged.
