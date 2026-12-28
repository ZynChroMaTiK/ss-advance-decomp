# Mod authoring toolkit

**Scope update, 2026-11-05:** follow the [selected roadmap](modding-roadmap.md),
including its dependency boundaries. The broad toolkit proposals below are
historical wherever they target scrapped features. Dedicated asset editors and
the sprite timeline/pivot editor cover the supported contracts;
their delivery does not revive every draft asset type. No existing tools are removed.
Current delivery (2026-11-07): the scenery timeline/pivot editor is implemented.
Dedicated editors are delivered for supported assets: material layers/animation and music/sound/emitter/
map-audio/original-audio inspectors and texture-family bindings are available.
Campaign ordering/exit retargeting, story panels, sky and map-entry loadout/title
inspectors are available too, along with passive scenery bindings/collision and
original enemy/pickup settings, existing map mover/switch/teleport controls and
one-shot event/encounter conditions, plus original graphics target/image bindings
with original/replacement previews;
single-map exit bindings and existing sector/Ankh completion modes are also exposed;
map-entry settings include single-family selection and explicit spatial profiles,
with read-only palette/source and full map compilation on binding changes;
package title/release have a dedicated inspector and New Definition lists only
supported types, preserving existing drafts. Scenery atlas source selection is
available, including empty sprites and owned canvases. New/Edit Build Profile
controls select saved packages, campaigns and explicit override winners; scanning
reports package dependencies and validation compiles the full linked campaign.
Package declarations stay read-only in the profile editor; **Package Dependencies
and Overrides** separately edits dependencies, capabilities and owned replacements
in saved folders/GRO. Folder export supports these editable dependency drafts.
Local checks do not certify a linked build; full profile validation remains
authoritative. The [editor workflow gate](editor-workflow-coverage.md) passes all
16 stages, including blank-template creation, combined inspector edits, GRO
round trips and native runtime exports. Entry 7 is complete; sixteen of the
eighteen retained features are delivered. See the implementation record for
remaining custom-arena, co-op and showcase work. Explicit original replacement
packs now use `--arena-mod` with Host/Join and full native content agreement;
see [multiplayer compatibility](multiplayer-mod-compatibility.md). Compiled custom
arenas now launch with `--arena-preview` and Host/Join, including original pickup
placements and original item-pad schedules. Saved folder/GRO arenas can use
`--arena-source` with an explicit `--arena-id` and the existing managed cache;
see [source launch](custom-arena-source.md). SLADE now offers
[Arena Settings, Compile Arena Preview and solo Play Arena](arena-settings.md)
for saved folders/GRO. Start/pad counts are read-only; item schedules use the
original four choices. **Export Arena Mod** now writes a selected arena as a flat
runtime v2 package for explicit Host/Join; see [arena packages](arena-runtime-packages.md).
Native [arena catalogue discovery](arena-discovery.md) is available; multiplayer
arena selection/launch controls remain pending. See
[custom arena networking](custom-arena-network.md).
The placement list includes type 3, Arena item spawn pad; its explicit schedule
currently uses the map JSON editor. See [arena item authoring](custom-arena-items.md).
The actor, atlas, timeline, material, family and entry/sky inspector modules now
validate affected arenas before saving; see [arena inspector scope and evidence](arena-editor-validation.md).

For saved current-map artwork, press **F5** in the running custom campaign or
compiled map preview. Compatible walls/fences, material frames, scenery and skies
reload without losing gameplay state. Other edits require a session restart;
**Ctrl+F5** explicitly reloads/restarts standalone previews. The palette and
animation layouts/timing stay fixed. See [the exact boundary](live-mod-reload.md).

The bounded original-map importer is delivered. **Import Original Map** offers
original-sector drafts or convex map previews for all 16 pinned-ROM maps, with
exact indexed wall artwork and the original family palette. Supported untriggered
enemies/pickups are editable placements. Native admission, simulation, all three
renderers and folder/GRO map editing pass. Scripts, door behavior, hazards and
progression need manual adaptation; detailed reports retain original records and
list every change. See the [importer guide](original-map-import.md). No original
archive editor or new engine/protocol behavior is introduced.

