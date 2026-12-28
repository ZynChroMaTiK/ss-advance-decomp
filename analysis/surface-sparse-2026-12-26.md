# Sparse, corner-matched surface stains

This completes the user's follow-up to the initial Voronoi layout: the outer
shapes were acceptable, but large regions still repeated the same interior
tiles. The final layout uses smaller, sparser patches and chooses existing
artwork pieces from the field at each tile's four corners.

The initial Voronoi pass is preserved in `surface-voronoi-2026-12-26.md` and its
dated evidence. It retained doubled square cells and the old density; those
choices are superseded here.

## Final behavior

- 128 seeded weighted sites produce the placement field at tile vertices. The
  wet-vertex targets are 20% for floors and 16% for ceilings. Actual authored
  ink coverage differs from these geometric targets.
- Tile selection uses the four shared vertex values, so the existing corner,
  edge and interior artwork follows the sampled boundary directly. Neighboring
  tiles share corner values and exact edge pixels; doubled blocks are removed.
- The two diagonal saddle cases missing from the authored sheet are resolved
  by clearing one wet vertex. A deduplicated bounded queue revisits its four
  incident tiles. Each repair removes a vertex, so it terminates without
  introducing new artwork or unsupported topology.
- Variant selection prefers a different artwork bank when an adjacent tile
  uses the same shape. It considers both wrapping edges. Stored tile IDs and
  four-bank variation values remain compatible with every existing sampler.

Across all 16 seeds and both surfaces, full interior tiles drop from 42,284 to
13,305 (about 69%). Median connected patch size falls from 96 to 16 tiles; the
mean falls from 490.93 to 30.22 tiles. Identical adjacent shape-and-bank pairs
drop from 20,805 to zero in these layouts. These are measured layout statistics,
not a claim that the finite artwork library can never repeat elsewhere.

Final wet vertices range from 19.87–20.00% on floors and 15.80–16.04% on ceilings
after saddle repair. Mean actual default-art ink coverage is 16.25% and 13.34%,
respectively, including sparse noise tiles. Partial tiles account for the
difference between geometric coverage, occupied tiles and visible ink.

## Compatibility and cost

All changes happen at decal initialization. The frame samplers, Vulkan shader
and upload formats, atlas art, palettes, liquid classification, world anchoring
and 64x64 wrapping extent remain unchanged. There is no additional retained
per-level storage or per-pixel calculation. Existing mods use the same matching
pieces and bank selection; neither bundled nor installed artwork was rewritten.

The default and installed Heritage sheets pass exact border comparisons for
every placed tile, every level seed and both surfaces. The exported sheets are
byte-identical to the earlier pass. Default atlas and Heritage full-tile banks
have distinct interiors; adjacent choices now take advantage of those variants.

Six alternating paired local timing runs, 256 warm initializations each, measure
1.965 ms for the initial Voronoi layout and 6.851 ms for this denser field
sampling and matching pass. This is decal preparation once per level, not frame
time or complete level loading. These runs were collected later than the first
pass's timings; compare pairs within their own run set, not across reports.

## Validation and evidence

Main and no-Vulkan builds succeed. Each native surface suite passes 47,755,946
assertions over 61 draws. All 16 seeds pass deterministic layout, density,
shared-corner, port, artwork diversity, repeat-spacing and input validation.
Density assertions now express the deliberately sparser targets; all existing
pixel-join, wrapping, renderer-state and sampling assertions remain.

No-Vulkan tables, exported sheets and surface captures match the main build
exactly. The Vulkan/software suite passes 15,406,761 checks over 34 draws and
18 sprite-order cases with zero validation errors, using its unchanged raster
comparison tolerances. See `surface-sparse-validation.json` for final component
sanitizer status and file hashes.

Evidence is in `build/surface-sparse-2026-12-26/`: before files, actual sampled
placement comparison, exports, captures, all-level metrics, Heritage edge
checks, build/test logs and paired initialization timings. The earlier Voronoi
evidence and sanitizer binaries are retained separately. This is focused
rendering/component validation, not physical display/LAN/listening, a full
campaign run, a full-engine sanitizer result or a new FPS claim.
