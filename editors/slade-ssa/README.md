# SLADE SSA

See the [December level review and migration guide](../../analysis/level-feature-review.md)
before opening an older project. Seven features have been retired.

The [selected modding roadmap](../../analysis/modding-roadmap.md), updated
2026-11-05, retains 18 candidates and scraps 33 future proposals. Existing working
features remain supported. Older broad design documents and the 35 draft template
types do not override this selection or imply an implementation commitment.

Dedicated asset editors are now delivered for the supported contracts. All 16
stages of the [workflow gate](../../analysis/editor-workflow-coverage.md) pass,
including real controls, blank-definition creation, combined edits, source
round trips and native exports. The roadmap is at **16 of 18** delivered, including
the bounded original-map importer, live artwork reload and multiplayer mod content
agreement. Custom arenas remain partial and co-op is still pending.

**SSA > Arena Settings...**, **Compile Arena Preview...** and **Play Arena...**
work with saved folders/GRO. Settings expose start/pad counts and the four original
item schedules; Play starts solo practice and holds editing until the game exits.
Existing asset inspectors validate affected arenas before saving. See the
[arena editor guide](../../analysis/arena-settings.md). **Export Arena Mod...**
also exports a selected arena as a flat runtime `.ssamod` for explicit Host/Join;
see [arena delivery](../../analysis/arena-runtime-packages.md). Native catalogue
discovery is available; multiplayer arena selection/launch controls remain
unfinished. See [discovery scope](../../analysis/arena-discovery.md).

**SSA > Import Original Map...** imports any of the 16 supported-ROM maps into
an absent folder. Choose an original-sector draft or a map preview adaptation.
The adaptation converts original geometry to indexed sectors, creates editable supported
enemy/pickup placements and must compile before publication. Original indexed
walls and the single family palette stay intact. Read `IMPORT-README.txt` and
`import/original-map.json`: doors remain open, and original scripts, hazards,
controls and progression are not automatically reproduced. The report records
all adaptations, omitted records and the explicit original map-1 side repair.
See the [importer guide](../../analysis/original-map-import.md).

Command line: `python ssa_tool.py import-original-map NEW_FOLDER --name mymod
--rom SSA.gba --original-map 0 --map-conversion adapted` (indices 0..15). Omitting
`--map-conversion` retains the geometry-draft behavior. Use Compile Map Preview
to test an adaptation. Author its exit and campaign before Play Mod or campaign
export. Both modes round-trip through editable GRO; original archive editing
is not added to the editor.

The archive extension is now `.gro` (formerly `.ssm`). Existing `.ssm` files
remain readable and can be renamed directly: both contain the same editable ZIP
with root `mod.json` (`ssa.mod`). New editor saves and examples use `.gro`.
This does not make unrelated Serious Engine `.gro` archives compatible.

**One editable `.gro` format serves all modding purposes.** The intended format
supports additions, replacements and their combinations in one mod, including
assets, maps/campaigns, gameplay definitions and presentation. All use root
`mod.json` (`ssa.mod`) and the same editor/save/play workflow. **New Mod** offers
starting templates; **Import Original Assets** extends an existing mod.

Campaigns and original graphics can now share one editable mod and a compiled v2
campaign package, while retaining independent native admission for each part.
Original XM soundtrack
replacements, music/event sounds, original sound replacements and ambient
emitters bound to existing map events are implemented. Audio uses registered
definitions and JSON bindings with dedicated audio-binding inspectors. See
[implementation details and remaining work](../../analysis/modding-implementation.md).
Source preparation now reuses per-asset map, material, artwork, sprite, presentation
and audio work. Owned prepared-package cleanup now protects running readers;
bounded current-map artwork reload is delivered. Scenery has a dedicated timeline and pivot editor.

Development variant of SLADE 3.2.12 for Serious Sam Advance authoring.
Upstream is pinned in [slade-ssa.lock.json](../../tools/slade-ssa.lock.json).
This is a real source modification to SLADE, with an integrated Python backend.
It is **not yet the complete modding toolkit** and does not claim the draft
content contract is frozen. **Save Mod Archive** creates an editable `.gro`
for both SLADE and the game's `--mod` loader. Static campaigns and original
graphics replacements (walls, sprites, skies and presentation art) are supported. See the
[source and cache workflow](../../analysis/modding-source-mods.md).
A bounded **Compile Map Preview** path now compiles and runs connected
sectors with portals and height changes. **Compile Campaign Preview** adds linear
campaigns and separate map-entry checkpoints. Custom static sprite objects now
support optional cylindrical movement collision through the same compiler and
export paths; see [sprite authoring and limits](../../analysis/modding-static-sprites.md).
Large sector-tree maps can use the bounded [wide-coordinate profile](../../analysis/wide-custom-maps.md)
to keep a continuous layout within±32000 units, with larger rectangular textures
and static sprites. This remains the same editable GRO workflow.
[Masked portal walls](../../analysis/modding-masked-portals.md) now add
transparent fences with optional movement blocking through existing side-texture
and line-property controls. Additional runtime asset types remain pending.
**Link Campaign Profile** resolves selected source packages and declared
custom-asset overrides into playable campaign previews with content locks.
The **Original asset replacements** template in **New Mod** imports original artwork
into the same editable `.gro` format. Old texture sources load through this graphics
compiler; **Convert Legacy Texture Mod** optionally saves a canonical source copy.
See the [workflow and contract](../../analysis/modding-original-graphics.md).

