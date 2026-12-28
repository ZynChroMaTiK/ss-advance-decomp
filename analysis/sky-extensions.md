# Taller original and Heritage skies

The Egypt and Rome backgrounds now have60 new rows above their existing60
visible rows. This doubles the actual artwork height without scaling the old
image or moving its horizon. At level aim the original image still occupies
the upper three quarters of the display; looking up reveals the addition.
The outermost rows still extend vertically and horizontal sampling still wraps
at640 pixels. Background framing remains independent of world FOV.

The original120-row ROM sampling windows overlap and contain data beyond each
visible sky. `SsaSkyAssets.pixels` and recovered A98C retain these windows
unchanged. New indexed artwork lives in a separate60-row upper bank. Software
and Vulkan share its row sampling, including their reflected views. GBA's fixed,
level camera uses only the lower60-row bank at its original scale, including
custom-map shared rendering and indexed reflections. It never fits the upper
extension into the Original viewport; below the lower bank it repeats row59.
Custom campaign sky artwork is unchanged and does not inherit these additions.

## Editable replacements

The existing `sky/egypt` and `sky/rome` PNGs remain640x120 for compatibility.
New `sky/egypt/upper` and `sky/rome/upper` targets are640x60, using the same
chapter palettes. Edit them directly inside the `.gro`. Both are included when
importing skies in SLADE. The graphics consumer bounds kind3's subtarget to0
(legacy window) or1 (upper bank), with exact dimensions and payload lengths.
No new executable mod data or validation bypass is introduced.

A lower-only legacy sky keeps its prior top-edge fill. An upper target enables
the addition; it may also be replaced independently. Normal ordered per-target
mod precedence applies. Compiler/cache fingerprints include the bundled upper
asset, so old prepared content is invalidated automatically.

Heritage Graphics0.8.0 includes both new upper targets. Its existing lower sky
PNGs and all other graphics are unchanged from0.7.0. There are now3,636 supported
targets,3,574 in Heritage, and3,325 with changed pixels.

## Artwork and checks

The built-in imagegen tool supplied four upper-sky paintings. Inputs, outputs,
indexed PNGs, previews and prompts are in `assets/sky-extensions/`. Preparation
uses `scripts/build-sky-extensions.py`: crop/resize, boundary compositing and
original-palette conversion, then shared native RLE/editor compressed assets.
The ROM is never edited. `scripts/build-heritage-graphics.py build` installs the
updated editable pack.

Focused checks cover negative/top/bottom row clamping at two resolutions,
unchanged FOV framing, the original GBA sampling windows, software/Vulkan
comparisons, reflected backgrounds, native replacement validation and the mod
browser in all three renderers. No campaign playthrough was performed. The
historical full free-look test has an unrelated input-sensitivity assumption;
the registered sky target runs its rendering/depth checks independently.

Heritage0.9.0 correction: Egypt now comes from a single newly authored120-row
panorama, with only its outermost top/bottom rows flattened for extrusion.
The join between rows59/60 is left intact; the old boundary-row blend was
responsible for a visible horizontal cloud stripe. Original skies and the
Heritage Rome sky are unchanged. See `assets/heritage-graphics/egypt-sky-preview.png`.

Original framing correction (2026-10-26): the recovered plane renderer already
used the lower bank. Shared custom-map and reflection paths now explicitly use
Original sky coordinates too:120 source columns across the indexed viewport,
one source row per indexed world row, lower rows0..59 only. Native pitch/FOV
framing and upper-bank sampling are unchanged. The camera flag belongs to the
draw context, so selecting Original does not mutate either sky asset bank.
Checks cover exact synthetic stripe positions, upper-bank and FOV independence,
unchanged recovered sampling, indexed reflection independence from upper art,
and Software/Vulkan comparison. See original-sky-framing-validation.json.

Heritage0.11.0 composition correction (2026-10-26): both chapters are redetailed
from the original combined lower/upper panoramas in a fixed square edit atlas.
The Egyptian pyramid/obelisk heights and Roman landscape/tree placements follow
the references. Both bank pairs derive from adjacent rows of one painting;
Rome's upper sky no longer uses a dark-blue tint or a separate seam blend.
Only the four sky targets change relative to0.10.0. Original engine artwork and
renderer framing stay unchanged. See assets/heritage-graphics/sky-layout-comparison.png
and analysis/heritage-art-validation.json for indexed previews and landmark checks.
