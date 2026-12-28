# Custom sprite objects

Implemented in the unified editable `.gro` workflow and prepared campaign consumers.
The source assets remain `.sprite.json`, `.object.json` and strict indexed PNG.
Every sprite uses the map's single RGB555 palette and index 0 transparency.
The same actor resources feed Software, Vulkan and Original renderers.

## Directional and animated decorations

Convex gameplay maps can now opt into `decorative-sprites-v1`. This uses the
same `.gro` Sprite, Animation and Object definitions, with type-100 map things:

- Use one or eight full directions, without mirrored views. Store frames in
  direction-major order, with the same number of temporal frames per direction.
- All frames share dimensions, bottom-center pivot, palette and world size.
  Each direction has 1..32 temporal frames. The thing's angle orients an
  eight-direction object; one-direction objects remain camera-facing billboards.
- An Animation references the Sprite and has only an `idle` sequence, with
  1..64 steps referencing first-direction frame names. Each step lasts 1..3600
  active 60 Hz ticks. `loop: false` holds the last frame. Events are unsupported.
- The Object references this Animation. Collision and placement rules remain
  the same as static props. Animation freezes while simulation is paused.

Image banks are shared across placements, limited to 64 banks/objects and 6 MiB
of decoded imagery. The existing 8 MiB prepared-map limit still applies. The
compiler emits scene-v4 bit 11 and an owned `SSADECO1` bank/placement block;
native admission requires exact capability agreement. Resource ownership and
world/scenery counts retain their existing invariants. No world meshes, slopes,
arbitrary behavior scripts or original ROM animation changes are introduced.
Legacy static definitions continue to use their previous encoding. The sections
below describe that legacy profile. Tests: `scripts/test-decorations.py` and
`analysis/decorative-sprites-validation.json`.

Wide convex maps additionally admit static images up to512×512 and cylinder
height1024, retaining radius32, bottom-center pivots and two world units/texel.
These require the native-validated `wide-coordinates-v1` profile; other maps retain
the128-pixel/256-unit limits below. See [wide-custom-maps.md](wide-custom-maps.md).

## Authoring in SLADE SSA

Open `build/ssa-static-sprites.ssaproj` as a working example, or create an indexed
image and Sprite/Object definitions through the existing SSA resource commands.
Paint the PNG with SLADE's graphics editor. Configure the JSON definitions:

- Sprite: one frame, `directions: 1`, width 8..128 pixels (even), height 8..128,
  bottom-center pivot `[width/2, height]`, `worldSize: [width*2, height*2]`.
  The frame can be a rectangle within an atlas; at least one texel must be visible.
- Object: reference that sprite; leave animation, interaction, health, drops and
  effects empty/zero. Use `collision: {"shape":"none"}` for decoration or
  `collision: {"shape":"cylinder","radius":24,"height":64}` for a solid prop.
  Cylinder dimensions are whole world units: radius 1..32, height 1..256.
- In the map editor place type 100, give it a unique `user_ssa_id`, and set
  `user_ssa_definition` to the object's registered ID. Height supports
  `floor_relative` (default) or `absolute` through `user_ssa_elevation`.
  Billboards always face the camera; placement angle does not rotate their art.

Legacy BSP maps admit16 objects; admitted `convex-cells-v1` maps admit64 static props. Centers must lie strictly inside one
sector. Art and cylinders must fit its vertical space; solid cylinders must clear
sector boundaries, the player start and other solid cylinders. These restrictions
are checked by both compiler and native loader. Companion JSON placements remain
unsupported: use the map editor's type-100 things as the placement authority.

Use **Compile Map Preview**, **Compile Campaign Preview**, or **Export Runtime
Mod**. **Link Campaign Profile** also resolves sprite/object definitions and
custom overrides, including object references embedded in map sources. Image
payloads retain their owning package paths and the shared-palette validation.
The existing SLADE command bridge calls this updated backend; no separate editor
or bitmap application is required. Frame/pivot editing is still through JSON.

## Runtime and collision scope

Objects occupy ordinary stable actor-pool slots and are owned by the map runtime.
They have no controller, animation playback, health, interactions, drops or script
events. Their immutable single-frame images occupy resource IDs 203..218;
original resources and arena cosmetic IDs retain their values.