Current status (2026-10-25): editable `.gro` loading, cached compilation, the
in-game mod browser, custom campaigns and original graphics replacements are
implemented. [SLADE SSA](../editors/slade-ssa/README.md) documents current editor
commands. See [source mods](modding-source-mods.md),
[custom gameplay](modding-gameplay.md) and [original graphics](modding-original-graphics.md)
for admitted runtime behavior. The broader design below is historical planning,
not the selected roadmap or a claim that every proposed asset adapter is complete.
The [implementation follow-up](modding-support-followup.md) records the ZIP-only
workspace, audit fixes and removed unrelated SLADE features. SSA project/map
ZIPs replace legacy game archives; the integrated map and indexed image editors
remain. Original Doom script/node-builder/launcher workflows are excluded.
The [format contract](modding-formats.md) remains authoritative, including its
[open audit items](modding-format-audit.md). Tool names below are proposed.

## Recommended approach

Build an **SSA Toolkit** around the SLADE SSA project workspace and a shared
validator/compiler. Use **SLADE** for all map, image, texture, sprite and palette editing;
use OpenMPT for tracker music and Audacity for sound effects and sample preparation.
New cutscene voiceover is outside the selected scope.
Develop an SSA integration
around its map editor and integrated resource workspace, with restricted UDMF
import feeding the WOD0 compiler. First evaluate game configuration and external
tool integration; add targeted SLADE extensions where required. The SLADE SSA
workspace supplies SSA-specific forms, validation and native preview as those
features are implemented. A separate geometry editor is not part of the current plan.

One texture family per map and one shared 256-entry RGB555 palette per scene
remain mandatory. Imported source art may use other formats, but all shipped
bitmap assets must pass `indexed-png-v1`. Existing original assets are referenced
through the ROM provider or explicitly converted into palette-compatible local
variants. No editor should quietly merge Egypt and Rome texture families.

## Existing software

These are recommendations, not installed dependencies or claims of native SSA
support. Pin tested versions when the adapters ship; record versions in build
reports. Only require the applications needed for the author's chosen workflow.

