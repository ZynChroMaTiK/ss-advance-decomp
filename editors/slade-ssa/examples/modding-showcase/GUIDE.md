# SSA modding mod guide

**Roadmap update, 2026-11-05:** the repository's
`analysis/modding-roadmap.md` records the user's 18 retained candidates and
33 scrapped proposals. Its scope supersedes the older planned-feature table in
this guide. That table is historical, not an active backlog; some features have
also since been implemented. Consult the current consumer guides for availability.
Existing example assets, schemas and working features are preserved.

Status: 2026-10-24. This kit documents implemented runtime features, editor-only
drafts and the remaining roadmap separately. Passing editor validation does not
prove that an asset can execute in the game. The map/campaign compiler and native
loader enforce the smaller runtime profiles.

## Open, edit and play

The playable showcase includes an original generated XM melody. Custom campaigns
play `music.level` by default, independent of the original-song Music Style.
Music definitions use an embedded `.xm`, `ft2-v1`, gain 0..4, `repeat`/`finish`,
and no cues. Other music slots and event cues are not implemented. Tracks share
the music volume control and leave sound effects independent.

The kit root contains `campaign/`, `patch/`, `draft-catalogue/`, `exports/`,
`linked.profile.json` and this documentation. With the optional ROM import it
also contains `original-egypt/`. Each authoring mod embeds these guides.

1. Launch the repository's `edit-ssa.cmd`. Choose **SSA > Open Mod File** and
   select `exports/showcase.gro` (or the installed copy in `mods/`). Edit and
   save that archive directly; no unpacking or export is needed. Alternatively,
   **Open Mod Folder** opens `campaign/`. **Import Mod ZIP** extracts an archive
   to an empty working directory for structural authoring operations.
2. Open a `maps/*.udmf` entry in SLADE's map editor using **Serious Sam Advance
   (SSA draft)**. Generated loose `resources/` files supply textures and palette.
3. Edit `images/*.png` in SLADE's integrated graphics editor and definitions in
   its text editor. Save changed entries, embedded maps and the outer archive.
   Adding assets, **Refresh Resources** and **Validate Mod** use a mod folder.
4. For folder authoring, use **Save Mod Archive** to save an editable `.gro`
   outside its source folder. Installed archives can stay in `mods/`: restart
   the game after saving, then choose **Single Player > Custom campaigns**.
   The game prepares saved changes automatically and reuses unchanged cache data.
5. From the repository root, play the supplied editable mod:

```powershell
./play-native.cmd --mod build/ssa-modding-showcase/exports/showcase.gro
```

Use `--campaign-new` to restart and `--campaign-save-dir PATH` for a separate
checkpoint directory. The checkpoint records entry into a map, not an arbitrary
mid-level position. Changes to bound package content create a new save identity.
Original campaign saves, scores and preferences are disabled in mod sessions.

### Walkthrough

| Map | What to try | Exit |
| --- | --- | --- |
| `gallery` | Walk through the decorative prop at (320,80), then into the solid prop at (400,176). Both use the same indexed sprite. | Enter the eastern sector, x > 512. |
| `terraces` | Walk east over a 16-unit floor step and under a lower ceiling. Compare upper and lower portal textures. | Enter the eastern sector. |
| `fences` | Walk east through the grid at x=256. Look through the blocked grid along y=256 into the north side enclosure. A prop is visible through it. | Continue east; the blocked enclosure is off the exit route. |

The third map combines objects and both fence collision modes. The first uses
map-preview/2, the second /1, and the third /3. The single campaign exercises
all three current compiled map profiles. No enemies, pickups or combat encounters
are authored in this demonstration.

## Implemented runtime features

### Campaigns and maps

A campaign contains 1..16 unique maps in linear order. `entryMap` must be the first.
Each map definition has one named exit to the next map, or `end` for the last.
Exactly one source sector carries the matching `user_ssa_exit`; it cannot contain
the player start. `inventoryCarry: true` carries inventory between maps; false
selects the reset policy. Chapters, branching, custom loadouts, campaign variables
and unlock rules are not implemented.