Collision blocks horizontal movement when the query body's vertical interval
overlaps the prop and the two cylindrical footprints overlap. Tangency passes.
Decoration never blocks movement. This is an opt-in native world-query rule for
the custom entity type; the recovered contact routine and its original X/height
quirk are unchanged. Static props do not provide floors or platforms and are not
damageable targets or hitscan cover. Transparent texels do not cut holes in the
collision cylinder. Projectile-specific collision behavior is not certified by
this milestone. Transparent fences are covered separately by the
[masked portal profile](modding-masked-portals.md).

The actor animation freeze flag preserves frame zero; no custom image index is
used to index the original ROM animation table. Native resource ownership moves
from the validated preview into the game and is freed on teardown. No arena
protocol, recovered routine, original ROM data or original save format changes.

## Compiled profile

Object-free maps without fences keep `ssa.map-preview` version 1 and `SSAMAP01` unchanged.
Maps containing objects use version 2 and scene magic `SSAMAP02`. The original
scene header, WOD digest, palette and texture records retain their offsets.
WOD0 still has zero things. The extension follows the last texture's pixels:

| Field | Encoding |
| --- | --- |
| Object count | little-endian u16, 1..16 (1..64 with convex-cells-v1) |
| Reserved | u16, zero |
| Each object's X, Y, absolute bottom Z | three signed little-endian i16 |
| Image width, image height | two u16 |
| Cylinder radius, cylinder height | two u16; both zero for decoration |
| Reserved | u16, zero |
| Image pixels | width × height bytes, column-major palette indices |

The fixed record before pixels is 16 bytes. Each placement carries one image;
there are no embedded pointers, animation programs or external palette tables.
Truncation, trailing bytes, unknown versions and nonzero reserved fields fail
atomically. Existing 8 MiB map and 64 MiB campaign bounds remain in force.

Campaign runtime manifests additionally require `static-sprites-v1` exactly when
at least one nested map contains sprites. Missing or gratuitous declarations
fail native admission. Capability and payload changes alter package identity,
so existing map-entry checkpoint isolation also covers these objects.

## Validation

Run `python scripts/test-static-objects.py` for compiler/native admission,
decorative traversal, solid blocking, circle-versus-square and height tests,
180 frames per object mode, rendering visibility, malformed map rejection,
campaign export/playback and capability enforcement. The script also creates
the source example, two map previews, a campaign `.ssamod`, and three renderer
snapshots. Results are in `modding-static-sprites-validation.json`.

`test_static_objects.py` in the authoring suite covers unsupported semantics,
placement bounds and linked cross-package sprite replacement. These are focused
checks, not an original campaign playthrough or a complete modding-support audit.

## Convex-map scenery storage (2026-10-28)

Convex-map props live in a bounded64-entry game-owned array and link into the
world's collision lists, separately from the original100-slot simulation pool.
The gameplay actor quota remains64. Render snapshots append props after live
simulation sources (164 maximum), including Original's shared indexed path,
Software, Vulkan and reflections. Original BSP maps retain their existing prop
storage and16-object limit. Arena behavior/protocol is unchanged.

The spawn runtime records `scenery_count` after ordinary plan adoption, preserving
its invariant: live simulation count + scenery count equals world entity count.
AI, damage, animation dispatch and projectile allocation still use the original
pool. Static bodies remain excluded from targeting and shot collision.

Convex props may overlap each other and straddle wall/cell boundaries, matching
imported authored scenery. Their centers must remain strictly inside one admitted
cell, with bounded image, radius1..32, height1..256, vertical fit and player-start
clearance. Legacy BSP placement still enforces cylinder boundary/overlap checks.
Convex props may occupy lifts only when the complete sprite fits at the upper
stop; their floor-relative offset follows lift movement. Doors still reject props.
No new arbitrary object behavior is enabled. Existing native validation and
exact capability checks remain mandatory; old builds reject the expanded count.

The Doom0.3.0 example contains378 props (295 solid), including barrels as static
movement obstacles, not destructible/exploding actors. Five authoring tests,
legacy static-prop consumer tests, all-map native collision probes and16 malformed
packages cover the extension. See `doom-decor-validation.json`.
