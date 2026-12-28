# Custom architecture and surface sectors

Wide convex maps can additionally use `wide-coordinates-v1`: ±32000 coordinates,
256-unit collision blocks, rectangular textures up to512 pixels and taller static
props/doors, while retaining the existing geometry counts and8MiB map limit.
See [wide-custom-maps.md](wide-custom-maps.md) for exact bounds and compatibility.

The optional `architecture-v1` campaign capability expands the bounded authored
geometry profile and adds explicit water/lava classification. Original ROM maps
and earlier custom profiles retain their behavior and admission limits.

The source remains editable SSA UDMF in `.gro`: convex clockwise sectors,
one-sided solid walls, shared portals, floor/ceiling heights and palette color
proxies. Solidity of columns and pilasters comes from holes between convex
walkable sectors, bounded by real one-sided walls. Planters are raised sectors;
their stone sides and soil top have perspective, contact, occlusion and reflection.
Only vegetation is a billboard. Trunks retain bounded cylinder contact; foliage
does not become hitscan cover. Geometry remains hitscan cover normally.

`user_ssa_surface` accepts `solid` (default), `water` or `lava`. Starts and movers
must use solid sectors. A palette index cannot be shared by water and dry floors,
because the common plane shader classifies by index. Explicit water classification
replaces the original-map color heuristic only in architecture maps. Reflections
and animated water decals still respect the user's graphics settings. Water does
not add swimming physics; the example uses shallow, walkable pools. Lava contact
at floor height uses the original fatal-floor policy, without overwriting a ROM
palette color. Being above its floor does not cause contact damage. This custom
hazard policy currently applies to the player; original enemy controllers remain
unchanged.

Admission limits are128 sectors,384 source lines,512 source vertices,768 compiled
segments,1024 compiled vertices and256 leaves. Architecture maps allow8192-unit
XY spans; older profiles retain4096. Coordinates stay within-8192..8192.
Existing height,
convexity, topology, integer BSP, material and placement checks remain mandatory.
The source rejects extended geometry without gameplay profile4. Native validation
keeps the previous16/96/256/64 sector/segment/vertex/leaf bounds when the optional
flag is absent. Source-sector scratch is heap-owned, and connectivity uses a
bounded matrix so sector IDs above63 cannot overflow a bit mask.

Scene header offset50 bit5 declares architecture. After the unchanged optional
gameplay/mover/switch sections, append `SSAARCH1`, little-endian uint16 sector
count, uint16 zero, then exactly one byte per sector:0 solid,1 water,2 lava.
Reject unknown values, mismatched counts, wet starts/movers, color-role conflicts,
truncation or trailing bytes. The native campaign consumer aggregates the bit and
requires exact equality with the runtime manifest's `architecture-v1` capability.
No unchecked JSON or validation bypass is introduced. Source-cache fingerprints
include the changed compiler; archives are recompiled on the next load.

GBA display uses the common indexed120x120 world renderer for this profile,
including ordinary original projection, palettes and HUD composition. It bypasses
the recovered100-wall workspace instead of extending its original ABI or rendering
the same world twice. Software and Vulkan use their existing scene paths. This
is PC support for the indexed display mode, not a claim that the expanded maps
run on original GBA hardware. Original campaign and arena protocol are unchanged.

Asterion0.7.0 uses69–73 sectors per map, two free-standing geometric columns,
gallery pilasters, seven32-unit-high geometric planters, one water court and one
recessed lava chamber on each map. Contrasting sector bands decorate floors and
ceilings without stretching wall textures into floor textures. Previous stairs,
paintings, switches, lifts, loadouts, encounters, story panels and completion
screens remain. See `asterion-courtyards-validation.json` for focused evidence;
full campaign playthrough remains manual.

Asterion0.8.0 enlarges the base layout scale from11/8 to2 (about45%), retaining
the64-unit construction grid and original wall-texel density. Pool promenades
grow to256 units and lava rims up to192; columns, planters and stair risers keep
their physical dimensions. Dedicated640x120 Egypt/Rome skies use the unchanged
episode palettes, matching horizontal endpoints and uniform top/bottom rows
with an eight-row transition. The shared indexed renderer now includes its1.5
vertical projection factor in godray coverage, matching its world geometry.


## Sector-only wall heights (2026-10-30)

Per-wall sky trimming is removed. `user_ssa_wallheight`, the
`sky-wall-heights-v1` capability and scene bit10/`SSASKYW1` are rejected by the
source/compiler and native admission paths. No renderer reads a separate wall
height table. Custom walls must use the owning sector's floor/ceiling heights;
short solid structures can use raised-floor sectors. Use ordinary lower sky
sectors where appropriate, with authored portal openings and lintels.

This does not remove Doom sky-to-sky boundary handling or change original ROM
maps. Old custom packs using the removed extension require a geometry revision;
it is not silently ignored. Current Karnak is revised accordingly.