The editable map is plain SSA UDMF text in `maps/*.udmf`; its companion
`*.map.json` chooses the shared palette and one texture family. The compiler emits
WOD0 geometry, BSP/segments/subsectors, REJECT, blockmap and scene metadata.
Connected convex sectors, open portals, different floor/ceiling heights and solid
outer walls are supported. The original compressed archive formats are not
authoring or delivery formats.

Use integer geometry, one floor-relative player start, 48 units of start clearance,
full light level 255 and at least 128 units of sector height. Current compiler
limits are 16 sectors, 128 source vertices, 96 lines and 64 used textures. Coordinates
are -8192..8192 with a maximum 4096-unit span on either axis. BSP splitting is
bounded to 96 segments and 64 leaves. Floors are solid palette colors (`SSA008`, etc.),
not image textures. Do not use reserved floor indices 0/35/255 or ceiling index 0.
Sky, dynamic lights, slopes, moving geometry and original gameplay triggers are
outside the static profile. Validation errors must be fixed before export.

### Palette, textures and families

`definitions/palette/main.palette.json` owns 256 RGB555 colors. Every custom image
has the same ordered 256-entry palette; `palettes/main.pal` is its 512-byte
little-endian mirror. The examples deliberately use a simple grayscale palette.
Edit the palette through the SSA palette workflow so images and generated editor
resources stay synchronized. Never compact or reorder PNG indices implicitly.

`main.family.json` maps IDs to materials and gives them unambiguous, case-insensitive
1..8 character aliases: `SSAWALL` and `FENCE`. Assign aliases to map sides.
World textures are 32/64/128 pixels in each dimension, repeating on both axes,
at 2 world units per texel, without authored mips in the custom static profile.
Opaque images omit PNG `tRNS`; index 0 is an ordinary color in an opaque image.
One family and one shared world palette are used per custom map/campaign. This
does not replace the game's separate inherited HUD/weapon palette systems.

### Static sprite objects

`prop.sprite.json` references a masked PNG, one frame, one direction, a
bottom-center pivot and world size equal to twice its pixel size. Frames must
be 8..128 pixels per dimension, with even width. There are at most 16 instances
per map. Atlas rectangles are allowed within the shared-palette image.

`decoration.object.json` uses `collision: {"shape":"none"}`. `solid.object.json`
uses a cylinder of radius 16 and height 64. Runtime bounds are integer radius
1..32 and height 1..256. The entire sprite/collider must fit the sector, solid
objects must clear boundaries/start/other solids, and instances must lie strictly
inside one sector. Floor-relative and absolute elevations are supported.

Place type 100 in UDMF with a unique `user_ssa_id` and the object's asset ID in
`user_ssa_definition`. Source UDMF things are authoritative for this static profile;
leave companion `placements` empty. Props neither animate nor take damage and
are not platforms or hitscan cover. Do not infer collision from opaque pixels.

### Transparent fences

Assign `FENCE` to the middle texture on BOTH sides of a two-sided line. Its
material uses `opacity: {"mode":"masked","transparentIndex":0}`. The PNG's
index 0 is transparent; all other indices are opaque. Masked materials cannot
also serve as opaque outer/upper/lower walls. Leave both Y offsets zero; X offsets
are allowed. There are at most 16 fence lines per map.

A fence fills the shared portal opening (higher floor to lower ceiling). Enable
the line's Blocking property for a movement barrier or clear it to walk through.
Collision covers the whole opening, independent of the artwork's holes. Sight
and hitscan retain portal behavior; there is no per-texel bullet masking.
There are no partial-height, destructible, animated or translucent fences.

Software and Vulkan depth-test both masks and sprites. Original display uses a
native indexed world-rendering extension for fence maps. The unchanged GBA game
and recovered GBA rasterizer do not support this feature.

## Replacement and dependency examples

### Custom assets

`patch/mod.json` declares an exact dependency on `showcase` release `0.1.0` and
three whole-asset replacements: the wall material, prop sprite and solid object.
The patched object has a radius of 24. Replacement payload paths are resolved
relative to their owning package, never by filename search.

