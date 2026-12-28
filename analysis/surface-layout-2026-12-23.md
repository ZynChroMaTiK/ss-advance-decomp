Surface stain placement and contours, 2026-12-23.

Dry floor/ceiling stains previously selected a small set of stamps inside fixed
eight-tile boxes. This caused repeated rectangular clumps and strong placement
boundaries. Placement now uses a continuous periodic field at three scales,
seeded by level and surface. A quantile threshold keeps approximately 49% floor
and 46% ceiling tile occupancy. Doubled cells retain the existing broad
corner/edge/full topology; the seed also varies their grid phase. Noise tiles,
the 64x64 wrapping grid and world anchoring remain intact.

The fixed stain atlas now varies exposed contours substantially instead of
following an almost constant inset. Concave corners use radial distance rather
than the previous max-axis approximation. Feathering reaches full coverage
inside the shape while preserving binary two-color pixels and exact joining
ports. No per-frame coordinate warping, extra blending or per-pixel procedural
sampling was added. Layout is built at level initialization; the immutable atlas
is built once per process. Render loops and Vulkan shaders are unchanged.

Only `src/surface_decals.c` changed among production C/header/shader files.
Bundled `decal_defaults.bin.z` was regenerated from the native exporter. Empty,
full and noise tiles remain byte-identical, as do dry wall-edge and all water
sheets. The installed Heritage pack's four stain sheets were first reproduced
exactly from the retained authored artwork and old defaults, establishing that
they were stock inputs. They were then regenerated using the existing artwork
pipeline and new coverage masks. Exactly four PNG entries changed; all 3,833
other archive entries, including water, walls, fonts, palette, manifest and
exclusions, retain identical contents. The original archive is backed up under
the dated evidence directory. Other installed packs and saved profiles remain
unchanged. Custom artwork is not rewritten by the runtime.

The regression added to `test_decal_assets.c` fails on the original layout:
adjacent occupied-pair counts across the eight boundary phases range from 3,274
to 21,868. The new layout ranges from 14,390 to 14,584. Existing assertions for
every tile type, compatible ports, density, world wrapping, stored-pixel sampling
and water exclusions remain intact. All 16 level seeds and both surfaces retain
deterministic layouts. Visual evidence includes
`build/surface-layout-2026-12-23/placement-comparison-final.png` and
`build/surface-layout-2026-12-23/contour-comparison.png`, plotted from actual native
exported pixels rather than concept art.

Main Release and SSA_VULKAN=OFF builds pass. Each native surface run passes
47,918,171 assertions over 61 draws; Windows, no-Vulkan and Linux captures and
exported layout/sheet bytes match exactly. All 38 CTests, native Vulkan paired
rendering, GPU effect comparisons and the controlled co-op renderer/frontend
fixture pass. Water and decal-disabled before/after captures remain exact.
Heritage native admission passes; its real frontend passes 24,617 checks with
startup application, toggling/restoration and all three renderers. Linux
ASan/UBSan/leak checks pass both decal asset and surface fixtures without
diagnostics. This is component coverage, not a full-engine sanitizer result.

The existing decal adapter suite passes with only its historical report output
redirected into fresh evidence. It retains malformed-input rejection, legacy
source aliases/conversion and bundled-export equality checks. All 32,768 Heritage
border-sample comparisons match the native ports. The installed updated pack
already hits the normal prepared cache: 0.43 seconds in the recorded local run;
the initial candidate preparation took 83.39 seconds. These are local timings,
not startup/FPS guarantees. No physical display/LAN/listening or new full campaign
acceptance claim is made.

See `analysis/surface-layout-validation.json` and
`build/surface-layout-2026-12-23/manifest.json`. Before snapshots, the expected
negative layout test, initial layout-only captures and both staging attempts are
retained. The first staging diagnostic was caused by reusing mutable ZipInfo
objects when reading/writing two archives; the original archive bytes were never
changed. Copying those metadata objects fixed the verifier. The final pack was
installed only after native and frontend validation. The dated runners retain
commands for Windows, sanitizer and adapter checks; use fresh output directories
for reruns, and keep fixed-port CTest/multiplayer fixtures sequential. Historical
reports remain unchanged and describe their original snapshots.