The [implementation audit](../../analysis/modding-support-audit.md) records the
initial findings. The [follow-up](../../analysis/modding-support-followup.md)
records fixes, the SSA-only ZIP workflow and remaining runtime work.
The [second audit](../../analysis/modding-current-audit.md) and
[repair report](../../analysis/modding-audit-repairs.md) cover the subsequent
data-protection, recovery, schema and editor-restriction changes.

## Replace original graphics

Choose **SSA > New Mod > Original asset replacements** for a replacement starter.
The **Basic workspace** template creates the usual palette/material workspace for
new content. Both save as `.gro`.

Choose all 3,625 images, either/both wall families, world sprites, weapon/HUD
sprites, skies, or presentation artwork. The complete
selection covers both wall families and their mips,
world actors, weapon/HUD sprites, skies, menus/fonts, NETRICSA and story panels.
Choose your ROM, a mod ID and an empty folder. Edit indexed PNGs, save a `.gro`
in `mods/`, restart the game and enable it in **Options > Mods**. Subsequent
edits can be saved directly inside the archive. Only changed images compile.
Original dimensions, palettes, sprite parts and font metrics must stay intact;
mip images need separate edits. This imports editing references, not enhanced
artwork. See [the graphics mod guide](../../analysis/modding-original-graphics.md).

For an existing mod, open its folder or saved `.gro`, then choose **Import Original
Assets**. **Editing references** adds PNGs and original palette definitions without
registering replacements; it works in campaign mods. **Replacement targets** also
registers the imported images for original-content replacement, subject to current
runtime combination limits. Existing images and target mappings are preserved.
Repeated imports retain edits. The editor saves/closes the mod for the operation
and reopens it afterward. Archive changes publish atomically; folder changes use
the recoverable transaction mechanism. No manual unpack/repack is needed for this
import. Other structural authoring commands still require a mod folder.

## Build and launch on Windows

Requires Visual Studio 2022 C++ Build Tools with CMake, Git and Python 3.10+.
The first build obtains the pinned SLADE/vcpkg sources and builds dependencies.
PowerShell 7 on PATH allows vcpkg to use an existing installation; otherwise
vcpkg downloads its tools. The backend uses Python's standard library only.

```powershell
./scripts/build-slade-ssa.ps1
./scripts/launch-slade-ssa.ps1
```

After building, `edit-ssa.cmd` also launches the editor from the repository root.
Both launchers refresh the generated Python backend, data and schemas from the
repository before opening the editor. Unchanged files keep their timestamps;
changed modules have their generated bytecode invalidated. This does not rebuild
the executable or resource archive. To refresh without opening a window, run:

```powershell
python editors/slade-ssa/package.py --backend-only
```

The executable is `build/slade-ssa/bin/Release/SLADE-SSA.exe`. It uses a separate
application profile and IPC name from ordinary SLADE. Upstream update checks
are off by default. No ROM is downloaded, included or modified.

`setup-slade-ssa.ps1` applies the tracked patch and overlays to the pinned
checkout. It rejects an incompatible checkout or conflicting overlay files
instead of resetting edits. Modify files under `overlay/`, then deliberately
synchronize your development checkout when changing an existing overlay.

## Current workflow

Custom campaigns now play authored XM music automatically. Assign a music ID to
each map's `music.level`; use an `ssa.music` definition with an embedded XM,
`ft2-v1`, gain 0..4 and repeat/finish looping. See
[XM music](../../analysis/xm-music.md) for runtime limits and validation.

For the shortest edit/test loop, save in SLADE and run
`play-mod.cmd "path\to\mod"` from the game repository. It selects a sole
campaign, prepares changed source into a persistent disposable cache, and launches
a fresh isolated test session. It also accepts `.gro`, a linked profile or legacy
`.ssaproj`. **Save Mod Archive** creates the editable `.gro` you can keep/share.
The game also loads it directly with `--mod`. There is no manual build/export
step between saving existing content and playing it. [Details](../../analysis/modding-source-mods.md).

After saving compatible current-map artwork, press **F5** in the game. Walls,
fences, material frames, scenery and authored skies reload in place. The single
palette, geometry, image layouts/pivots and animation timing must stay unchanged.
Audio, campaign/story changes and original replacements require restarting Play
Mod or the game. For standalone compiled previews, export again to the same ZIP;
F5 reloads compatible art, while Ctrl+F5 explicitly restarts for structural edits.
Invalid/incompatible F5 updates preserve the running world. Unsaved SLADE buffers
are not read. [Reload contract](../../analysis/live-mod-reload.md).

For a documented starting point, generate the [modding showcase](examples/modding-showcase/README.md).
It includes a three-map campaign, static objects and fences, linked custom-asset
replacements, optional original walls, and a separate catalogue documenting all
35 editor definition types with examples and runtime support status.

1. **SSA > New Mod > Basic workspace** creates an authoring directory with a package registry,
   shared RGB555 palette, wall material, image and generated map resources.