| Software | Recommended role | Boundary |
| --- | --- | --- |
| [SLADE](https://slade.mancubus.net/index.php?page=wiki&wikipage=Map-Editor) | Sole map and visual-asset editor: textures, sprites, palettes, illustrations and UI artwork | Requires SSA integration, metadata bridge, WOD0 compiler and any missing artwork/animation editing features |
| [OpenMPT](https://wiki.openmpt.org/Manual:_Saving_and_exporting) | Default Windows tracker composition and sample arrangement | Use XM and Compatibility Export; export may change unsupported effects, so audition the result |
| [Audacity](https://manual.audacityteam.org/man/export_formats_supported_by_audacity.html) | Sound effects, voice editing and tracker sample preparation | Export signed 16-bit PCM WAV; source projects stay outside runtime packages |
| [Visual Studio Code](https://code.visualstudio.com/docs/languages/json) | Advanced definitions, localization and review | Published schemas provide completion/validation; SSA semantic validation remains necessary |

SLADE's [existing graphics and texture tools](https://slade.mancubus.net/embedwiki.php?page=Features)
cover image adjustments, palette remapping, sprite offsets and composite texture
assembly. The SSA integration must supply any missing indexed drawing, frame
authoring and animation controls needed for the complete workflow. These are
implementation requirements, not claims that stock SLADE already has a full
sprite-animation studio. Supply palette templates and opaque/masked export
presets; validate all 256 palette entries after editing and export.

The minimum suggested installation is SLADE, OpenMPT,
Audacity and VS Code. Distribute
our adapters and templates separately from third-party applications initially.

## Authoring coverage

All named SSA editors in this table are parts of the proposed toolkit. Initially
schema-backed forms and JSON editing are sufficient; specialized visual editors
can be added without changing the runtime formats.

| Asset area | Authoring workflow | Validated output |
| --- | --- | --- |
| Packages, dependencies, profiles, replacements | Project Manager: registry browser, dependency selection, explicit override/conflict inspector | `mod.json`, `.profile.json`, generated `content.lock.json`, `.ssamod` |
| Campaigns, chapters, level branches, unlocks, inventory carry | Campaign Editor: map graph, named exits, condition forms, loadout and cutscene bindings | `.campaign.json`, `.loadout.json` |
| Geometry, starts, placements, sector and wall properties | SLADE integration, compiler and actual-engine preview | `.map-src.json` to paired `.wod` and `.map.json` |
| Palettes and palette effects | SLADE palette editing with SSA Palette Manager controls: indexed swatches, named ranges, explicit remap preview | `.palette.json`, `.palette-effects.json` |
| Texture family, materials, sky, animation, masked fences | SLADE graphics/composite texture editing with SSA material controls: UV scale, wrapping, frame timing, mip and masking preview | Strict PNG, `.family.json`, `.material.json`, `.sky.json` |
| Sprites and directional animations | SLADE graphics editing with SSA frame/animation controls and atlas builder: pivots, world dimensions, directions and events | Strict PNG, `.sprite.json`, `.animation.json` |
| Decorative, collidable and destructible props | Object Editor: sprite binding, collider overlay, interaction, health, drops and effects | `.object.json` |
| Pickups, enemies, weapons, projectiles, particles | Definition Editor: typed properties, animation/sound links, behavior and projectile previews | `.pickup.json`, `.enemy.json`, `.weapon.json`, `.projectile.json`, `.effect.json`, `.behavior.json` |
| Movers, switches, triggers, hazards, objectives and secrets | Map inspector plus typed event/action editor; later state/flow graphs | `.mover.json`, `.trigger.json`, `.script.json`, `.hazard.json`, `.objective.json`, `.secret.json` |
| Music and contextual cues | OpenMPT plus Music Inspector: module validation, cue assignment, loop and gain audition | `.xm`, `.music.json` |
| Sound effects, voice and ambience | Audacity plus Sound Inspector: spatial mode, gain, variation, loops and emitter placement | PCM `.wav`, `.sound.json`, `.emitter.json`, `.soundzone.json` |
| Intro/chapter/ending cutscenes | SLADE artwork plus Cutscene Editor: image/text panels, timing, music, voice, subtitles, fades and skip/replay rules | `.cutscene.json`, `.subtitles.json`, strict PNG; later `.camera.json` |
| NETRICSA level data and dossiers | SLADE illustrations plus NETRICSA Editor: description, strategic/tactical sections, objectives and registered statistics | `.netricsa.json`, `.dossier.json` |
| Localization, fonts, HUD and menus | Text tables/forms or VS Code; SLADE bitmap editing plus SSA glyph/layout inspector | `locales/*.json`, `.font.json`, `.ui.json`, strict PNG atlases |
| Persistent campaign variables, checkpoints and saves | Campaign declarations and checkpoint actions; runtime-generated data inspected in a read-only debugger | `.progress.json`, `.save.json` when supported |
| Editor state and build diagnostics | Automatically maintained by the toolkit | `.editor.json`, `build-report.json`; published `schemas/*.schema.json` |

The definition editors expose only operations supported by the chosen engine
capability profile. A new enemy definition cannot invent an unimplemented AI
operation. Save files and lock files are generated outputs, not assets that an
author must assemble manually. Replacement assets use the same creation tools
as new assets, with additional validation against every affected consumer.

## Level editor decision and design

SLADE is the selected editor for both sector-based maps and integrated resource
editing. Its [map editor](https://slade.mancubus.net/index.php?page=wiki&wikipage=Map-Editor)
supports Doom/Hexen/UDMF and updates map resources when textures change in its
resource editor. Build the SSA workflow around that connection. WOD0 support,
SSA definitions and exact native preview remain integration work.

### Integrated resource workspace

Keep map geometry and its working resources together in a SLADE-compatible
authoring workspace. The bridge exposes the selected family, palette-compatible
textures and sprite previews, with stable mappings to namespaced SSA asset IDs.
Temporary Doom-format names or resource entries are editor adapters, not runtime
asset identities. Define the working container and entry layout during the
integration experiment; `.ssamod` remains the output of the SSA packager.

Support creating, editing and replacing images and inspecting palettes directly
in SLADE. Feed changed resources back into map
preview through the integration. SSA material/animation properties and package
overrides use the toolkit's typed forms until SLADE extensions expose them.
Renaming or replacing a resource must update explicit references or report broken
ones; archive order and filenames must not silently select an override.

SLADE-edited and imported assets pass through the shared strict PNG/palette
validator and canonical exporter. Disable or reject implicit palette
conversion, index compaction and incompatible image exports in the SSA workflow.
Use one authoritative working copy per resource; adapter copies are generated.
The feasibility test must cover resource edit/save/reopen, preview refresh and
preservation of pixel indices, all 256 palette entries and transparency policy.

### Required editing experience

- Synchronized 2D and 3D views, grid snapping, draw/split/merge sectors, vertex/
  line/sector/object selection, numeric transforms, undo/redo and autosave.
- In 3D, select walls/floors/ceilings, adjust sector heights, align and offset
  textures, inspect upper/middle/lower surfaces and place sprite objects.
- Searchable asset browser filtered to the selected family and scene palette.
  Show original, overridden and missing references distinctly.
- Object placement with heading, elevation mode, directional sprite preview,
  cylinder dimensions and separate movement/sight/shot blocking controls.
- Tag/reference visualization for doors, lifts, switches, spawns, triggers,
  objectives, secrets and sound regions. Follow references in both directions.
- Material preview for animated/masked surfaces; independent collision overlay.
  Fence holes are visual, not automatically holes for projectiles or sight.
- Diagnostics linked to stable source objects: broken boundaries, invalid
  heights, missing materials, alias collisions, unreachable references, invalid
  starts, overlapping colliders, and format/runtime capacity overruns.
- Palette/index, collision, BSP/subsector, blockmap, trigger and resource-budget
  overlays. View-dependent budget checks distinguish sampled warnings from
  hard guarantees; an editor camera tour cannot prove every viewpoint fits.
- Build-and-test action launches the native game with a temporary mod profile
  and isolated test progress. Normal-entry tests preserve real starts/loadouts;
  an optional test-from-camera mode is explicitly labeled editor debugging.

The supported geometry stays within the map contract: no implied slopes,
stacked rooms, arbitrary 3D meshes or Doom-specific scripting features. Textured
planes, fences and other extensions are selectable only when their runtime
capabilities exist. A generic Doom preview is useful for layout but is not
evidence of SSA palette, visibility, collision or gameplay correctness.

### SLADE integration feasibility gate

First prove the configuration/bridge and any required SLADE extensions retain
stable source identities and
unsupported SSA properties across save, reopen, copy/paste, split, merge and undo.
Duplicated objects need new identities; split/merge operations need explicit
reference-retarget rules. Array indices are not stable identities.

Use a documented UDMF subset as an **editing interchange** if the gate passes.
Define SSA-specific fields and keep them intact. Translate only verified
geometry, placement and material semantics; reject unsupported Doom actions,
ACS/ZScript, slopes and 3D floors. Do not silently approximate them.

Each map chooses one geometry authoring mode:

1. SLADE mode (default): the UDMF source is authoritative for geometry; `.map-src.json`
   is generated and not independently edited. Authored SSA definitions/placement
   properties are joined by stable IDs; compiler-owned indices and hashes are
   generated. Missing or ambiguous joins fail rather than dropping metadata.
2. Direct source mode: `.map-src.json` is authoritative for programmatic tools
   and fixtures. This is not a separately planned graphical level editor.

Switching mode is an explicit import/migration. No automatic two-way sync and
no competing geometry sources. Define ownership of individual companion fields
in schemas before implementing the bridge. If configuration alone cannot preserve
metadata, identify the necessary SLADE extension work before committing to a
supported authoring workflow; do not silently discard SSA fields.

### Target compiler

The SSA compiler builds BSP, segments, subsectors, REJECT and blockmap, then
emits original-layout WOD0 plus companion metadata in one operation. A Doom
node builder's output is not assumed to be compatible; algorithm reuse needs
an adapter and tests for our indexing, winding, child encoding and collision.
Custom compiled WOD0 has zero things; companion placements are authoritative.
Legacy imports must translate trigger behavior and avoid double dispatch.

Compilation checks coordinate conversion and rounding, topology, limits, legacy
eight-character aliases, palette/family bindings and references. Visibility must
remain conservative across masked surfaces. Hash WOD0 before runtime mutation.
Rebuilds preserve source identities even when compiled record order changes.

The existing [map export script](../scripts/export_topmaps.py) and level browser
are useful inspection references, not an editable source format or compiler.

## Asset pipeline behavior

### Palette and image tools

Keep visual editing inside SLADE. Inventory its available tools first and extend
the missing operations needed to create a new indexed image, draw/erase by palette
index, select/copy/paste pixels and edit sprite frames with undo/redo. Add SSA
frame sequence, direction, pivot, duration, event and playback controls; onion-skin
preview is a planned authoring aid. Do not require a separate image application
to finish the sample campaign.

SLADE composite textures are authoring sources. Flatten supported compositions
to canonical indexed images and emit SSA material definitions; Doom TEXTUREx or
TEXTURES entries are not runtime SSA material formats. Reject or explicitly
convert compositing operations that violate the shared palette/mask profile.

Palette Manager owns the 256 RGB555 entries and exports editor swatches. Import
conversion is explicit: choose the target palette, inspect the result and save
the conversion recipe. Already-indexed compliant assets preserve pixel indices,
including duplicate-color entries. Reordering a palette is a coordinated asset
migration, never an automatic per-image optimization.

The canonical exporter writes 8-bit indexed static PNG with exactly 256 ordered
entries and exact RGB555 expansion. Opaque images omit `tRNS`; masked images use
transparent index 0 only. Reject partial alpha unless the author explicitly
chooses an offline threshold conversion. Preview cutout edges and generated mips.
The encoder must preserve opaque index 0 even when the source editor normally
treats its first palette entry as transparent.

Sprite frame editing, import and atlas building preserve pivots and world scale
independently of atlas trimming.
Directional frame ordering and animation events are explicit. Convert source
animation milliseconds to gameplay ticks only under a documented rounding rule,
with a report; presentation sequences retain their specified timebase. Disable
atlas rotation initially to simplify frame sampling. A font inspector checks
glyph coverage, advances, baseline, kerning, fallback and text clipping.

Preview a complete scene palette, including HUD, weapons, actors, font and
NETRICSA. Show every incompatible inherited asset before building. Generate local
ROM-derived variants where explicitly requested; do not bundle the ROM or silently
switch to the original separate OBJ palette in a custom scene.

### Music and sound tools

Ship an XM starter project using embedded mono samples and standard FT2 effects,
within the contract's 32-channel maximum. OpenMPT's
[compatible playback settings](https://wiki.openmpt.org/Manual:_Compatible_Playback)
and Compatibility Export are useful authoring aids; neither replaces validation
and audition with the engine's pinned decoder. Preserve the editable master when
export removes extensions. No VST/MIDI-output dependency in a shipped module.

Music Inspector previews start, loop, finish, cue changes, mute/fades and return
from cutscenes. Assign pre-level, gameplay, boss and ending music separately.
The fixed XM playback profile still needs the decoder/seek decisions identified
in the contract audit. XM remains distinct from original ROM sequence playback.

Sound Inspector validates PCM WAV headers, channel policy, allowed rates, sample
count and loop bounds. Rate presets follow the eventual schema; this document
does not silently freeze the open sample-rate decision. Positioned effects are
mono. Audition voice/subtitles against the audio clock and effects through the
same gain/attenuation path as gameplay. WAV music exports are reference renders
for the composer, not runtime soundtrack payloads.

### Campaign, cutscene and logic tools

Campaign Editor checks entry points, exits, missing destinations, variable types,
loadouts and required assets. Cycles can be intentional; warn about unreachable
maps instead of categorically rejecting branching/return routes.

Cutscene Editor starts with image/text panels and an audio/subtitle timeline.
Preview normal entry, retry, replay, direct start, skip and final cleanup. A
full-screen scene has one palette; overlay scenes inherit the map palette.
Between independently paletted scenes, fade out before switching palette. Later
camera tracks target the engine timeline rather than adding a video format.

NETRICSA Editor previews descriptions, strategic/tactical information, objectives,
registered statistics and discoverable dossiers with the actual font/layout.
Localization tooling checks missing keys, fallback, glyph coverage and overflow.
HUD/UI editing binds only registered game values.

Logic starts with ordered typed action lists and state tables, then gains a graph
view of the same data. Do not introduce a second graph-only execution language.
Show tick delays, queued events, mover state, pool usage and spawn failures in the
debugger. Checkpoint placement is available only with a working snapshot capability.

## Shared tooling and packaging

The project application, SLADE integration and automated builds use the same resolver,
validators and compiler. Prefer reusable native C/C++ components for target
formats and existing engine integration, with thin orchestration scripts where
useful. Preview runs the real native engine as a separate process initially;
embedding a renderer can follow. Avoid a second gameplay implementation inside
the editor. GUI framework selection is deferred until the SLADE integration experiment.

Proposed CLI surface, not commands currently available:

| Operation | Responsibility |
| --- | --- |
| `ssa-tool init` | Create package/campaign templates, palette presets and schema associations |
| `ssa-tool import` | Explicit source image/atlas/map conversion, with recipe and diagnostics |
| `ssa-tool inspect` | Registry, palette, geometry, audio and replacement dependency reports |
| `ssa-tool validate` | Schema, binary, reference, palette and selected-capability checks |
| `ssa-tool build` | Rebuild changed inputs into validated runtime assets and reports |
| `ssa-tool preview` | Launch selected asset/map/campaign in the native preview host |
| `ssa-tool pack` | Resolve dependencies, write content lock and build `.ssamod` |

Keep editable art/audio/map sources separate from generated runtime output and
disposable caches. Pack registered runtime definitions and payloads only; exclude
editor sources, local paths and user progress. Record conversion settings and
tool versions for repeatable builds; the unresolved hashing specification must
be frozen before promising identical content locks across implementations.

Hot reload is capability-specific: validate first, then swap at a safe boundary.
Geometry, collider, gameplay or palette changes may require rebuilding/restarting
the level; failed reloads keep the last valid session. No live gameplay-content
reload during a synchronized arena session.

Custom arena tooling builds on the existing
[experimental arena implementation](multiplayer.md), rather than assuming that
multiplayer is absent. Add clear spawn/collision checks for declared capacity,
content-lock comparison and paired local-process validation for supported
1/2/16-player configurations. Use the engine's compatibility constant and actual
roster; custom-content identity negotiation is additional work. Do not imply
co-op, join-in-progress or physical LAN validation from local preview success.

## Delivery stages and acceptance

1. **Foundation:** freeze the smallest manifest/palette/image/material schemas
   and limits, implement CLI validation/export, publish valid/rejected fixtures
   and SLADE editor templates. Establish indexed buffers without RGBA round trips.
   Verify image creation/editing and implement missing essential SLADE drawing
   controls before advertising a complete visual-asset workflow.
2. **First editable map:** freeze geometry/placement contracts, build WOD0
   compiler and external-map adapter, then prove the SLADE integration on two connected
   rooms with height differences, a material, a start, a prop and a door. Verify
   save/reopen and identity retention through editing operations, plus texture
   replacement and resource refresh without palette/index drift, before expanding.
3. **Playable author kit:** two-map campaign with progression, one family per
   map, complete shared palettes, replacement assets, basic collidable props,
   XM music, WAV effects/voice, panel cutscene, NETRICSA and a localization example.
   Ship the project UI, forms, build/test workflow and package creator together.
4. **Renderer/gameplay extensions:** masked fences, animated surfaces, textured
   planes, richer behaviors/weapons, collision shapes, in-engine cutscenes and
   snapshots as their engine capabilities land. Add specialized visual editors.
5. **Distribution and arena:** mod browsing/conflict inspection, reproducible
   package fixtures and synchronized custom arena content after protocol support.

Each stage needs a usable end-to-end example, not merely an editor that can save
JSON. Test target encoders/decoders and unchanged base-content behavior, compare
directory and archive resolution, and run focused native checks. Preview relevant
assets in Software, Vulkan and the PC GBA-style backend when advertised; reject
unsupported fallback paths explicitly. Fence acceptance includes actors visible
through holes, correct depth and independently validated collision.

No tools were installed and no runtime code was changed for this design. The
toolkit, SLADE integration, source compiler and custom loaders remain implementation work.
