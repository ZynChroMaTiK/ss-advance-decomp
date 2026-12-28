# Dry surface noise tiles — 2026-12-26

The four noise cells now contain uneven microclusters of grains and small flakes,
with isolated grains and clear gaps. Ellipse sizes, orientation, centers and paired
grain directions vary deterministically by art bank. The empty two-pixel border
keeps the no-port joining contract. Noise now also participates in the existing
adjacent-identical-shape bank avoidance, including the wrapping edges.

This follows the sparse surface placement change. Larger stain shapes, placement
tables, non-noise bank choices, water and dry edge artwork remain byte-identical
to that accepted baseline. Atlas generation happens once per process; there is
no added procedural work in per-frame sampling, shaders or upload formats.

Bundled defaults and the four stock Heritage stain PNGs contain the same updated
noise cells. Every decoded pixel outside those cells is unchanged. The other
3,833 archive members are unchanged. The original pack is backed up, the candidate
passed native admission before installation, and the installed pack reuses its
prepared cache. The compiler identity includes bundled defaults, so the installed
campaign cache is also prepared for the new identity.

Validation: main and no-Vulkan Release game builds; native surface checks
(47,756,257 assertions, 61 draws each); exact no-Vulkan exported assets/layouts
and CPU captures; Vulkan checks (15,406,761 assertions, 34 draws, 18 sprite-order
cases, zero validation errors) under the existing raster comparison tolerance;
stock Heritage native loading/rendering (861,268 checks); graphics adapter legacy
and malformed-package coverage; Linux surface/decal ASan, UBSan and leak checks
with exact Windows exports/capture parity. New asset checks cover noise density,
clustering, gaps, unique banks and transparent borders.

Evidence, before assets/binaries, comparison image, intermediate artwork, native
logs, sanitizer binaries and final hashes are in `build/surface-noise-2026-12-26`.
Two invocation errors (directory supplied where an export filename was required)
are retained; corrected runs pass without code/assertion changes. The previous
sparse and Voronoi evidence remains historical and unchanged. See
`analysis/surface-noise-validation.json` for machine-readable results.

This is component/render validation, not a physical-display assessment, full-game
sanitizer run, multiplayer campaign replay or FPS claim. Four finite art banks
still repeat over sufficiently large distances.
