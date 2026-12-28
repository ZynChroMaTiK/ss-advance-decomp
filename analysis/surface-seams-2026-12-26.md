# Surface stain border grid — 2026-12-26

The previous interior redesign retained denser, uncorrelated legacy speckle at
the tile borders. Full-tile border coverage averaged 69.71%, versus 52.19% in
their centers. The fixed-width transition also changed the texture statistics
around every tile. Together these made a visible grid despite exact pixel joins.

Shared borders now use the same warped deposit/grain model as the independent
interiors. A common periodic field preserves exact joining pixels. A spatially
varying transition selects between fields instead of averaging their thresholds,
which would introduce a variance band. Common-field coverage is balanced with
the interior. Exposed stain contours retain a gradual loose-grain feather.

The final exported full tiles measure 54.77% border coverage and 52.19% center
coverage, reducing that specific contrast from 17.52 to 2.58 percentage points.
The new asset regression bounds aggregate border/center contrast to 6.25 points;
the old exported tiles fail this bound. The existing coverage, feathering,
porous-interior, exact-port and rendering assertions remain unchanged.

This intentionally replaces the old frozen border artwork: preserving those
pixels perpetuated the reported grid. Compatibility between neighboring tiles
is retained and checked across all 16 exported seeds, both surfaces and all four
banks, including wrap boundaries. Noise/empty cells, dry edge sheets, water,
placement and bank tables are byte-identical to the previous pass. Thresholds
used by the renderer's distance fade are unchanged. All work remains in atlas
initialization, with no new per-frame sampling, shader or upload work.

The bundled defaults and four stock Heritage stain sheets are updated. The
Heritage builder already takes these dry sheets directly from defaults, so it
requires no further change. The other 3,833 archive members remain unchanged.
Candidate native admission precedes installation, and installed mod caches are
prepared for the updated compiler identity.

Evidence is in `build/surface-seams-2026-12-26`: before files/executable/pack,
the first candidate (7.85-point border contrast), exported masks/layouts, density
metrics, actual renderer captures, comparison image, builds and component checks.
The initial diagnostic script was renamed from `inspect.py` to avoid shadowing
Python's standard-library module; this was a diagnostic-script issue only.
`seam-comparison.png` shows the same full-tile bank arrangement and actual ceiling
coordinates before/after. It is generated from the exported masks, without
retouching the resulting game texture.

Final validation is recorded in `analysis/surface-seams-validation.json`:
main/no-Vulkan Release builds, native surface and Vulkan matrices, exact CPU
capture/export parity, adapter/legacy/rejection checks, installed Heritage native
rendering, and Linux surface/decal ASan/UBSan/leak checks. No prior report is
rewritten. This is not a physical-display review, whole-engine sanitizer run,
multiplayer replay or FPS measurement. Finite banks still repeat at long distances.
