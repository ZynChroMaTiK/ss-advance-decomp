# Joined edge texture lines — 2026-12-26

The shared edge transition sampled one fixed column of main-stain pixels and
repeated it along the wall. That produced horizontal bars and repeated clear
strips near each joining point. Exact endpoint matching alone did not prevent
this texture artifact.

The common transition now samples a two-dimensional patch. Coordinates continue
from the end of one tile to the start of its neighbor, with identical endpoint
pixels. Common depth variation uses the same continuous coordinate instead of a
constant value across the band. Independent interior crops, rounded open ends,
eight stored variants, shared floor/ceiling artwork and legacy aliases remain.
There is no frame-loop, shader, runtime placement or format change.

Across all 64 connected bank pairs, in the first 16 depth rows and a 16-pixel
window around the join, uniform rows fall from 122/1,024 to 24/1,024. Horizontal
pixel transitions rise from 2,560/15,360 (16.67%) to 4,696/15,360 (30.57%). These
are specific texture diagnostics, not a claim that all finite-bank repetition
has disappeared. A new native regression requires transitions above 20%; the old
exported artwork fails that bound. Exact port, coverage, wall-geometry and
override-sharing assertions remain unchanged.

Only the edge generator, its generated table and the surface regression test
change in production/test code. The two bundled edge exports and two stock
Heritage edge PNGs update together and remain identical across floors/ceilings.
Main stain/noise/water art and all layout/bank tables are unchanged. The other
3,835 archive members remain unchanged. Existing native alias/storage behavior
and the Heritage builder require no new changes.

Evidence is in `build/surface-edge-seams-2026-12-26`, including before sources,
pack and executable, exported masks, metrics, actual native captures, candidate
admission, installed cache verification and `joined-edge-comparison.png`. The
strip comparison uses the same eight banks at 2x uniform pixel scale. Small ticks
outside the strips mark joins; the texture is not retouched. Earlier reports are
preserved. Final results are in `analysis/surface-edge-seams-validation.json`:
main/no-Vulkan Release builds, native/Vulkan surfaces, exact CPU capture/export
parity, adapter and legacy checks, Heritage native admission/rendering and Linux
surface/decal component ASan/UBSan/leak checks. The earlier graphics-alias
sanitizer evidence remains historical; alias code is unchanged in this pass.
No physical display, full-engine sanitizer, campaign replay or FPS claim.
