# Original graphics mods

This guide documents the original-graphics replacement adapter within the
[unified `.gro` format](modding-formats.md). The overall format is intended for
additions, replacements and combinations across all modding content. The current
standalone-graphics restrictions below describe implementation limits, not the
long-term scope of `.gro`.

Unified in the current source build, 2026-10-26. Use one editable `.gro`
archive to replace original graphics without changing the ROM. This is an asset
replacement facility. The local [Heritage Graphics pack](../assets/heritage-graphics/README.md)
now provides new artwork through it: `mods/heritage-graphics.gro`, with 3,213
changed targets across every supported category. Version 0.2.0 preserves the
original fonts, green background, animated grid and NETRICSA frame, and revises
wall texture perimeters for repetition. Untouched asset imports alone
still do not constitute an enhancement pack.

## Create, edit and play

Sky extensions: `sky/egypt/upper` and `sky/rome/upper` are640x60 indexed PNGs
above the existing skies. Together with the60 visible original rows, these
double the sky artwork height without moving the horizon. Existing lower sky
targets retain their640x120 legacy sampling windows. Importing skies includes
both upper images; see [sky extensions](sky-extensions.md).

Floor, ceiling and water decal sheets are also replaceable through this same
graphics mapping. See [editable surface decals](modding-decals.md) for the
nine sheet layouts, semantic ink palettes and editor workflow.

1. In SLADE SSA, choose **SSA > New Mod > Original asset replacements**. Import
   all graphics, either/both wall families, world sprites, weapon/HUD sprites,
   skies or presentation artwork. These are image
   selections within the same format. Select your original
   European ROM, enter a mod ID, and choose a new or empty folder. Importing all
   images can take a few minutes. The folder is published only after validation.
2. Edit the PNGs under `graphics/`. Keep each image's indexed palette, dimensions
   and transparency. Do not run **Apply Edited Shared Palette** on this mod.
   Change its title in `mod.json` if desired.
3. Choose **Save Mod Archive** and save a `.gro` into the game's `mods/` folder.
   Open that archive directly in SLADE for subsequent image edits. Save the entry
   and then the outer archive. No nested runtime archive or manual build is needed.
4. Restart the game. **Loading mods** prepares the saved content; enable it in
   **Options > Mods**. Start an original campaign level to see world replacements.
   Menu artwork also changes when enabling/disabling the mod.
5. For an isolated test, run `play-mod.cmd "C:\Mods\MyGraphics.gro" --level 0`.
   Levels 0–5 use Egypt and 6–11 use Rome. The helper uses temporary profiles.

Equivalent import command:

```powershell
python editors/slade-ssa/backend/ssa_tool.py base-graphics-project C:\Mods\MyGraphics --name mygraphics --rom orig/SSA.gba
```

Add `--graphics-select walls`, `egypt`, `rome`, `actors`, `sprites`, `skies` or
`presentation` for a smaller import. The default `all` includes every supported
original graphics category.
All choices produce root `mod.json` with a `graphics` mapping; there is no
separate new texture-mod schema or loader.

## Import into an existing mod

Open a saved `.gro` or mod folder, then choose **SSA > Import Original Assets**.
Select artwork and the ROM, then choose how to use the import:

- **Editing references** (default): import PNGs and palette definitions, with
  provenance in `editor.originalAssets`. It leaves replacement declarations and
  campaign behavior unchanged. Reference images can be edited and referenced by
  appropriate content definitions as those assets are authored.
- **Replacement targets**: additionally register missing `graphics` mappings.
  Existing mappings and edited images are preserved. Campaign/gameplay packages
  currently reject this mode because mixed replacement playback remains pending;
  references can still be imported into them. Convert legacy texture manifests
  before adding new replacement categories.

New images go under `original/`. Existing untracked filenames receive a unique
suffix; previously imported or mapped images are reused without overwriting them.
Original palette imports also preserve existing definitions. The editor saves and
closes the mod, runs the import, then reopens it. The backend validates the staged
result and rechecks source content before publication. Folder imports use the
existing recovery journal; archive imports atomically replace the saved `.gro`.
Repeated unchanged imports do not rewrite the archive. Source count/size limits
still apply; choose a smaller category if the full import exceeds them.

```powershell
python editors/slade-ssa/backend/ssa_tool.py import-original-assets C:\Mods\MyMod.gro --rom orig/SSA.gba --graphics-select skies --import-mode references
```

