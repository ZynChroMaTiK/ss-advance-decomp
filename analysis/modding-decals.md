# Editable surface decals

The unified `.gro` graphics adapter accepts floor, ceiling and water decal PNGs.
Use **SSA > Import Original Assets > Floor, ceiling and water decals**, choosing
replacement mode for a graphics mod. The same import is available as
`--graphics-select decals`; `all` includes these sheets. These are native-port
assets, not graphics extracted from the original GBA ROM.

Open the installed archive directly in SLADE SSA, edit a PNG, save the entry and
archive, and restart the game. Enable the mod in **Options > Mods** and enable
**Surface decals** in **Graphics**. The mod does not force that setting on.
Source changes invalidate the existing content cache automatically.

## Sheets

Targets are keys in the existing `mod.json` `graphics` mapping, for example:

```json
"graphics": {
  "decal/water/ripples": "graphics/decal/water/ripples.png",
  "decal/stains-0": "graphics/decal/stains-0.png"
}
```

| Target | PNG size | Layout |
| --- | --- | --- |
| `decal/stains-0` through `stains-3` | 512 x 512 | 4 x 4 cells, each 128 x 128; four shared floor/ceiling variation banks |
| `decal/floor/edges`, `decal/ceiling/edges` | 256 x 256 | Four connection columns x eight variation rows; 64 x 32 tiles |
| `decal/water/glints` | 32 × 8 | Four 8 × 8 frames, left to right; playback grows then reverses |
| `decal/water/ripples` | 192 × 288 | Eight variant columns × twelve frame rows; 24 × 24 tiles |
| `decal/water/shore` | 1024 × 512 | Sixteen variant columns × thirty-two frame rows; 64 × 16 tiles |

There are no gutters. Stain cells are numbered row-major. Each bank contains
15 usable tiles and one mandatory empty padding cell. Floors and ceilings use
the same four banks, with independent placement and their own surface colors:

| Row | Column 1 | Column 2 | Column 3 | Column 4 |
| --- | --- | --- | --- | --- |
| 1 | 0 Empty | 1 Convex NW | 2 Convex NE | 3 Convex SE |
| 2 | 4 Convex SW | 5 Concave NW | 6 Concave NE | 7 Concave SE |
| 3 | 8 Concave SW | 9 North edge | 10 East edge | 11 South edge |
| 4 | 12 West edge | 13 Full | 14 Noise | 15 Empty padding |

Corner directions identify the outside turn (convex) or inward cutout (concave).
Edge directions identify the exposed side. Full tiles remain porous rather than
solid-colored. There are no isolated/small stains, narrow segments, thin corners
or T/cross junction pieces. Placement uses doubled cluster stamps, so occupied
strips are at least two cells wide; all eight corners can appear. Preserve matching
edge pixels between all four banks to avoid joins. Dry-edge columns are isolated, connected
left, connected right, connected both. Their top row meets the wall; their32-texel depth spans64 world units.
Stain silhouettes use a wider stippled shoulder for a softer fade into the surface. Water shore
tiles also meet the boundary at the top and animate outward. Keep horizontal
ports compatible between variants. PNGs cannot change animation speed or layout.

## Palette and transparency

Retain the imported indexed palette, image size and transparent index 0.
Dry sheets allow only indices 0 (clear) and 1 (surface shade). Water allows 0
(clear), 1 (white), 2 (lighter surface hue), and 3 (base surface color).
The blue palette shown in the editor is an ink legend: actual colors come from
the current surface's palette, including live level fades. Water ink 3 can cover
a reflected texel with the original water color; index 0 leaves it untouched.
This is a full pixel replacement, so transparency coverage can be edited.

## Runtime and compatibility

The source remains `ssa.mod` v1 in `.gro`. Compiled graphics with shared stains
use `SSAGFX03`; other decal-only graphics can use `SSAGFX02`. Both use record
kind5 and require `surface-decals-v1` alongside
`original-graphics-v1`. The native consumer verifies exact sizes/IDs, no subtargets,
allowed ink indices and both empty stain cells, independently of the source
compiler. Version-1 graphics without decals retain their existing bytes and
capabilities. Older game builds reject the new capability rather than silently
ignoring it. Required capabilities must match actual content exactly.

Older 896 x 896 (7 x 7) stain sheets remain readable in both saved sources and compiled
SSAGFX02 packages. Exact dimensions distinguish them from the new 512 x 512 sheets.
The compiler/native loader selects old cells0,9,23,16,5,46,45,43,39,31,27,21,13,47,48
in the new order and discards retired shapes. Every legacy pixel still undergoes
ink validation. Source conversion is in memory; saved PNGs are never overwritten.
Older game builds reject `SSAGFX03`, so they cannot silently apply shared sheets
only to floors. Version3 accepts compact shared IDs0..3, not legacy IDs4..7 or
896x896 grids; version2 remains readable through conversion. Reimporting decals into a fresh mod
produces the compact shared sheets; use those for new artwork.

The canonical targets are `decal/stains-0` through `decal/stains-3`. Legacy
`decal/floor/stains-N` and `decal/ceiling/stains-N` spellings still compile. If
multiple spellings supply the same bank, shared wins over floor, which wins over
ceiling. Validate every input, including shadowed aliases. Native record IDs0..3
supply both surfaces; IDs4..7 are legacy ceiling fallbacks used only if the
corresponding canonical bank is absent. The artwork is stored once per bank;
there is no separate ceiling texture or density adjustment. Legacy256x128 dry-edge
sheets also remain readable: source and native loading duplicate their rows into
the taller256x256 layout. New imports use32-row edge tiles at2 world units per
texel; the boundary index covers their full64-unit depth. Water-edge dimensions
and reach are unchanged.

Admitted sheets are copied into game-owned immutable storage before play, and
freed with that game. The process-owned default atlas is never modified. The GBA,
Software and Vulkan paths, including reflections, use the same samplers. Existing
world texel density, animation at 10 FPS,
water classification and graphics toggles remain unchanged. No arena simulation
or network protocol change. This adapter follows current standalone original
graphics-mod scope: it does not yet combine graphics replacements with custom
campaign packages or apply overrides in arenas.

Default sheet data ships as `backend/decal_defaults.bin.z`. It is native-exported
port artwork, contains no ROM, and participates in the compiler cache digest.
Regenerate it by running `ssa_decal_assets_check.exe build/decal-defaults.bin`
and zlib-compressing that output; `scripts/test-decal-graphics.py` verifies it
against the current native exporter. Both game and editor packaging include it.

## Heritage Graphics

Version 0.6.0 contains nine replacement sheets with AI-assisted artwork: one
shared floor/ceiling stain set with wider soft shoulders, broader boundary grime, sharper glints,
more detailed ripple rings and paired shoreline crests. Four shared stain banks use the compact 15-tile set with matching connection ports. The pack preserves
previous wall corrections and original font/background exclusions.

Artwork sources and exact prompts are under `assets/heritage-graphics/`.
Validation evidence: `decal-graphics-validation.json`,
`graphics-overrides-validation.json` and `heritage-graphics-validation.json`.
No complete campaign playthrough is claimed.