2. **SSA > New Map** creates a plain `maps/<name>.udmf` starter room and companion map definition.
   Open the map in SLADE using **Serious Sam Advance (SSA draft)**.
   Generated loose files under `resources/` are loaded as editor resources. They contain the
   texture aliases and 256 solid-color floor/ceiling previews.
3. **SSA > New Indexed Image** creates an opaque or index-0-masked PNG using the
   mod palette. Draw/erase using SLADE's graphics editor. SSA image saves
   preserve 256 palette entries and pixel indices; they reject RGB images,
   partial alpha, non-RGB555 colors and PNG sprite offsets. Adjust scenery pivots
   using **SSA > Scenery Timeline and Pivots**.
4. Edit `palettes/main.pal` in SLADE's palette editor. **Apply Edited Shared
   Palette** explicitly migrates all mod images without changing indices.
   Colors must be exact RGB555 expansion. A backup is written beside the mod
   before migration. All dependent files are staged first; failed writes roll
   back. Definitions and map creation use the same transaction mechanism.
   After an interruption, close the mod and use **Recover Interrupted
   Mod**. Recovery handles preparation, rollback and committed-file cleanup
   separately. Further backend mutations are blocked until recovery completes.
5. **SSA > New Definition** offers 35 draft asset types. Edit them in SLADE's
   text editor; schemas are also provided for VS Code. Empty required references
   are reported by validation. These are templates, not 35 complete visual editors.
6. Save maps/entries, then **Validate Mod**. It checks definition shapes and
   selected reference/type rules, paths, indexed images, material masks, sprite
   bounds, animation durations, source-map indices/IDs/family assignments, WAV
   structure and XM patterns/instruments/mono samples/FT2 commands. Diagnostics distinguish these checks
   from unimplemented runtime validation.
7. **Save Mod Archive** writes an editable `.gro` ZIP with root `mod.json`.
   **Open Mod File** opens it directly: edit existing entries, open/save embedded
   maps and save the archive normally. There is no stale checksum index to
   update. **Import Mod ZIP** restores `.gro` or verified legacy `.ssaproj`
   into an empty folder. Creation/resource-refresh/palette-migration commands
   currently operate on mod folders; use a folder for those structural changes.
   Author definitions and payloads cannot occupy generated resource/schema paths.
8. **Compile Map Preview** writes a development `.zip` outside the mod.
   Choose connected sectors with one start and opaque walls. Materials must
   use 2 world units per texel and 32/64/128-pixel dimensions. Unsupported content
   is rejected. Run `ssa_native_game.exe orig/SSA.gba --map-preview map.zip`.
   See the [profile and launch instructions](../../analysis/modding-map-preview.md).
9. **Compile Campaign Preview** combines 1..16 maps with one named sector exit
   per map, ordered progression and optional inventory carry. Use the sector's
   `user_ssa_exit` property and map definition's `exits`; final target is `end`.
   Run `--campaign-preview campaign.zip`. See the
   [campaign/checkpoint profile](../../analysis/modding-campaign-preview.md).
10. **New Build Profile / Edit Build Profile** select 1..16 saved source paths,
    a registered campaign and explicit winners for declared override conflicts.
    **Scan packages** fills campaign/override choices and reports exact dependencies;
    **Validate profile** compiles the full linked campaign. **Save profile** validates
    again and writes only the profile JSON. Relative paths use its parent directory;
    keep the profile outside all selected source packages. Package contents and
    declarations are read-only inputs. If sources change, validate again or reopen
    after a profile edit. These actions work without an open mod.
    **Package Dependencies and Overrides** edits the current saved folder/GRO's
    exact dependency releases, required capabilities and declared owned custom
    replacements. Use its local validation to check row values and owned assets;
    use profile validation for external types, availability, cycles and conflicts.
    It preserves ID/title/release, all definitions, imagery and geometry. Original
    replacement banks cannot be combined with graph declarations in this linker.
    **Save Mod Archive** also saves flat dependency folders as editable `.gro`
    drafts, and those archives reopen without resolving dependencies. This checks
    local declarations and definition shapes; it does not certify runtime content.
    Flatten legacy nested resources before adding declarations. Play the validated
    build profile to resolve its packages.
    **Link Campaign Profile** reads a saved JSON profile selecting local source
    directories, `.gro` or legacy indexed `.ssaproj` files, resolves exact dependency releases
    and declared custom-asset replacements, and compiles a version 2 campaign
    preview. Save all source edits first. See the
    [resolver workflow and limits](../../analysis/modding-package-resolution.md).
    The existing linker still rejects original replacement banks and animated
    scenery definitions in linked packages; their standalone support is unchanged.
11. **New Mod > Original asset replacements** imports original artwork. Save the
    editable `.gro` and play it directly. **Convert Legacy Texture Mod** can save
    an old texture archive in this same source format without changing its pixels.
12. Run `play-native.cmd --mod "path\to\mod.gro"`, a source folder or linked
    profile. Changes are detected on each load, including linked dependency
    edits; unchanged sources reuse prepared data. Source wall mods select their
    family's starting level automatically; `--level` can choose another matching
    level. Legacy runtime `.ssamod` remains readable.

