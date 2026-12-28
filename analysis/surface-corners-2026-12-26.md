# Rounded stain corners — 2026-12-26

The four convex corner tiles now trim their exposed outline to a circular arc
centered on the filled corner. The 31-texel offset retains the existing connected
edge profiles. The rounded mask intersects the original ink: it can remove ink
but cannot add speckles, darken the outline or undo the border-grid correction.

Across four banks, 8,743 ink pixels are removed from the convex pieces (13.57%).
All other tiles, noise, dry edges, water, layout/bank tables and joining pixels
remain byte-identical. The contour adjustment is baked once into the existing
atlas; no renderer, per-frame sampling, GPU upload, gameplay or format changes.

Bundled defaults and the four corresponding stock Heritage stain sheets receive
the trim. The other 3,833 archive members are unchanged. The existing Heritage
builder already follows these exported defaults. Candidate native admission
precedes installation, and installed mod caches are prepared afterward.

The first native run failed the old feather-coordinate check: it sampled the
previous, larger outline after the rim had moved inward. That log is preserved
as `legacy-feather-coordinate.log`. The test now measures feathering relative to
the circular outline, retaining the same >20 rim pixels and interior/rim density
ratio requirements. It also retains the previous outside bound and adds the new
arc's outside bound. No coverage or feather threshold was reduced. Export checks
independently require removal-only edits, exact old joining pixels and no changes
outside corner cells 1–4. All joining comparisons across 16 seeds/both surfaces/
four banks remain active, as does the border-density regression.

Evidence, before source/assets/executable, actual native captures and comparison
are in `build/surface-corners-2026-12-26`. `corner-comparison.png` assembles four
actual corner masks at their common filled corner, for each bank, before/after.
It contains no artwork retouching. Earlier surface reports remain historical.

Final results are in `analysis/surface-corners-validation.json`: both Release
game builds, native surface and Vulkan matrices, exact exports and 30 CPU images
between main/no-Vulkan builds and Linux component sanitizers, graphics adapter
legacy/rejection checks, and native Heritage admission/rendering. This is not a
physical-display review, whole-engine sanitizer run, multiplayer replay or FPS
measurement.