The same command accepts a folder. Use `--import-mode replacements` to register
replacement targets. Available imports currently cover original graphics; the
single format's broader audio/gameplay scope remains independent of this importer.

## Existing texture mods

Existing `.gro`/`.ssaproj` texture sources with `overrides` remain readable.
Loading one now prepares the same `graphics` runtime kind as a new graphics mod.
Its original image validation, generated mips and explicit mip edits are retained.
The game never rewrites the installed source. Compiler changes invalidate the old
cache automatically. Already compiled legacy texture packages/previews retain
their original native consumer and identity for compatibility.

To make an old archive use the canonical editable manifest as well, choose
**SSA > Convert Legacy Texture Mod**, select the saved archive and ROM, then save
a new `.gro`. The converter preserves its ID/title and all declared wall targets,
including unchanged originals, and writes explicit mip PNGs. Keep only one copy
installed: the mod browser rejects duplicate mod IDs. The old source is preserved.
Original sprite/menu/other-chapter palettes are also registered so the converted
mod can be extended with those image categories; existing palette definitions
are preserved.

```powershell
python editors/slade-ssa/backend/ssa_tool.py convert-graphics C:\Mods\OldTextures.gro --rom orig/SSA.gba --output C:\Mods\Unified.gro
```

The converter also accepts an authoring folder. New mods use **Save Mod Archive**
and direct play; there is no separate texture-preview export step. The old
`base-texture-project` CLI name is an alias for a canonical single-family graphics
import. `compile-texture-overrides` remains only for existing legacy source trees.

`base-graphics-catalog orig/SSA.gba` prints target metadata. A fresh import has
no replacements yet: only images whose pixels differ from the originals are
compiled. An unchanged import reports **no changed original graphics** when
prepared for play. Imported original images are local editing references.

## Targets and image rules

The `graphics` object in root `mod.json` maps stable target names to PNG paths:

```json
"graphics": {
  "wall/egypt/000/0": "graphics/wall/egypt/000/0.png",
  "actor/004/0001": "graphics/actor/004/0001.png",
  "sprite/000": "graphics/sprite/000.png",
  "sky/egypt": "graphics/sky/egypt.png",
  "menu/01": "graphics/menu/01.png"
}
```

Use the keys produced by the importer; not every resource/frame number exists.
Remove a mapping to leave that target original. The current graphics adapter
requires a standalone replacement package:
no campaign dependencies, custom gameplay definitions or legacy `overrides`
in the same mod. Both wall families can instead be included in `graphics`.

| Target | Imported images | Meaning |
| --- | ---: | --- |
| `wall/{egypt,rome}/NNN/M` | 666 | Original wall textures, mip M = 0, 1 or 2 |
| `actor/RRR/FFFF` | 2,607 | Unique world actor images; one-based frame number |
| `sprite/NNN` | 311 | Weapon, HUD and other original hardware sprites |
| `sky/{egypt,rome}` | 2 | Original 640 × 120 sky sampling windows |
| `menu/00` | 1 | 256 × 128 scrolling background tile sheet |
| `menu/01` | 1 | 192 × 64 title logo |
| `menu/02` | 1 | 8 × 8 animated grid tile |
| `menu/03` | 1 | 72 × 48 NETRICSA frame tile sheet |
| `menu/04`, `menu/05` | 2 | 240 × 160 Egypt/Rome map-view backgrounds |
| `menu/06`, `menu/07` | 2 | Big/small font sheets, 256 × 128 and 128 × 64 |
| `netricsa/NN` | 23 | 64 × 64 dossier illustrations |
| `story/NN` | 8 | 128 × 128 original story panels |

Total: **3,625 original editable images**, plus **9 native decal sheets**.
This catalogue covers the original assets used
by these runtime consumers; it does not include unused boot splash pictures or
every PC-generated graphic such as procedural decals and additional Classic HUD
icons. It does not introduce larger sprite dimensions or high-resolution skins.

- Exact original 256-entry RGB555 palettes are required. Indexed PNGs must retain
  their palette order. Transparency is index 0 where the imported image is masked;
  RGB/RGBA conversion and partial alpha are not accepted.
- Actor images use Egypt's world palette for authoring, with the same pixel
  indices used under Rome's original palette in Rome levels. Review both families.
  Shared original image references are exported once; replacing that target
  updates all its aliases. Actor origins, collision and animation timing stay intact.
