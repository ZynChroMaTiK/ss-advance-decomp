# One dry-stain artwork set — 2026-12-26

The user's request to remove the other variants supersedes the earlier four stain/eight edge variant counts. Keep bank zero for every shape: **13 stain shapes plus one noise tile**, and **four edge connection states**, for **18 unique usable dry tiles** shared by floors and ceilings.

The retained pixels, empty/padding cells, Voronoi shape placement, water/lava artwork and world anchoring are unchanged. Native stain atlas/threshold storage now has one bank; the edge bitset is 1,024 bytes rather than 8,192. Placement no longer chooses an artwork bank. CPU and Vulkan use the same edge set, and Vulkan uploads the shared dry sheets once.

Existing mod IDs and sheet dimensions remain readable. Old main sheets alias one retained sheet; within a layer the lowest stain ID wins, and a later layer can replace it through a legacy ID. All records still pass original loader validation. Old edge rows alias their first connection set after legacy depth conversion. Regression fixtures cover conflicting/unsorted main IDs, later legacy overrides, shared owned pointers and discarded edge rows. Bundled defaults and installed Heritage art contain aliases, not additional unique variants. Five archive members change; 3832 are unchanged.

Validation: main and no-Vulkan games/checkers built; native surface fixture passes 19,393,345 checks and 61 draws. Vulkan comparison passes 15,406,761 checks and 34 draws, with zero validation errors (existing raster tolerances retained). Windows/no-Vulkan/Linux surface exports and captures match exactly. Surface and graphics-override component ASan/UBSan/leak checks, native Heritage rendering and the malformed/legacy package adapter checks pass. Installed Heritage and Karnak caches are prepared. This is component validation, not a new FPS or full-engine sanitizer claim.

Evidence and before copies: `build/surface-single-variant-2026-12-26/`. Native exported tile preview: `retained-tiles.png`. Prior dated surface reports remain historical and unchanged. Detailed results: `analysis/surface-single-variant-validation.json`.
