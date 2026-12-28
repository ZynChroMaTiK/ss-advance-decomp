# Masked portal walls (fences)

Implemented 2026-10-24 for custom map previews and campaign `.ssamod` files.
The original WOD0 sidedef has a middle-texture slot on two-sided lines, but the
original renderer does not draw that surface. This feature retains the WOD0
record layout and adds explicit native profile admission, rendering and movement
semantics. It is not a fence feature usable by the unchanged GBA game.

## Authoring in SLADE SSA

Create a strict indexed PNG using the map's shared RGB555 palette. Index 0 is
transparent; all other indices are opaque. Create a material with
`opacity: {"mode":"masked","transparentIndex":0}`, repeating U/V and
`worldUnitsPerTexel: 2`. Use 32, 64 or 128 pixels for each dimension; authored mips
remain unsupported. The compiler creates nearest-sampled indexed mips.

Register a family alias and assign it to the middle texture on **both sides** of
a shared two-sided line. Both sides must use the same alias. Set the line's
**Blocking** flag for a barrier, or leave it clear for a passable masked surface.
SLADE's existing side-texture and line-property editors provide these controls.

The first profile supports up to 16 fence lines. A fence fills the shared opening
between the higher floor and lower ceiling. Texture V starts at the opening's
top and repeats; horizontal offsets work independently on each side. Vertical
offsets must be zero. Existing upper/lower textures still cover height changes.
Masked materials cannot also be assigned to solid outer walls, upper walls or
lower walls. Blending, scrolling, top pegging and per-texel collision are not admitted.

Gameplay profile v4 additionally admits `dontpegbottom` on a masked portal
middle. This anchors one texture-height panel to the higher adjacent floor,
clipped at the lower ceiling, instead of repeating vertically. Horizontal tiling
and offsets remain unchanged. A 128x32 image is therefore a 64-world-unit railing.
This is visual height only: blocking still applies across the whole portal line.
The Asterion 0.4.0 source includes separate Egyptian/Roman low-fence textures.

Use Compile Map Preview, Compile Campaign Preview or Export Runtime Mod. Linked
campaign builds use the same material/override resolver. Static sprite objects
can share the map. `build/ssa-fences.ssaproj` is an editable solid-fence example;
`build/ssa-fences.ssamod` is a two-map campaign with passable fences for traversal.

## Rendering and collision

Software and Vulkan render masked surfaces with depth testing; transparent
texels write neither color nor depth. Sprite billboards in this new map profile
also use depth testing, so bars cover actors behind them while actors in front
remain visible. Original-map sprite silhouette/painter rules are unchanged.

For fence maps, Original display mode renders the world with the shared software
depth renderer at the original 120×120 indexed viewport and fixed projection,
then uses the existing HUD/display composition. Effects are quantized to the
same palette. This is a custom-map extension, not the recovered GBA rasterizer.
ROM maps and map-preview versions 1/2 retain their existing Original renderer.

Blocking fences stop movement across the entire opening, including transparent
holes. The native map-query extension applies only to admitted version-3 maps.
Sight and hitscan retain open-portal semantics; this profile does not implement
bullets passing through individual texture holes. Projectiles that use movement
queries encounter the full barrier. Fences are not destructible or scripted.

## File and admission contract

Fence maps use `ssa.map-preview` version 3 and scene magic `SSAMAP03`. Versions
1/2 remain compatible. Header offsets and texture payloads are unchanged:

For gameplay v4 (`SSAMAP04`), scene offset 50 bit 3 declares bottom-pegged
fences, requiring the existing masked-portals bit 1. Such lines use flags 20/21
(ordinary passable/blocking flags plus 16). Native validation requires this bit
if and only if at least one short fence is present. Runtime packages likewise
require exactly `bottom-pegged-fences-v1` when any embedded map uses it. The
shared Software/Vulkan world path and indexed GBA-display fallback draw the same
floor-anchored geometry, using the base texture height even when a mip is chosen.
ROM maps and older profile admission are unchanged.

- Scene u16 at offset 50: bit 0 means the static-object extension follows the
  texture records. All other bits must be zero. No extension is present if clear.
- WOD0 two-sided line flags: 4 for passable, 5 for movement blocking. One-sided
  walls retain flag 1. Middle texture IDs live in the existing sidedef slots.
- Two-sided middle textures have implicit index-0 masking. They must agree on
  both sides, with zero vertical offset and no opaque-surface reuse.
- At least one fence must exist in a version-3 map. Object extension bounds and
  palette/geometry/archive validation remain mandatory and failures atomic.

The runtime manifest requires `masked-portals-v1` iff any campaign map uses this
profile. `static-sprites-v1` is required independently iff objects are present.
The loader checks both against admitted nested content. Unknown, missing or
gratuitous capabilities fail. Package identity and checkpoint isolation cover
these bytes without changing original save formats or arena compatibility.

`SsaMapAssets.masked_portals` occupies former alignment padding in the host
structure. It defaults to zero for ROM and older preview loads; it is never
read from an original map flag. WOD0 layout and existing host member offsets are
unchanged. The original geometry differential suite checks the zero-flag path.

## Checks

`python scripts/test-masked-portals.py` checks blocked/passable movement, two
overlapping fences, both viewing directions, pitch, sprite visibility through
holes and occlusion in front/behind, Software/Vulkan rendering, the Original
display extension, malformed admission, campaign capability checks and CLI
snapshots. It records results in `modding-masked-portals-validation.json`.

The authoring suite checks deterministic compilation, conflicting assignments,
versioning and combinations with static objects. The geometry ROM oracle,
focused native regressions and legacy map/sprite/package checks protect existing
behavior. These are focused tests, not a full original campaign playthrough.

Validation result: 99 authoring tests and native SLADE integration passed; all
16 focused native regressions passed on the isolated rerun. The first concurrent
run timed out in multiplayer_frontend while rendering checks were active.
The original geometry oracle passed 62,118 comparisons; Vulkan validation passed
8,453,270 checks and 30 paired scene draws with zero validation errors. The fence
suite passed both movement modes, eight malformed maps, capability rejection and
three display-mode snapshots. Original ROM SHA-1 remains unchanged.