- **Mips are separate images.** Edit the relevant smaller wall/actor images too;
  the compiler does not invent artwork for them. Existing filtering settings apply.
- Hardware sprites are assembled from their original OAM pieces for editing.
  Keep artwork inside those pieces; conflicting reused tiles are rejected.
  Image bounds, pivots and part layout remain original.
- Fonts contain 126 glyphs in a 16-column, 8-row sheet. The final two cells stay
  blank; use indices 0–15 only. Original character maps, advance widths and palette
  banks remain unchanged. The small font also feeds Classic HUD notices.
- Skies keep the existing projection/stretch behavior. Make the left/right edges
  tile and keep uniform top/bottom rows if you want clean vertical edge extension.
- Palette flashes, game timing, audio, scripts and animation schedules are unaffected.

## Loading, conflicts and cache

All three renderers consume the replacement assets. Options > Mods shows load
order: Left/Right or each row's arrows moves a mod earlier/later. Enable several
packs together; the last enabled replacement of each individual target wins.
Non-overlapping artwork from earlier packs remains. Legacy texture packages use
the same ordering. Saved order/toggles are separate from source/cache identity.
Disabling a pack restores the next matching layer (or original). Menu changes
apply immediately; world artwork applies before the next level's first tick/draw,
including retries and campaign transitions.

Enable Heritage Graphics and Asterion Signal in either order. Campaign sources
without replacement graphics do not mask other packs. Only competing graphics
replacements use last-wins priority. Enabled graphics layers can replace shared
original actors/enemies, weapon/HUD sprites, shared presentation art and semantic
floor/ceiling/water decals. Custom maps retain their own walls, sky, palette,
static props, maps, music, scripts and story panels. Original wall/sky targets
are skipped there. Multiple campaigns remain separate selectable experiences;
ordering does not merge their maps or custom gameplay definitions. Multiplayer
arenas remain isolated. A modified original run still suppresses score/progress
writes. Cosmetic layers do not invalidate custom campaign completion identity.

The existing [source cache](modding-source-mods.md) hashes logical source contents,
compiler code and the pinned ROM on every load. Saving PNGs or `mod.json` creates
a new cache identity; ZIP timestamps/order alone do not. Invalid sources never
fall back to stale artwork. Missing/corrupt cache entries rebuild automatically.
Changes are picked up at next startup, not live while playing.

## Prepared/native format

The internal runtime package is flat `ssa.runtime-mod` v2, kind `graphics`, with
exact capability `original-graphics-v1`. It contains exactly `mod.json`,
`content/graphics.bin` and `content/preview.json`; normal modders edit `.gro` PNGs.
Existing v1 campaign/texture identities and consumers are unchanged.

`graphics.bin` starts with `SSAGFX01`, a little-endian u32 count, zero u32 and
32-byte pinned ROM SHA256. Each record is six u16 values (kind, target A, target B,
width, height, zero), a u32 payload size, and native-layout indexed pixels. Records
are strictly sorted by kind/A/B, with no duplicates, trailing bytes or unknown
targets. Maximum 4,096 records and 64 MiB. Kinds 0–4 are walls, actors, sprites,
skies and presentation respectively. Presentation IDs 0–7 are menu targets,
8–30 NETRICSA images and 31–38 story panels.

The native loader independently checks ROM identity, original dimensions, payload
lengths, canonical actor references, bounds and exact capability declarations.
It owns copied immutable records; application copies into level/UI-owned buffers
and resets the sprite cache. Mod bytes cannot address arbitrary ROM locations.

Validation: `scripts/test-graphics-overrides.py`, `ssa_graphics_overrides_check`
and `ssa_graphics_frontend_win32_check`. Evidence is recorded in
[graphics-overrides-validation.json](graphics-overrides-validation.json).
The current checks cover every imported target, malformed packages and sources,
cache invalidation, original-save preservation, startup/toggle/Clear Data behavior,
Classic pause fonts and rendering in Software, GBA and Vulkan. The authoring
suite also passes. These are focused checks, not a campaign playthrough
or a claim that enhanced artwork has been authored.
Consolidation checks additionally cover legacy/canonical equivalence, explicit
mip-only edits, immutable conversion sources, both chapters enabled together and
shared-graphics coexistence and ordered layers; see [unified-graphics-validation.json](unified-graphics-validation.json).
