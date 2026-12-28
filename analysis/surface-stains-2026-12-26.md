# Stain interiors and complete surface comparison — 2026-12-26

Dry stain shapes previously reused one internal stipple field within each art
bank. Different silhouettes therefore exposed recognizable copies of the same
detail. Each of the 13 stain shapes in each of the four banks now has independent
warped deposit, pore and grain fields. Larger irregular deposits break up the
uniform stipple; loose grain feathers the perimeter. Contours vary inside tiles
and blend to the original joining field, preserving the exact two-pixel ports.

These are baked once into the existing binary atlas. Sampling, GPU uploads,
shaders, renderers, distance-fade thresholds, gameplay and protocols are unchanged.
Sparse weighted-Voronoi placement, corner matching, noise-cell artwork, all layout
and bank tables, dry edge artwork and water remain byte-identical to the preceding
noise pass. There is additional one-time atlas work, not per-frame procedural work.

The bundled default sheets and the four stock Heritage stain sheets were updated.
Only cells 1–13 change; noise/empty cells and all two-pixel joining borders match
their previous versions. All 3,833 other pack members remain unchanged. The
Heritage builder now takes these sheets directly from the native defaults so its
older contact-sheet stencil cannot reintroduce repeating motifs in a later build.
Other authored art and other decal quantization are preserved. The installed
archive is backed up, admitted before replacement and prepared in the mod cache.

Validation includes both Release game builds, 47,756,268 native surface checks
and 61 draws per build, exact exported assets/layouts and 30 CPU captures between
main/no-Vulkan and Linux component builds, Vulkan's existing renderer matrix
(15,406,761 checks, 34 draws, 18 sprite-order cases, zero validation errors),
graphics adapter/legacy/rejection checks, native Heritage admission/rendering,
and ASan/UBSan/leak checks for the surface/decal components. The builder check
compares dry sheets with defaults and preserves other decal quantization behavior.
All original coverage, feathering, porous-interior and port assertions remain.

Early candidates with insufficient coverage or feathering are saved in
`first-pass` through `fourth-pass`. `fifth-pass` saves the otherwise passing
candidate that changed a few pixels in the second port row; the final pass
explicitly preserves that border. No assertions were weakened. Evidence, before
files/executable, candidate archives, final hashes and raw captures are under
`build/surface-stains-2026-12-26`. Earlier surface reports are unchanged.

`stain-interiors.png` compares the preceding noise pass with the new interiors.
`whole-surface-comparison.png` compares the original pre-Voronoi default floor and
ceiling with the complete current result at identical world coordinates. These
diagnostic images visualize actual exported masks and layouts; the separate
`on-0.png`, `on-6.png` and look-down PNGs convert actual engine fixture captures.

Four finite banks can still repeat over long distances. This is not a physical
display review, full-engine sanitizer run, multiplayer replay or FPS measurement.
See `analysis/surface-stains-validation.json` for final machine-readable evidence.
