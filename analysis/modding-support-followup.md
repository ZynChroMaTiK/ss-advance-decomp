# Modding implementation follow-up

Date: 2026-10-24. This follows the [implementation audit](modding-support-audit.md)
and the user's direction to use SSA ZIP containers and remove unrelated SLADE
features. It records the first implementation stage, not completion of the full
modding roadmap.

## Implemented

- Authoring exports preserve source payloads and reserve `authoring-index.json`.
  ZIP construction verifies every entry's bytes. Imports verify membership,
  hashes, paths, duplicate/case-colliding names, file types and expansion limits
  before publishing a restored project. Invalid archives leave the destination
  unpublished. Authoring packages remain `.ssaproj`; runtime `.ssamod` export is
  still rejected explicitly.
- Palette migration prebuilds images, palette JSON and every family resource
  ZIP. It creates an indexed backup before committing. A write failure restores
  original files. The persistent recovery journal blocks further backend
  mutations after an interrupted commit; the SSA menu exposes recovery for a
  closed project. The existing backup must be moved before a later migration.
- Each family has an isolated resource ZIP, so aliases may repeat across
  families. **Choose Map Texture Resources** activates the resources for the selected
  map's family. All families still share the project palette, and each map still
  validates against exactly one family. Selecting resources does not change a
  map's declared family implicitly.
- Reproduced invalid inputs now fail: bad manifest versions/capabilities,
  unresolved dependencies/overrides, missing campaign maps and animation frames,
  negative collision sizes/timing, invalid font bounds, missing panel/NETRICSA
  artwork, missing vertex coordinates, bad floor proxies, unresolved map triggers,
  wrong-case mip paths, contradictory transparency metadata and stereo positioned
  sounds. Malformed PNG deflate, non-string formats and oversized JSON integers
  return diagnostics. Generated schemas now reflect the added integer, enum,
  material, sound and panel constraints.
- Dependency and override resolution are not implemented; nonempty declarations
  now fail instead of passing with a generic warning. Full nested gameplay
  schemas and capability admission are still unfinished. Validation continues
  to return `runtimeReady: false`.

## SSA-only editor workflow

The archive manager opens ZIP and project folders, and creates only ZIP archives.
WAD, PAK, GRP and other games' archive factories are inaccessible through it.
Editable maps now use plain `maps/<name>.udmf` files, supported directly by native
map detection, opening and saving. Older ordered map ZIPs remain readable. The
original WOD0 geometry target is unchanged. The application's own resource package
is `ssa-editor.zip`; mod editor resources are loose files under `resources/`,
loaded through an in-memory resource view without creating a nested archive.

Unrelated archive creation, TEXTUREx/PNAMES tools, Doom sound conversions,
ACS/DECOHack/script actions, external Doom launchers, map conversion, Doom
special/tag editors and node-builder execution are removed or blocked. Menus,
toolbars and action dispatch share a feature policy. Other game/port configs,
script catalogues and built-in game palettes are omitted from the shipped
resource ZIP. SSA map editing, indexed painting, palette editing, useful resource
operations, JSON editing, image manipulation and map inspection remain.

The unused script panel and related preferences were removed, rather than merely
hiding its menu. The normal map-window integration test exposed its hard-coded
ACS language dependency after removing unrelated language resources; removing
the panel fixes that failure. JSON language support remains packaged.

The upstream tree still contains shared and unused implementation code. In
particular, its existing in-memory map writer uses a temporary WAD object while
serializing UDMF entries; no WAD file is produced by the SSA map workflow. This
change does not claim a wholesale deletion of every legacy source file or a
complete review of every upstream subdialog and keyboard binding.

Draft projects containing `.wad` map sources are not accepted by the new
validator. No user project or original asset was automatically rewritten. New
projects use ZIP sources. The main launcher remains `edit-ssa.cmd`; command-line
opening of an SSA project directory also loads its generated resources.

## Verification

The [validation report](slade-ssa-validation.json) records the actual Windows
Release executable/resource hashes and results. The backend suite contains 35
tests, including new archive closure/import, failure rollback/recovery, family
isolation and malformed-input regressions. The native tests exercise indexed PNG
save/load, the Python bridge, direct ZIP map round trips, rejection of legacy WAD
opening, the action policy, and the normal map-window open/Save path followed by
backend validation. These are automated tests, not a manual authoring session.

The [audit probe follow-up](modding-support-followup.json) preserves observations
after fixes. The original audit JSON is retained as historical evidence. The
probe with the old name `failed_palette_migration_mutates_project` now succeeds
because its cross-family alias collision is valid; explicit preflight and
injected-write failure regressions separately verify rollback behavior.

Audit disposition: A01/A02/A03/A06/A07/A08/A09 reproduced defects fixed; A04/A05
reproduced fixtures fixed, with full nested schema, topology/compiler and runtime
validation still open. Do not infer full contract coverage from fixture closure.

## Still required in the recommended order

Complete the manifest/material/map schema and native asset-provider contract,
then implement the WOD0 compiler and load a custom room in the actual game.
Follow with a two-map campaign and validated original-asset replacement.
Custom sprite actors/colliders, masked fences, XM/WAV playback, cutscenes,
NETRICSA, extended gameplay, UI/localization, persistence and multiplayer content
identity remain later runtime work. The game still loads its existing ROM
resources; no native gameplay, renderer, network protocol or ROM bytes were
changed in this stage.