Pass `linked.profile.json` directly to the game's `--mod` option, or use
**Link Campaign Profile** for a development preview. Legacy `.ssamod` examples
are included for compatibility checks. This is build-time linking; it is not
runtime stacking. Dependencies must be exact and present. Ambiguous winners need
an explicit profile override. Cycles, implicit replacement chains and undeclared
overrides fail. The embedded content lock records package releases, selected
replacements and hashes. Keep the profile beside its package directories.
The patch is validated through the linked profile; standalone Validate Mod
and source packing currently reject dependency-bearing mods.

```powershell
./play-native.cmd --mod build/ssa-modding-showcase/linked.profile.json
```

### Original assets

The optional `original-egypt` mod imports original wall descriptors/palette
from your ROM and changes one wall to generated checkerboard artwork. Open its
`.gro`, paint indexed PNGs in SLADE and save the archive. Play that same file
using your ROM. Dimensions and palette must remain exact;
the compiler produces the original consumer's three mip levels.

```powershell
./play-native.cmd --mod build/ssa-modding-showcase/exports/original-egypt.gro --level 0
```

Egypt accepts levels 0..5; Rome accepts 6..11. To create a Rome mod, use **New
Original Texture Mod** and choose Rome in a separate mod. Do not combine
the families or their palettes. Original-wall mods run isolated single-level
sessions and cannot be combined with the custom campaign consumer. The source
mod contains local ROM extracts; the compiled export contains changed walls.
The ROM itself is never rewritten. Other original asset replacements (sprites,
music, screens, NETRICSA, weapons, sounds) still need runtime adapters.

## Draft catalogue and planned features

Open `exports/draft-catalogue.gro` to inspect valid editor definitions for
every asset kind. Its small XM melody, PCM WAV, text/image cutscene and NETRICSA
illustration are authored examples. They are not connected to the playable
campaign. See `ASSET-CATALOGUE.md` for every definition, its fields, status and
example path. No invented script opcodes or AI states are included: those
execution contracts are pending and the validator requires empty graphs.

| Area | Current state and remaining work |
| --- | --- |
| Tracker music | `.xm` 1.04 FT2 structural validation and music/cue metadata; Custom campaign level playback, loop/gain and music volume are supported; event cues and original-music replacement remain pending. XM is authored tracker content, not a byte-identical original music stream. |
| Sound/voice | PCM WAV structural validation; playback integration, emitters, zones, voice/subtitle synchronization and original-sound replacement pending. |
| Cutscenes | Text/image timed panels, shared palette, skip/replay fields and music/voice references in draft JSON; chapter/level entry playback pending. These replace the previously requested text/image introductions. |
| NETRICSA | Level title, description, strategy, tactics, illustrations, objectives/statistics and dossier definitions; runtime screens/discovery/bindings pending. |
| Sprite animation | Frame atlases, direction counts and timed animation definitions; animated runtime actors, effects and animation events pending. |
| Objects/collision | Static none/cylinder implemented. Boxes/oriented boxes, destructibility, interaction, drops, platforms and scripted object events pending. |
| Gameplay | Pickups, enemies, weapons, projectiles, loadouts, effects, scripts, triggers, movers, objectives, secrets and hazards have draft definitions. Custom execution/AI contracts and runtime adapters pending. |
| World presentation | Sky, palette effects, textured planes, glass/blending, scrolling/animated materials and dynamic lighting pending. |
| UI/localization | Font atlas, UI, locale and subtitle definitions; custom HUD/menu/text binding and font rendering pending. |
| Cameras | Camera keyframes/interpolation draft; scripted camera playback pending. |
| Campaign expansion | Branching exits, chapters, cutscene hooks, persistent variables, unlocks and mid-level saves pending. |
| Distribution | Directory runtime loading, installed-mod browser, runtime stacking, migration and generalized original asset registry pending. |
| Multiplayer | Custom arena/co-op maps, mod negotiation and synchronized custom gameplay pending. Original arena protocol is unchanged. |

The toolkit is SLADE SSA for map/resource/image/JSON editing and packaging. XM
composition still requires a tracker that exports the admitted FT2 XM profile;
no tracker sequencer has been added to SLADE. Other preview capabilities do not imply runtime support. Audio waveform editing remains an external workflow.

