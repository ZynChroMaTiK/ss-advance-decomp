# Weighted Voronoi decal placement

Dry floor and ceiling decal placement now uses seeded, multiplicatively weighted
Voronoi regions instead of the previous mixture of square-grid noise fields.
The 64 sites have sub-cell positions across the entire periodic domain. Two
equally sized sets compete for stained and clear areas; random site weights vary
region sizes and curve their boundaries. Neighboring stained regions merge,
avoiding a visible network of Voronoi polygon outlines.

Only placement changes. The quantile threshold retains approximately 49% floor
and 46% ceiling coverage. Doubled cells retain the existing broad corner, edge
and full-tile topology. The 64x64 wrapping layout, seeded phase, world anchoring,
texture variation selection and exact ports remain. This is still a tile-based
layout with the existing large repeat period, not an infinite procedural surface.

The layout is calculated at level initialization using bounded integer work:
131,072 site-distance evaluations for both surfaces. Squared distances and ratios
use 64-bit intermediates where needed. The temporary site array occupies 768
bytes; no additional data is retained per level. Per-frame samplers, rendering
loops and shaders are unchanged. GBA, Software, Vulkan and multiplayer continue
to consume the shared prepared tables.

The actual exported decal sheets are byte-identical before and after, including
wall-edge and water artwork. Installed mods and bundled art were not rewritten.
Graphics packs use the new placement through the existing shared sampler.

## Evidence

`build/surface-voronoi-2026-12-26/placement-comparison.png` shows actual sampled
native tile artwork arranged by the before/after tables for level 0, floor and
ceiling. `comparison.json` records coverage for every level/surface and exact
capture comparisons. Nineteen baseline captures remain identical, including
decals-off, tile-library, dry-edge and water-only captures. Eleven captures
change where dry stains are visible; the pool scenes also contain dry surfaces.

Main and no-Vulkan native surface checks each pass 48,003,076 assertions over
61 draws. All 16 level seeds and both surfaces pass asset/layout validation,
including deterministic layouts, every tile type, joining ports, coverage and
non-repeating occupancy under 8/16/32-tile translations. The no-Vulkan exported
tables, sheets and all surface captures match the main build exactly.

The existing Vulkan/software comparison passes 15,406,761 checks, 34 draws and
18 sprite-order cases, with zero Vulkan validation errors. Its existing raster
comparison tolerances remain unchanged; this is not an assertion that all GBA,
Software and Vulkan pixels are identical.

Six alternating paired benchmark runs, each with 256 initializations after
warming the shared atlas, average 0.4534 ms before and 0.5845 ms after. This is
approximately 0.1310 ms extra decal preparation per level on this machine with
a synthetic palette. It is not a frame-time, whole-level-load or universal FPS
measurement. Individual results are preserved in `init-timings.json`.

Before sources, executables, exports and captures remain in the evidence
directory. An exploratory elliptical-distance variant is archived separately;
the final implementation uses ordinary weighted squared distances, whose
component-wise wrapping gives the nearest periodic image without extra image
searches. Older surface audits remain historical snapshots. See the companion
validation JSON for final build and component-sanitizer status. No physical
display/LAN/listening or full campaign acceptance is claimed.