The editor exposes ZIP and mod directories. WAD, PAK, GRP and other games'
archive formats are not opened or created. Doom/Hexen script panels, compilers,
node builders, launchers, TEXTUREx/PNAMES tools and unrelated conversions are
removed from the product workflow. Shared upstream implementation code remains
where needed internally; this is not a promise that every unused source file has
been removed from the upstream tree. Map sources use plain `maps/<name>.udmf`;
older draft WAD sources are not accepted by the new authoring validator.

New `.gro` exports contain no nested map or resource archives. Legacy map ZIPs
remain readable and are flattened on export. To upgrade an existing saved mod
in place, close it in the editor and run:

```powershell
python editors/slade-ssa/backend/ssa_tool.py flatten mods/example.gro --output build/example-backup.gro
```

`--output` is an optional new backup file outside the mod. Conflicting map names
and unknown nested archives are rejected without changing the source. Refreshing
map resources writes the selected texture family's palette and textures directly
under `resources/`; other families' authored definitions and artwork remain intact.
The map editor's **Save As** exports a plain `.udmf` copy; it keeps the current
registered map open. Use **SSA > New Map** to register another map in the mod.

Resource copies are generated: edit `images/` and registered definitions, then
use **Refresh Map Resources**. Mod mutation operations close/reopen the saved
directory view to avoid stale manifest writes. Unsaved map changes must be saved
first. Refresh also updates generated JSON schemas in existing mods.
Live structural hot reload is not implemented.

Map Save migrates numeric actor/encounter activation, mover, teleport and switch
references using the previously saved geometry. Stable IDs then survive element
renumbering. Copies get fresh identities, splits keep references on the original
piece, and joins/overlapping-wall merges preserve removed IDs as aliases. Property
paste preserves the recipient's ID. Undo/redo restores the original identity owners.
The same workflow works in mod folders and editable GRO archives.

