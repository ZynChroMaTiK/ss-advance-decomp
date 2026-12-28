# Shared floor/ceiling edge stains — 2026-12-26

Wall-contact stains now use clustered grain sampled directly from the current
full-stain artwork, at the same texel scale. Eight stored variants have irregular
depth, porous fading and circular open ends. Matching endpoint profiles retain
seamless joining between any banks. The generator reads only the main stain banks
from bundled defaults, so updating its edge output cannot feed back into itself.
Repeat generation after the bundled update is byte-identical.

Floor and ceiling share one native edge table (8,192 bytes instead of two tables
totaling 16,384). Their main stain/noise banks were already shared. Runtime edge
sampling, CPU exports and GPU-facing exports now select the same edge artwork.
Existing IDs 8/9 and floor/ceiling source names remain accepted. Within a layer,
the old floor target (8) wins over a conflicting ceiling target (9); a ceiling-only
target remains a valid shared replacement, and later layers still override earlier
ones. The graphics merge canonicalizes the alias; application binds both slots to
owned shared pixels. Even direct legacy image-slot overrides share selection.
No wire or save format, shader, texture dimension or material policy changed.

The two bundled edge exports and the two stock Heritage edge PNGs are identical.
Main stain/noise artwork, all water art, layouts and bank tables are byte-identical
to the rounded-corner pass. The other 3,835 archive members remain unchanged. The
Heritage builder now retains native edge defaults as it already did for ordinary
stains. No new procedural work occurs in the frame loop. Surface placement seeds,
shading, collinear/reversed/split-wall behavior, corner union, dynamic wall heights,
water exclusion, world extent and distance fading remain intact.

The initial generator let an unconnected far end affect the opposite port's
coverage; the existing exact-port assertion caught it. The original candidate and
failure are preserved in `first-pass`. Rounded end attenuation is now local to
that end, and all original joining assertions pass without relaxed limits.

New checks cover equal default edge exports; floor-only and ceiling-only direct
overrides on both surfaces; owned alias pointers; conflicting pairs; later-layer
ceiling overrides; and existing legacy 128-row edge expansion. Existing malformed
package/source validation remains active, including data from discarded aliases.
The source adapter continues validating both named sheets; native merge/application
implements sharing without changing old file layouts.

Evidence is in `build/surface-shared-edges-2026-12-26`, including before files/pack/
executable, generator input provenance, candidate diagnostics, exact native exports,
captures and `edge-comparison.png`. The preview shows the same joined bank sequence
at equal horizontal/vertical scale, plus native wall-contact captures. Earlier
reports remain historical. Final results appear in
`analysis/surface-shared-edges-validation.json`: Release main/no-Vulkan builds,
native and Vulkan surface matrices, adapter/legacy/rejection checks, Heritage
admission/rendering, and Linux surface/decal and graphics-override component
ASan/UBSan/leak checks. No physical-display, full-engine sanitizer, campaign replay
or FPS measurement is claimed.
