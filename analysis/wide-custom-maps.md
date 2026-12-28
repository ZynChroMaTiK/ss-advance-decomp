# Wide custom maps (2026-10-30)

`wide-coordinates-v1` is an optional, bounded extension for convex custom maps.
The compiler selects it when a convex map has a vertex outside ±8192. Scene v4
offset50 bit8 declares it, and the native campaign must agree exactly with the
runtime manifest. It requires both `convex-cells-v1` and `architecture-v1`.
Existing maps retain their previous limits and recovered arithmetic.

- Coordinates: ±32000, maximum XY span64000; each line vector must fit±32767.
- Wide geometry budgets:2047 cells,5120 lines,8192 vertices and9216 segments. Ordinary
  convex maps retain512/2048/4096.
- Wide maps use256-unit collision blocks instead of128. WOD0 remains bounded
  to262140 bytes. Larger wide maps use WOD1 (same section layout, zero u16 size
  sentinel, validated container length up to1MiB). Block words remain65535. WOD1 reject-word count zero denotes the full
  sector-count-derived zero matrix when it exceeds65535 words; its actual bytes
  remain present, range-checked, non-overlapping and immutable.
  WOD1 requires wide capability; no original ROM format is changed.
- Wide texture dimensions may be32/64/128/256/512 independently, at the existing
  two world units per texel. Rectangular source art need not be squeezed square.
- Static sprites may be8..512 pixels, with even width, the existing bottom-center
  pivot and two units per texel. Wide maps admit up to256 scenery instances with
  cylinder radius128 and height1024. Ordinary convex/BSP maps retain64/16 instances
  and radius32. The6MiB shared decoration-bank and8MiB prepared-map bounds remain.
  Native storage stays outside the100-slot simulation pool. World queries extend
  collection only for large static props; item/script touch ranges stay unchanged.
- Wide custom maps admit25 doors/lifts; ordinary convex/BSP profiles retain16/8.
  Counts17..25 use SSAMOVE2 plus32-bit switch/event mover masks. Existing
  runtime mover/audio storage already supports25. See modding-gameplay.md for
  block layouts. No original ROM or multiplayer protocol change.
- Wide door upper stops may exceed the original224-unit opening, within the
  existing2048-unit stop limit and the authored ceiling. Older profiles retain224.
- The complete prepared map remains below8MiB. No archive limit is relaxed.

Block queries subtract coordinates in64 bits. Wide wall/slide intersections use
double cross products, avoiding overflow at opposite map limits. Wall collection
retains line order; weapon collection visits each registered sector list once.
Finite weapon rays preserve bounded displacement when their endpoint crosses
signed16.16's limit; unlimited attacks retain their segmented boundary checks.
Enemy distances, nearest-target selection, facing, path direction and explosion
distance use wider intermediates for this profile. Encounter safety checks avoid
squaring an unrestricted fixed-point delta.

World positions are still signed16.16, and map coordinates remain signed16-bit.
This is not an indefinite-world implementation. The margin to±32768 is reserved
for movement/probes. Truly larger worlds need a new coordinate representation or
streaming/local origins across simulation, serialization and rendering.

Original display uses the shared indexed PC renderer; this extension does not
claim compatibility with a stock GBA executable/hardware. Original ROM data,
arena protocol, simulation actor limits and older compiled identities are unchanged.

Karnak0.3.0 is the integration fixture: a single62600×34840-unit level at40 units
per TFE metre. `scripts/test-karnak.py` checks source bounds, start, horizontal and
height connectivity, malformed map/event admissions, native movement/rays, opposite-
bound combat arithmetic, all three renderers and music. See its validation JSON
and `build/karnak-advance/doom-regression.log`. No full manual playthrough claimed.