Deleted references and conflicting controls reject the save before changing map
or definition bytes. Save open definition edits first. To bind newly drawn,
unsaved geometry, use its stable ID or save the geometry before entering numeric
indices. Map Save checks references; Compile Map Preview still checks supported
geometry and gameplay. See the [rules, bounds and tests](../../analysis/modding-implementation.md#automatic-map-reference-retargeting).
Doom actions, ACS, slopes and unrelated UDMF properties remain rejected.

The editor mod uses one shared palette; independent material palettes and RGB
assets are outside this profile. Complete consumer validation remains pending.
A map selects one family;
source-map validation rejects textures outside that family's aliases. The
resource browser uses **Choose Map Texture Resources** to activate one generated family
ZIP at a time. Separate families may reuse aliases; each map still selects one.

## Static wall and fence materials

Open a material definition in **SSA > Wall and Fence Material**. Choose one
indexed PNG using the family palette. An opaque wall uses every index. For a
fence, choose a PNG with transparent index 0 and enable **Index-0 fence**.
Assign the same middle texture on both sides of a blocking portal. The panel
covers the opening and the whole line blocks movement. An open portal must
have no middle texture. Keep vertical offsets at zero for fences.

**Compile preview** checks image dimensions and transparency. **Apply to mod**
saves the definition and refreshes the selected family's texture previews.
Use 32, 64 or 128 pixels per axis for ordinary maps. Wide maps additionally
accept 256 and 512. Scenery animation has its own editor below.

## Scenery timeline and pivots

For new scenery, create a sprite and passive object, select the sprite's artwork
with **Scenery Atlas Source**, and bind it with the object inspector. The timeline
registers its animation definition automatically when animation is added. New
Definition templates remain drafts until their required settings and references
are supplied and the consuming map/campaign compiles.

Save open edits, select a registered `ssa.object` definition and choose
**SSA > Scenery Timeline and Pivots**. Edit frame names/crops and pivots in the
upper grid. Add/remove poses across all direction banks, choose 1 or 8 directions,
then edit pose numbers and durations in the lower grid. Durations use 60 Hz ticks.
Play/pause, reset, loop and the direction selector preview the current sequence.
Click the preview to place a frame pivot, or enter its pixel coordinates.

**Apply to mod** saves through the normal folder transaction or GRO replacement,
then reopens the mod. Cancel discards the dialog changes. External source edits
cause Apply to fail; reopen the timeline to load them. The original atlas is kept,
and a generated indexed atlas pads each frame to the required bottom-centred
runtime canvas. Pixels below the chosen pivot must be transparent. No resampling,
palette change, collision adjustment or original actor schedule change occurs.

Pivot-only static edits keep static-map support. Animations/directional views need
a sector-tree gameplay map. Ordinary canvases cap at 128x128, wide canvases at 512x512;
all banks share a canvas and the atlas caps at 4096x4096/6 MiB. Compile affected
maps after editing to check scenery limits and clearance. Assets shared with
gameplay actors or incompatible animations must be separated before editing.

## Audio settings and bindings

Save the mod, select a registered `.music.json`, `.sound.json`, `.emitter.json`
or `.map.json` definition, then choose **SSA > Audio Settings and Bindings**.
Select `mod.json` for original soundtrack and SFX mappings. The tabs provide
payload/asset selectors, gain and loop policy, sound priority/voice limits,
emitter radius/activation, map initial/event music, event sounds and ambient
positions. Original targets are music/110..133 and sound/000..109.

Use **Add** and **Remove selected** for bindings and placements. A music-event row
with a blank asset stops music; removing its row leaves music unchanged. Select
existing map events; these controls do not create event logic. Emitters use
absolute X/Y/Z, must be inside a cell and require a positional mono sound whose
loop setting matches the emitter. Event activation requires a start event;
level-start activation leaves it blank. Stop events are optional. Original SFX
replacements require mono nonlooping definitions.

**Validate audio** checks the current inputs without saving. **Apply to mod**
validates again and saves only the selected definition or original audio
mappings, then reopens the mod. Cancel leaves the source unchanged. External
edits invalidate the snapshot: reopen the inspector before retrying. Compile
campaigns to check their aggregate limits and native admission.

Create/edit XM notes in OpenMPT and signed 16-bit PCM WAV samples in Audacity,
then import the files and select their paths here. These dialogs do not provide
tracker composition, waveform editing or an audio audition button. The
[implementation record](../../analysis/modding-implementation.md) describes limits
and automated validation. Other asset inspectors remain outstanding.

## Texture family bindings

Save the mod, select a registered `.family.json`, then choose **SSA > Texture
Family Bindings**. The Material names tab organizes existing materials; Map
aliases binds the short names used by walls and switch states. Use Add binding,
Remove selected and the material selectors to edit the two lists. Aliases are
1..8 ASCII letters/digits/underscores and unique ignoring case; Windows reserved
resource filenames are rejected.

The palette is fixed. All selected material images must match it.
**Preview selected** shows the static image. Use SLADE's image and material editors
to edit artwork. Used map or
switch aliases cannot be removed. Rebinding an alias keeps the map text unchanged;
compile affected maps to check placement, switch-state sizes and runtime limits.

**Validate family** checks without writing. **Apply to mod** saves the bindings
and refreshes the active family's generated texture previews. Removed previews
must match their old binding; independently edited files and resource filename
collisions cause an error. Other resources and all source artwork are preserved.
Inactive-family edits do not replace the active resource view. Cancel discards
changes; an external source edit requires reopening the dialog.

This editor does not select a new palette, switch the active editor family or
change maps' family assignments. Use the existing family-selection and map
workflow for those assignments. Linked-package references must be resolved through
the existing linked build workflow; the inspector selects local materials.

## Campaign and story panels

Save the mod, select a `.campaign.json` or `.cutscene.json`, then choose
**SSA > Campaign and Story Panels**. Campaigns expose title, inventory carry,
map order and story events. Use Add/Remove/Up/Down to arrange maps; the first is
the entry. Maps must already have one named exit and a matching authored exit
sector. Apply updates their exit targets together with the campaign. A conflicting
route in another campaign sharing those maps is rejected. Removed maps are kept.

Bind intro, chapter-end or ending stories. Chapter-end uses After map and must
follow a nonfinal map; the other event types leave After map blank. Existing
bindings stay attached to map IDs when maps move. Correct invalid bindings before
applying. The editor does not create branching routes, scripts or objectives.

The story inspector provides ordered image/text/hold rows. Double-click a text
cell for multiline editing. Each story has 1..4 panels with an opaque 128x128
indexed image, 1..2047 ASCII characters (up to 48 line breaks, no `*`) and a base
hold of 1000..600000 ms. The original controller adds its scrolling, waits and
fades; hold is not the total playback time. The palette is fixed, with the shared
palette used for an empty draft. Preview selected image shows the validated
artwork, without simulating native text wrapping or playback.

Stories retain normal-entry replay, skipping and the three supported unused-ROM
music choices. Voiceover, subtitles and scripted cameras remain excluded. All
local campaign uses of an edited story are checked against the 32-panel limit.
Campaign titles allow 127 ASCII characters, or 63 on one line when stories use
them. Level/event XM remains in Audio Settings and Bindings.

Validate is read-only. Apply saves only changed definitions and any required exit
target updates; Cancel leaves the source unchanged. External edits require
reopening the inspector. Compile the campaign to check geometry, wrapped text
and native limits. Local linked-package assets still need the linked build for
runtime use. Custom NETRICSA level definitions remain unsupported drafts;
original in-game NETRICSA is unchanged.

## Package settings and supported creation

**SSA > Package Settings** edits the current saved folder/GRO's browser title and
release without selecting a definition first. Titles use 1..127 printable ASCII
characters. Releases use exact `major.minor.patch`, each component 0..999999 with
no leading zeros. The package ID is read-only; asset IDs, dependencies, replacement
bindings and all source content are preserved. Validate is read-only; Apply uses
the same digest recheck and atomic save as the other inspectors. No-op saves keep
the original manifest bytes.

These are the exporter's existing metadata limits. Changing the title or release
changes the exported identity, so existing map-entry checkpoints are not migrated.
Installed packages and saves are not edited. Compile/export remains necessary for
content admission; package settings do not certify assets or resolve dependencies.

**New Definition** offers supported campaign, cutscene, material, family, sky,
sprite, animation, object, enemy, pickup, music, sound and emitter definitions.
Configure their references and admitted settings before compilation. Use **New
Map** for geometry and the existing shared-palette workflow for palette editing.
Existing historical draft definitions and their schemas remain available for text
editing; the legacy backend `catalog`/`add` commands retain those types. The menu
uses `supported-catalog` and does not offer scrapped or unsupported draft systems.

## Sky and map-entry settings

Select a registered sky or map definition in a saved folder or GRO, then choose
**SSA > Sky and Map Entry Settings**. Sky definitions select an existing opaque
640x120 indexed panorama. Preview sky shows its validated pixels at their original
size. Each referencing map must use the same palette as that image; an unused sky
uses the project's shared palette for validation. No palette conversion occurs.
Stationary full panoramas are the supported profile.

Map settings select a local sky (blank uses the original fallback) and optionally
override the level title with up to 63 ASCII characters. Double-click the title
cell to preserve or edit line breaks. Enable Loadout to set health 1..200, armor
0..100, owned original weapon slots and the selected weapon. Slot 1 is always
owned; slots 1 and 2 have unlimited ammunition. Finite ammunition caps for slots
3..10 are 100, 300, 300, 25, 10, 3, 10 and 10. Blank finite ammo means zero. The
selected weapon must be owned and usable. Disabling the override returns to the
existing defaults; campaign inventory carry/reset rules still apply.

The same Settings grid selects one texture family and an explicit `bsp` or
`sector-tree` spatial profile. Palette and sourceMap are read-only. A family must
use the map's exact palette and provide every used wall/switch alias. Changing
either binding compiles the selected map before saving, including texture,
geometry and scenery restrictions. Sector trees require admitted gameplay settings;
the inspector never adds gameplay or converts geometry implicitly. Resolve linked
dependencies/overrides before changing these bindings.

The editor's global texture preview remains separate. Use **SSA > Choose Map
Texture Resources** to select the matching family for geometry editing. Map
settings do not overwrite those preview resources or change the project manifest.

Validate and Preview are read-only. Apply updates only the selected definition
through the same source-digest check and atomic save used by the other inspectors.
Geometry, palettes, artwork, exits, encounters and other gameplay bindings stay
intact. Compile affected campaigns for full map and native validation. This does
not add custom NETRICSA data or standalone loadout-definition support.

## Scenery atlas source

Select a registered `ssa.sprite` definition and choose **SSA > Scenery Atlas
Source**. Select an existing masked indexed PNG, validate it, preview its first
frame, and Apply. This also initializes a new sprite whose image field is empty:
its default 32x32 frame is preserved and its world size becomes 64x64, following
the existing two-world-units-per-texel rule. The inspector derives world size
from the current frame dimensions; it does not change frame rectangles, pivots,
directions, animation steps, collision or placements.

The image must match every referencing map's fixed palette. Unplaced sprites keep
their current valid image palette; empty or invalid drafts use the shared palette.
Images stay within 4096x4096 and 6 MiB of decoded pixels. Every frame/idle consumer
and referencing local map is compiled before saving, so ordinary map dimensions,
height clearance and BSP/sector-tree restrictions remain authoritative. Gameplay-actor
sprite sharing and unsupported animations are rejected. Resolve linked packages
and replacement overrides before editing these bindings.

For an authored atlas, Apply changes the sprite's image binding. For an owned
canvas created by **Scenery Timeline and Pivots**, Apply copies the selected image
into that canvas and updates its source provenance. The selected source image is
preserved. Shared or foreign owned canvases cannot be overwritten. On reopening,
the selector shows the actual canvas used by the sprite. Subsequent timeline
editing remains available. Validate and Preview do not write to the source;
Apply uses the existing digest check and atomic folder/GRO publication.

Use **Scenery and Original Actors** to bind the prepared sprite to an object,
then **Scenery Timeline and Pivots** for crops, pivot normalization and timing.
Different atlas layouts must first be made compatible with the existing frames;
this selector never silently rebuilds a timeline or changes gameplay art.

## Scenery and original actor settings

Select a registered object, enemy or pickup definition in a saved folder/GRO and
choose **SSA > Scenery and Original Actors**. Scenery controls select an existing
sprite and optional idle animation, then choose no collision or a solid cylinder.
Preview scenery shows the first frame without rewriting artwork. Use Scenery
Timeline and Pivots for frame editing. Ordinary maps limit cylinders to radius
32/height 256; wide maps allow radius 128/height 1024. Actual placement, start
clearance and headroom may impose smaller limits. Unplaced objects are checked
against wide maxima and must be validated again when placed.

Enemy controls select slots 5..16 with their original health. Pickups select supported original slots with their
existing amounts and effects. Original AI, attacks, collision bodies, artwork and
animation schedules remain fixed. These controls do not create new actor mechanics.

Changing a definition affects all its placements. Validate and Apply compile every
affected local map, checking cylinder overlap, headroom, ankh-exit requirements
and static/animated profile restrictions. Animation binding never migrates a BSP
map automatically. Linked maps with replacement overrides need a resolved local
project before editing; final campaign/link compilation remains necessary.

Validate/Preview are read-only. Apply uses a full source-digest check and atomic
folder/GRO publication, updating only the selected JSON definition. Geometry,
placements, original imagery and unrelated assets remain unchanged. Destructible
or interactable scenery, drops, box colliders and custom actor mechanics remain
outside the supported scope.

## Map movers, switches and teleports

Select a registered map definition in a saved folder/GRO and choose
**SSA > Map Movers, Switches and Teleports**. The three grids edit existing door
and lift settings, use-switch bindings and sector teleports. Choose `id:` sector
and wall references for stable identities, including retained merge aliases.
Existing `index:` references remain readable and are preserved unless edited.
Geometry and placements stay in the map editor.

Mover rows have fixed numbers. Add appends a row; Remove last removes only the
last row. Switch target lists use comma-separated mover numbers. Removing a mover
still referenced by a switch or event fails validation. Switch renames/removals
that would break encounters or events also fail; bindings are never silently
redirected. Blank optional mover values retain compiler defaults: sector floor,
floor+224 upper stop, speed 2, wait 180 ticks and activation radius 512.

The current profile controls limits: 8 BSP, 16 ordinary sector-tree or 25 wide movers;
8 ordinary or 16 wide switches; 16 teleports. Native door/lift height rules,
speed 1..4, wait 30..1800 ticks and radius 128..2048 still apply. Switch textures
must satisfy the existing opaque matching-state rules. Teleport destinations
must be inside a different stationary sector with dry ground and enough headroom;
angles are integer degrees 0..359.

Validate is read-only and compiles the map. Apply rechecks the source digest and
atomically saves only the selected map definition, preserving unchanged sparse
defaults, artwork, geometry, actors and other settings. Maps using replacement
overrides need a resolved local project first. Full campaign/link compilation
remains required. This inspector adds no mover behaviors or general scripting;
event/encounter authoring uses the separate inspector below.

## Events and encounter conditions

Select a registered map definition in a saved folder/GRO and choose
**SSA > Events and Encounter Conditions**. Five grids show existing one-shot
events, encounter groups, legacy JSON actor conditions, read-only map
assignments and original boss phases. Assign an enemy/pickup placement's `user_ssa_group` in the map editor.
This inspector preserves geometry, actor positions, types, health and artwork.

Events support rectangular regions, all-switch/all-event/any-event dependencies,
delays and existing mover targets. Leave all four bounds blank for an unbounded
event, or fill all four. Dependency cells use JSON lists such as `["gate"]`;
mover targets use integer lists such as `[0,1]`. Add appends an event; Remove last
removes only the final row. Event order also controls existing music-cue priority.
Renames/removals must leave gameplay, music, sound and emitter bindings valid.

Encounter groups and legacy actor rows expose activation sectors (`id:`/`index:`),
defeat counts, delays and existing switch/event conditions. Blank optional cells
omit a condition; `index:65535` retains the original no-sector sentinel. Delay
values are 0..36000 active 60 Hz ticks and defeat counts are 0..64. The existing
64-event and 64-total-gameplay-actor limits remain; the inspector caps groups at
64 and checks unused groups too. Event names are 1..64 printable characters.
Group renames/removals cannot leave map assignments unresolved.

For a map with exactly one original boss (thing14 or15), the Original boss phases
tab can bind two distinct, nonempty groups of map-placed non-boss enemies. Choose
both names or leave both blank. This saves `gameplay.bossPhases: ["wave0","wave1"]`.
Original summon phases arm these groups; their existing conditions and spawn
clearance still apply. Groups remain one-shot: later phases do not respawn defeated
enemies. Avoid conditions that depend on an unarmed future group. The boss waits
for pending members; validation never lowers conditions to resolve a deadlock.
This bounded binding works in single-player and private co-op simulation; it does
not add a playable co-op launch mode. See [the contract](../../analysis/coop-boss.md).

Validate is read-only and checks the complete selected map plus its audio
consumers. Apply rechecks the source digest and atomically saves selected map JSON
through the folder journal/GRO replacement. Untouched sparse defaults remain
unchanged. Replacement overrides require a resolved local project first; full
campaign/link compilation and native admission remain required. No new event
logic, general scripting or actor mechanics are introduced.

## Original graphics bindings

Open a saved folder/GRO and choose **SSA > Original Graphics Bindings**, then
select the supported original SSA ROM. The ROM is read-only and hash-checked.
The grid assigns existing PNGs to original targets: walls and their separate
mips, actors, original sprites, skies, menu/story/NETRICSA artwork and existing
semantic decal sheets. Use **Import Original Assets** to obtain local references
and SLADE's image editor to paint them first.

Add/remove rows or change a target/image using the grid selectors. Removing a
binding preserves its image and restores earlier mod layers or ROM fallback for
that target. Removing every row removes the `graphics` manifest field. Unchanged
original references are valid editor bindings; a standalone graphics export still
requires at least one effective change.

**Preview selected** shows the original image on the left and replacement on the
right, retaining palette indices and binary transparency. All rows are validated
before a preview or save: original dimensions/palettes/transparency, sprite piece
coverage/shared tiles, fixed font cells/indices and semantic decal inks. No
palette remapping, new font metrics or sprite layouts are introduced. Legacy
decal source normalization and alias precedence stay compatible; a preview of a
shadowed alias reports the winning target spelling.

**Validate bindings** is read-only. **Apply to mod** rechecks the complete source
digest and atomically changes only `mod.json` through the folder journal/GRO
replacement. Artwork, definitions, palette resources, maps and other manifest
fields remain intact. Legacy texture overrides need conversion first; linked
dependencies need a resolved local project. Compile the full mod afterward for
campaign/link validation and native admission.

## Map exit binding

Select a registered map definition in a saved folder/GRO and choose
**SSA > Map Exit Binding**. Enable one exit, name it, select its stable `id:` sector
(merge aliases are accepted), and choose another local map or `end`. Names use
lowercase ASCII letters, digits, underscores and hyphens, beginning with a letter,
up to 64 characters. The exit sector cannot contain the player start.

The mode selector exposes the existing `sector` and `ankh` rules. Sector mode
completes on entering the bound sector; Ankh mode requires exactly one original
Ankh pickup and completes on collecting it. Ankh maps still need the named sector
marker for campaign admission. No new objectives or completion logic are added.

Existing campaigns require their next map, or `end` on the final map. Conflicting
routes sharing the selected map reject the edit. Use **Campaign and Story Panels**
to change map order first. Disabling the binding is allowed only outside campaigns.
Renaming/moving a marker in a source shared by another map definition requires a
separate source copy; target-only edits do not change the shared source.

Validate is read-only and compiles the selected map. Apply rechecks the full source
digest and saves the definition plus sector marker through one folder journal/GRO
replacement. Only marker value tokens are replaced or inserted; disabled old
markers retain empty strings. Coordinates, geometry, placements, other properties,
comments and line endings stay intact. Legacy SSA map ZIP sources retain their
map marker/envelope. Full campaign compilation remains required for other maps,
aggregate resources and native admission. Linked/override projects must be resolved
locally first.

## Coverage and remaining work

| Area | Current state |
| --- | --- |
| Maps | BSP/sector-tree/wide sector profiles, heights, sky and surface classification; original SSA map import. |
| Original assets/replacements | Validated original walls, sprites, skies, presentation art and semantic decals, with a target/image binding inspector and before/after previews; original layouts/timings stay fixed. |
| Images/textures/sprites | Indexed editing/palette migration, static blocking fences, the family-binding and static material editors with compiler previews, and static/animated/directional scenery with its timeline/pivot editor. |
| Campaigns | Linear progression, inventory carry/reset, authored map loadouts and map-entry checkpoints, with campaign ordering, story-panel, sky/map-entry and single-exit inspectors; branching and mid-level saves are scrapped. |
| Gameplay/presentation | Original enemy/pickup adapters, passive scenery, movers, switches, teleports and bounded event/encounter conditions have settings inspectors. Story panels and original NETRICSA remain supported; custom NETRICSA definitions remain drafts and arbitrary new gameplay/cinematic systems are scrapped. |
| Music/sound | Level/event XM, original soundtrack and sound replacements, event sounds and fixed ambient emitters are implemented. Dedicated music/sound/emitter/map-audio/original-replacement inspectors are available; zones/voice/subtitles are scrapped. |
| Packaging | Editable GRO, combined campaign/replacement packages, linked profiles and ordered layers. Per-asset map, imagery, sprite, presentation and audio stages, bounded artifact cleanup and leased prepared-generation cleanup are implemented; live reload remains outstanding. |
| Multiplayer | Original arenas and explicit replacement-pack agreement are supported. Custom arenas support source/preview launch, original items, runtime package Host/Join, native catalogue discovery and SLADE settings/export/compile/solo play; multiplayer arena selection controls and co-op remain pending. |

Do not describe this as support for all modding requirements. Future scope is
defined by the [selected roadmap](../../analysis/modding-roadmap.md); older
[toolkit](../../analysis/modding-toolkit.md) and [format](../../analysis/modding-formats.md)
proposals are superseded where they conflict. Schemas generated here are
explicitly editor drafts with limited nested validation, not final runtime schemas.
Backend validation enforces the emitted schema subset as well as semantic checks.
Nonempty generic script actions and behavior states remain unsupported; general
scripting and new AI are now scrapped candidates. Their empty templates remain
available as historical drafts. Supported gameplay placements/events use the
bounded current compiler adapters; template presence does not expand them.

## Validation

```powershell
./scripts/test-slade-ssa.ps1
# Backend checks only, without a native build:
./scripts/test-slade-ssa.ps1 -PythonOnly
# After building the native game:
python scripts/test-room-preview.py
python scripts/test-map-preview.py
python scripts/test-campaign-preview.py
python scripts/test-package-resolver.py
```

The native self-test writes `ssa-selftest/result.txt`, `opaque.png` and
`masked.png` beside the executable and exits. It parses the SSA game configuration and exercises the actual strict
writer and SLADE image decoder with all indices, duplicate palette colors,
opaque/masked index zero and partial-alpha rejection. The Python suite covers
malformed/valid assets, all PNG filters, source interchange, palette migration
and reproducible authoring archives. The native integration check initializes
SLADE, uses the actual Python bridge to create a mod/map, opens the directory,
round-trips the map through SLADE, validates the source and compiles a room preview. Results
and executable/resource hashes are recorded in
[slade-ssa-validation.json](../../analysis/slade-ssa-validation.json). This is
automated integration evidence, not a manual editing session or game playtest.

The editor additions follow upstream's GPL-2.0-or-later license (see `LICENSE`).
Keep upstream attribution and source available when distributing builds; the
packager includes the SLADE license and installed dependency notices.