## Files and formats

| File | Contract |
| --- | --- |
| Authoring `mod.json` | `ssa.mod` version 1; registry, release, dependencies, overrides and editor metadata. |
| `*.gro` | Editable source ZIP with root `mod.json`, definitions, payloads, schemas and docs. No immutable checksum index. Both SLADE and the game load this file; the game prepares a disposable runtime cache. |
| `*.profile.json` | `ssa.build-profile` version 1; selected source directories/archives, campaign ID and conflict selections. |
| `*.ssamod` | Legacy/developer runtime export: flat v2 contains root `mod.json` and `content/` files; v1 uses nested `content.zip`. Stored entries, pinned ROM/payload hashes, exact capabilities. Use `.gro` for editable mods. |
| `*.zip` | Container only: source UDMF, generated editor resources or a versioned development preview, depending on its contents. The suffix alone does not identify the contract. |
| `*.wod`, `scene.bin` | Generated WOD0 geometry and versioned host scene data. Do not hand-edit; compiler binds the WOD hash. |
| `*.json` | UTF-8 definitions, schema version and namespaced IDs. See generated schemas and catalogue. Unknown fields outside `editor` are rejected. |
| `*.png` | PNG color type 3, bit depth 8, non-interlaced, exactly 256 ordered RGB555-expanded PLTE entries. Optional index-0-only binary transparency. No RGB/RGBA, APNG, compact palette or partial alpha. |
| `*.pal` | 256 little-endian RGB555 values; 512 bytes. |
| `*.xm` | XM 1.04, FT2 profile; 1..32 channels, 1..256 patterns/orders, up to 128 instruments and 16 mono 8/16-bit PCM samples per instrument. No extensions/external samples. Custom campaign level playback is supported. |
| `*.wav` | RIFF WAVE signed 16-bit PCM; editor accepts 8,000..192,000 Hz, mono/stereo. Positional sound must be mono; final engine rate profile pending. |

Opaque palette index 0 and masked index 0 are different cases. PNG alpha policy
must agree with the material. Palette entries expand with `(c5 << 3) | (c5 >> 2)`.
TGA/BMP are not canonical mod bitmap payloads. Independent RGB textures, mixed
Egypt/Rome sets and independent material palettes are excluded from this kit.

Runtime campaign capabilities are `indexed-world-v1`, `static-maps-v1`,
`linear-campaign-v1`, plus `static-sprites-v1` and `masked-portals-v1` exactly when
used. Original-wall packages use only `original-walls-v1`. The exporter computes
the set; adding a capability cannot enable an unimplemented feature.

Runtime packages are bounded to 65 MiB, with a 4 KiB manifest and content limits
of 64 MiB (campaign) or 8 MiB (walls). ZIP64, encryption, descriptors, extra files,
links, ambiguous paths and trailing data are rejected. A content identity is an
integrity/checkpoint mechanism, not a signature. Source docs and schemas stay in
`.gro`; the runtime export contains compiled content only.

## Validation and extension workflow

Run Validate Mod first, then compile/export the intended consumer. General
authoring validation intentionally reports `runtimeReady: false`; some warnings
refer to broader draft integration even when a narrow static feature is supported.
Successful export and native admission are the checks for that narrow profile.

Use stable IDs such as `showcase:object/solid`, package-relative paths with `/`,
exact filename case and new semantic releases when distributing changes. Keep
generated resources separate from canonical image/definition edits. Source packs
retain docs and schemas; export outside source directories to avoid recursion.

The generator writes `validation.json` for draft validation, source-pack roundtrip,
runtime export reproducibility and capability checks. Any additional native smoke
results are in `native-validation.json` when present. Smoke checks verify loading
and rendering; they do not claim a manual playthrough or pending feature support.

For the implementation contracts consult repository `analysis/modding-map-preview.md`,
`modding-campaign-preview.md`, `modding-package-resolution.md`,
`modding-runtime-packages.md`, `modding-static-sprites.md`,
`modding-masked-portals.md` and `modding-texture-overrides.md`.
The broader `modding-formats.md` is a design document with historical proposals;
the concrete consumer contracts and current code take precedence.
