# Unified .gro mod format: design and implementation status

Arena delivery update (2026-11-08): saved folders/GRO now export a selected arena
as flat runtime v2 kind `arena` through **Export Arena Mod** or `export-arena`.
Explicit `--arena-mod` Host/Join checks full package identity. This is a bounded
single-arena consumer of the shared source format. Native catalogue discovery
is available; multiplayer selection/launch controls remain pending. See
[arena runtime packages](arena-runtime-packages.md) and [discovery](arena-discovery.md).

**Scope update, 2026-11-05:** the [selected roadmap](modding-roadmap.md) is the
authority for future scope: 18 retained candidates, 33 scrapped proposals. The
older detailed designs below remain historical reference wherever they describe
scrapped features. They do not authorize their implementation. Existing consumers,
schemas and package compatibility remain supported. Subsequent implementation
adds material animation, offline composites, combined campaign replacements,
original XM soundtrack replacements, bounded event music/sounds, original
sound replacements, fixed ambient emitters and editor map-reference retargeting;
the [implementation contract](modding-implementation.md) supersedes older pending
status statements for those features.

The archive extension is now `.gro` (formerly `.ssm`). Existing `.ssm` files
remain readable and can be renamed directly: both contain the same editable ZIP
with root `mod.json` (`ssa.mod`). New editor saves and examples use `.gro`.
This does not make unrelated Serious Engine `.gro` archives compatible.

## Format scope (user clarification, 2026-10-26)

**`.gro` is the single editable source format for all modding purposes.** It is
an archive with one root `mod.json` (`ssa.mod`), shared by the editor and game.
The shared format covers replacing existing content, adding admitted content,
and the retained candidate of combining both within one mod. The category designs
below include historical proposals for UI, behaviors, scripts and presentation;
only existing supported subsets and the selected roadmap remain in active scope.
Listing a category or draft schema does not imply a runtime adapter or a future
implementation commitment.

New assets belong in the mod's content registry. Replacements identify their
targets explicitly. Campaigns reference the content they use. These operations
must be able to coexist under the same package identity and manifest as support
is developed. A mod must not need a different source archive format because it
changes from replacement-only to additive or combines the two.

Editor import/creation commands are templates for this shared format. Prepared
runtime representations, capability checks and caches are internal implementation
details. Extend the shared schema and consumers as needed; keep source editing,
saving, validation and loading within the `.gro` workflow.

## Current implementation boundary

The recent texture/graphics consolidation implements part of this overall design.
Custom campaigns and original-graphics replacements already use `.gro` with root
`ssa.mod`, but compile through separate bounded consumers. Mixed campaign plus
original-graphics packages are supported by the current implementation contract,
including original soundtrack replacements. Arbitrary new enemy/weapon behaviors are not available through JSON
and are now scrapped from future scope. These decisions do not split the source
format or remove its existing adapters for original gameplay.
The consumer guides below specify which content and combinations work today.

Ordered loading (2026-10-26): separate enabled graphics packs now layer per target
through Options > Mods; later matches win. Campaign position does not block
graphics layers from replacing shared original sprites/HUD/decals while retaining its
custom world assets. This cosmetic runtime ordering does not merge campaign
definitions or change the explicit custom dependency-linker conflict rules. See
[the mod browser](mod-browser.md).

Current source-build contract (2026-10-26): `.gro` is the editable ZIP with root
`ssa.mod`/`mod.json`; the game compiles saved sources automatically. Standalone
original-graphics mods add a `graphics` target-to-PNG mapping and compile to
runtime v2 kind `graphics`, capability `original-graphics-v1`. See
[original graphics](modding-original-graphics.md) and its schema in
`editors/slade-ssa/schemas/base-graphics-manifest.schema.json`.
Texture-only imports use this same mapping and consumer. Legacy texture source
`overrides` are adapted automatically when loading; optional `convert-graphics`
saves a new canonical `.gro`. The texture-source schema is compatibility-only.
The broader design below is historical/planned where superseded by individual
implemented consumer contracts.

Implemented fence subset: [masked portal contract](modding-masked-portals.md).
Map-preview/3 and masked-portals-v1 admit full-opening masked middle textures
with optional movement blocking. Animated wall/fence textures are implemented;
scrolling, glass, textured planes and per-pixel fence bullet masking are scrapped.

Implemented static sprite subset: [authoring and binary profile](modding-static-sprites.md).
Map-preview/2 and static-sprites-v1 admit single-frame decorative/solid props.
The later convex decorative-sprites-v1 profile already supports bounded animated
and directional scenery. Destructible/interactable scenery and object drops are
scrapped from future scope; existing scenery animation remains supported.

Runtime delivery update (2026-10-24): [runtime packages](modding-runtime-packages.md)
now support `.ssamod` export and `--mod` loading for compiled static campaigns and
original wall replacements. Their `ssa.runtime-mod` envelope is a bounded profile,
distinct from the general source registry and future runtime design below.

Status: draft format design, audited 2026-10-23; not a frozen v1 specification.
This document does not claim that external mod loading, schemas, compilation,
tracker playback or the new gameplay/rendering features are implemented.
The original ROM stays unchanged and remains the base asset provider.
The [contract audit](modding-format-audit.md) records corrections and open
release blockers. The tables below inventory intended formats, not complete
field schemas or a promise that every listed feature ships in the first release.
The [authoring toolkit design](modding-toolkit.md) defines existing software,
the level-editor approach and the shared import/build/preview pipeline.

Original-wall implementation (2026-10-24): the
[texture override preview](modding-texture-overrides.md) supports changed Egypt
or Rome wall textures on original levels with exact original dimensions/palette.
Its private ZIP cache is separate from the general mod format proposed below.

Implementation update (2026-10-24): the [static map preview](modding-map-preview.md)
now compiles connected convex sectors, portals and BSP splits to WOD0 and loads them with custom
indexed wall textures and a shared world palette. Its `.zip` and private
`scene.bin` cache are a bounded development profile, not `.ssamod` v1 or a change
to the canonical authoring formats below. The [campaign preview](modding-campaign-preview.md)
adds linear exits, inventory handoffs and content-bound entry checkpoints.
The [package linker](modding-package-resolution.md) resolves exact dependencies
and declared custom-asset overrides into version 2 previews with content locks.
General `.ssamod` loading and base ROM asset replacement remain pending.

## Decisions

- SSA editable packages use one `.gro` ZIP with root `mod.json`, plain UTF-8
  `.udmf` map sources and loose indexed artwork/editor resources. Nested map and
  resource ZIPs are legacy read inputs only; canonical exports flatten them.
  WAD/PAK/GRP and other games' containers are excluded
  from the editor workflow. WOD0 remains SSA's intended compiled geometry format.
- Canonical artwork is static, non-interlaced 8-bit indexed PNG with the strict
  `indexed-png-v1` profile below. This supersedes the BMP proposal: transparency
  is now stored in the image itself. BMP, TGA and other formats may be offline
  import sources, but are not runtime mod artwork formats in this contract.
- One texture family per custom map. Mixed texture families are excluded.
- One shared 256-color RGB555 palette per custom map or full-screen cutscene.
  Custom world, actor, weapon, HUD, font and illustration assets visible together
  must use it. Overlay cutscenes inherit the map palette. No per-material palettes
  or RGB texture assets. The original campaign retains its recovered separate
  world/OBJ palette behavior; mod rules do not recolor the base game.
- JSON definitions, WOD0 compiled geometry, XM tracker music, and PCM WAV sound
  effects/voice. OGG/WAV soundtrack playback is excluded.
- New fields belong in versioned companion definitions, not unidentified WOD0
  bytes. Original maps keep their recovered behavior unless explicitly overridden.
- Software, Vulkan and the PC GBA-style renderer are target backends. This is
  not a promise that extension maps run in an unchanged GBA executable.

## Common definition contract

Definitions use UTF-8 JSON without comments or duplicate keys. Asset definitions
have `format`, integer `version: 1`, and a namespaced `id`, for example
`temple:objects/torch`. Package release versions are separate from format versions.
Definition-to-definition references use asset IDs; owned binary payload fields
(such as `image`, `mips` and `module`) use package-relative paths. A payload path
is resolved within the package that owns its definition, including after an
override. It never searches other packages by filename. Paths are case-sensitive
and use `/`. Reject absolute paths, parent traversal, duplicate normalized paths,
case-fold collisions and names that alias on supported Windows filesystems.
Directory and archive loading must resolve the same logical files; links and
reparse points cannot escape the package root.

Schema validation rejects unknown fields outside the explicitly ignored `editor`
object, missing required fields, unknown enum values and unsupported versions.
An unsupported feature is not an optional field that can be silently skipped.
Asset IDs are unique within the resolved registry; `base` is reserved for the
ROM provider. Exact ID/path grammar and length limits belong in the schema release.

Positions use original world units; headings use degrees. Geometry remains within
WOD0's signed coordinate and record-index limits; compilation rejects overflow.
Custom gameplay durations use explicit `ticks` with a 60-tick content timebase,
mapped to the simulation clock, never rendered frames. Presentation durations use
milliseconds. Original recovered timing is not rescaled by this convention.
Ticks and millisecond durations are nonnegative integers; repeating animation
frames require positive duration. Reject non-finite and out-of-range numeric
values. Fixed-point rounding, heading conversion and coordinate-axis conventions
must be specified and tested before publishing the map/object schemas.

Every format needs a published JSON Schema before being advertised as supported.
Schemas, limits and executable examples are implementation work, not supplied here.
Definitions of advanced features can exist in the design before their capability
is implemented. Packages declare required capabilities; unsupported ones fail load.

Release capabilities, schemas and limits must be listed in an engine-owned,
versioned compatibility table. A package cannot grant itself a larger capacity.
The original first-release proposal below is not the current delivery plan.
New AI/weapon operations, box collision, blended walls, textured planes and
mid-level saves are scrapped; the three selected multiplayer candidates remain.
Use the selected roadmap for future scope and consumer guides for implemented
asset overrides, maps, gameplay operations, stories, NETRICSA and audio.
Renderer fallback must retain required map capabilities; never silently turn a
fence into an opaque wall or drop its collision on an unsupported backend.

## Packages and campaign definitions

| File | Contents |
| --- | --- |
| `mod.json` | Package ID, title, author, release/engine versions, dependencies, required capabilities, asset registry and explicit overrides |
| `*.ssamod` | ZIP container with `mod.json` at root; same logical layout as a development folder |
| `*.campaign.json` | Entry map, level graph, named exits, chapters, localized names, cutscenes, unlock rules, loadouts, inventory carry and persistent variable declarations |
| `*.profile.json` | Local enabled packages and explicit ordering, selected campaign and profile version |
| `content.lock.json` | Generated resolved versions, load order and SHA-256 content fingerprints for reproducibility and future multiplayer checks |

Namespaces separate original Egypt/Rome assets even where legacy names collide.
An override maps a target asset ID to a replacement ID. Start with whole-asset
replacement, not arbitrary JSON patches. The replacement has its own registered
ID and must satisfy the target asset type and consumer requirements. Targets and
replacements must exist; reject cycles, implicit replacement chains and ambiguous
multiple replacements of the same target. Load order alone is not a conflict-resolution
policy. A profile may explicitly select one declared replacement for a target;
that selection is recorded in the lock file. Resolve once from the original
target to the selected definition. Referencing original assets
resolves them from the user's ROM rather than bundling extracted base artwork.

Dependencies must resolve before dependents, with one selected version per
package ID. Reject cycles and incompatible version requirements. Any remaining
ordering is explicit in the resolved profile; filesystem enumeration is never
the tie-breaker. The version-range grammar remains a schema-release blocker.

Content identity is independent of ZIP timestamps, compression and entry order.
Hash uncompressed file bytes, keyed by normalized relative paths; include the
manifest, registered definitions and their transitive runtime payloads. Include
selected overrides, package order and the base ROM identity in the resolved
fingerprint. Exclude the generated lock itself, save/profile files, caches and
unreferenced editor/build reports. Do not strip JSON fields for hashing: a change
to `editor` inside a runtime definition conservatively changes its file hash.
The exact manifest encoding/hash-composition algorithm must be frozen with the
lock schema; until then this is not a cross-tool reproducibility specification.

## Maps and compiled geometry

| File | Contents |
| --- | --- |
| `*.map-src.json` | Named vertices, sides, lines, sectors, heights and material assignments with stable editor IDs |
| `*.wod` | Uncompressed original WOD0 geometry, including BSP, subsectors, segments, REJECT and blockmap |
| `*.map.json` | Geometry path/hash, source-ID-to-record mappings, palette, one texture family, sky, placements, music cues, NETRICSA entry and gameplay-definition references |

The compiler produces geometry and companion metadata together. Metadata verifies
SHA-256 of the exact uncompressed `.wod` file bytes before line preparation or
any runtime mutation, then resolves line/sector indices. Never hash a prepared
or moving-sector-mutated map as the source artifact. BSP/blockmap/REJECT creation
is required authoring work; loading external WOD0 alone is not map-authoring support.
Visibility compilation must account for masked/transparent boundaries instead of
treating them as opaque occluders. Existing binary limits are enforced, not truncated.

Placements include stable instance IDs, definition IDs, XY, heading, elevation and
`floor_relative` or `absolute` elevation mode. Overrides are restricted to fields
declared overrideable by the definition. Explicit custom hazards replace original
floor-color hazard inference for custom maps.

Custom maps use one authoritative placement list in `.map.json`, including
player/respawn markers. Their compiled WOD0 thing count is zero. An original-map
importer converts things to explicit placements before compilation; it does not
leave both spawn sources active. Original ROM maps retain their legacy thing
construction and allocation order through the separate base adapter.
Custom mover/script/trigger definitions are likewise authoritative: raw legacy
line/sector/thing trigger fields cannot cause a second dispatch. The compiler and
custom runtime adapter must agree on disabled legacy dispatch and preserve the
base adapter's behavior. A legacy import must explicitly translate those events.

Floor and ceiling appearance is explicitly `color`, `sky`, or the separately
gated `material` mode in companion metadata. A color index 0 in custom metadata
means color 0, not sky or transparency. The custom renderer adapter must make
that distinction; original sector byte 0 keeps its recovered sky semantics.
All world materials resolve through the map's single selected family; missing
bindings are errors. Legacy eight-byte aliases must be unambiguous under the
original case-insensitive comparison, with no truncation-based collisions.

## Artwork and the indexed PNG profile

All runtime bitmap payloads (textures, sprite/font atlases, skies, HUD, NETRICSA
illustrations and cutscene panels) follow `indexed-png-v1`:

- Standard PNG signature; `IHDR` color type 3, bit depth 8, compression method 0,
  filter method 0 and interlace method 0. Width and height must be positive and
  within published asset limits. Reject truecolor, grayscale, other bit depths
  and interlaced images instead of silently converting them.
- Exactly one `PLTE` containing 256 RGB entries (768 bytes), in shared-palette
  order. Keep all entries even if an image uses only a few colors. Palette
  compaction and automatic index reordering are not allowed.
- Palette RGB8 entries must equal bit-replicated RGB555 channels from the selected
  palette: `(channel5 << 3) | (channel5 >> 2)`. Preserve all indices and ordering.
  Offline conversion is explicit and reported; runtime never silently reorders
  or remaps colors. Validate index compatibility after base-asset overrides too.
  RGB555 packing is `r5 | (g5 << 5) | (b5 << 10)`; bit 15 is zero. Compare images
  to the scene's immutable base palette, not a temporary damage/fade palette.
- Opaque images omit `tRNS`. Masked images contain one `tRNS` with index 0 alpha
  equal to 0 and every other index alpha equal to 255. Export a one-byte `tRNS`
  containing zero; accept lengths 1..256 if all subsequent explicit values are
  255 (omitted entries are implicitly opaque). Reject partial alpha and additional
  transparent indices. RGB values at transparent index 0 still match the palette.
- Animation uses ordinary static frame images/atlases and JSON timing. Reject
  APNG chunks (`acTL`, `fcTL`, `fdAT`); do not silently take its first frame.
- Preserve stored palette bytes and pixel indices. Do not apply gamma, ICC or
  other color-space transformations while loading; ancillary color-management
  metadata does not override the selected RGB555 palette. Canonical exports omit
  it. This is an asset-data loader rather than a color-managed image viewer.
- Validate chunk lengths, ordering and CRCs, the zlib stream, filter bytes and
  exact decompressed row count before accepting an image. All standard PNG row
  filters 0..4 are allowed. Multiple consecutive `IDAT` chunks are allowed.
  Bound dimensions, compressed input and decoded allocations with checked
  arithmetic; reject unknown critical chunks and malformed/truncated streams.
- Require a single final `IEND`, with no trailing file data. Inflation must yield
  exactly `height * (width + 1)` bytes (one filter byte plus width index bytes
  per row), with checked arithmetic and no second zlib stream or extra payload.
  Ancillary metadata is bounded like other chunks; ignored compressed metadata
  must not be inflated just to discard it.
- Decode to owned 8-bit index buffers, retaining the opaque/masked classification;
  do not expand to RGB/RGBA and then try to recover indices. Row/column-major
  adaptation is a loader detail. Compressed file size is not runtime image size.

Image transparency is authoritative. Material/sprite opacity declarations must
agree with the PNG: `opaque` requires no `tRNS`, while `masked` requires the
index-0 mask above. Mismatches are errors, not overrides of embedded transparency.
For masked artwork, index 0 draws neither color nor depth; opaque artwork draws
index 0 normally. Black is not inherently transparent. All mips/frames belonging
to one material/animation must share its palette and mask policy. Optional
`transparentIndex` is a redundant assertion fixed to 0, never an override of
`tRNS`. An opaque version of a masked image is a different payload. Glass opacity
does not expand this image profile into arbitrary per-entry alpha.

The single palette covers inherited base assets too. A custom map can reference
original artwork directly only when its source colors/index meanings match the
chosen palette. Otherwise the build pipeline must produce an explicit remapped
variant, including HUD, weapons, actors, fonts and NETRICSA illustrations.
Such generated variants may be built locally from the ROM; do not silently
reuse the original OBJ palette or introduce a second family at runtime.
For an override used by the unchanged original campaign, validation uses that
consumer's original world or OBJ palette domain. Validate every reachable use.

| Definition | Contents |
| --- | --- |
| `*.palette.json` | Exactly 256 integer RGB555 entries in `0..32767`, plus optional semantic index names |
| `*.family.json` | Material registry and original eight-character texture aliases for one family |
| `*.material.json` | Indexed PNG/mip references, world scale, wrapping, animation and opacity mode |
| `*.sky.json` | Indexed panorama, angular coverage, vertical placement and scrolling |
| `*.palette-effects.json` | Fade/flash parameters or index mappings operating on the shared palette |
| `*.font.json` | Indexed atlas, Unicode glyph mapping, rectangles, advances, baseline and kerning |
| `*.ui.json` | HUD/menu layout, anchors, fonts, artwork and registered game-value bindings |

Material modes are `opaque`, `masked` and (later) `blend`. Blend has a constant
opacity; its optional cutout mask comes from the same PNG `tRNS` rule. Partial
alpha in the PNG remains forbidden. Strict indexed output uses a deterministic
blend table that maps the result into the same active palette; no independent
RGB texture or palette is introduced. Masked mip generation must preserve cutouts.
Imported lower-resolution images must use the identical palette/index ordering.
Palette effects update the one shared scene palette and restore its base state;
they do not revalidate PNG colors against every transient palette. Rebuild or
invalidate palette-derived blend/effect caches when that palette changes.
New cutscene palette changes occur only after the previous scene is fully hidden;
crossfading two independently paletted scenes is outside the single-palette profile.

Example material:

```json
{
  "format": "ssa.material",
  "version": 1,
  "id": "temple:materials/fence",
  "image": "textures/fence.png",
  "mips": ["textures/fence-half.png", "textures/fence-quarter.png"],
  "worldUnitsPerTexel": 2,
  "opacity": {"mode": "masked", "transparentIndex": 0},
  "wrapU": "repeat",
  "wrapV": "clamp"
}
```

Fences use two-sided middle textures plus explicit extension metadata. Original
BE60 does not supply this drawing path. Transparent texels write neither color nor
depth; actors/scenery must remain visible through holes. Collision is a placement
policy separate from material opacity. Movement/sight/shot blocking is geometric,
not a per-texel collision mask: texture holes do not automatically let shots pass.
Collision against individual bars requires authored geometry. Animated walls and
fences remain candidates. Glass, textured floors/ceilings and per-pixel fence bullet
masking are scrapped; existing fence collision/rendering semantics remain.

## Sprites, props and gameplay definitions

| File | Contents |
| --- | --- |
| `*.sprite.json` | Indexed PNG atlases, frame rectangles, pivots, world dimensions, directional views and optional mip references |
| `*.animation.json` | Named frame sequences, explicit durations, loop/hold behavior and named events |
| `*.object.json` | Prop sprite/animation, collision, interaction, optional health, destruction effects and drops |
| `*.pickup.json` | Artwork, amount, inventory effect, eligibility, sounds, messages and discovery events |
| `*.enemy.json` | Health, movement, collision, animations, behavior, attacks, rewards and dossier |
| `*.weapon.json` | View/HUD sprites, ammunition, modes, firing/switch timing, damage, sounds and projectiles |
| `*.projectile.json` | Movement model, speed, collision, damage, impact effects, bounce and lifetime |
| `*.effect.json` | Particle/debris artwork, velocity ranges, lifetime, animation and sound |
| `*.behavior.json` | Typed state machine for AI or interactive props |
| `*.loadout.json` | Health, armor, weapons, ammunition and selected weapon |

Collision shapes: `none`, `cylinder` (radius/height), later `box` (half-extents/
height) and `oriented_box` (box/yaw). Separate policies control players, enemies,
hitscan, projectiles and sight. Cylinder is the first implementation target.
Decorations do not require combat slots; registered colliders require stable
ownership and consistent movement/ray integration. Damage is opt-in for props.
Animation events reference registered operations, not native code or raw addresses.
The current 100-slot entity pool and 128-unit collision broadphase assumptions
cannot be bypassed just by assigning namespaced IDs. Collider bounds, actor budgets
and compatible behavior operations must be checked by the advertised capability.
Reference: `include/ssa/entity_pool.h`, `include/ssa/world.h` and `src/spawn.c`.

## Scripts and interactions

| File | Contents |
| --- | --- |
| `*.script.json` | Typed actions: spawn, wait, movers, locks, cues, variables, objectives and exits |
| `*.trigger.json` | Event source, conditions, actions, activation count and cooldown |
| `*.mover.json` | Sector, floor/ceiling, endpoints, speed, initial state, locking and hazard/obstruction policy |
| `*.objective.json` | Localized description, activation/completion conditions and rewards |
| `*.secret.json` | Discovery condition, notification, count and rewards |
| `*.hazard.json` | Region/sector, damage/lethality, interval and eligibility |

Events include region entry/exit, use, pickup, death and objective changes.
Conditions are bounded typed expression trees, not executable JavaScript strings.
Custom execution state (instruction/state, timers, variables and instance IDs) is
serializable for saves. New behavior operations require explicit engine support.
The original ROM script adapter retains its recovered ordering and behavior.
Before custom scripts are publishable, specify opcode/condition schemas, per-tick
work and queue limits, event ordering, zero-delay/yield rules, variable types and
overflow behavior, allocation-failure policy and callback mutation boundaries.
These are open execution-contract items, not freedom for different loaders to
choose incompatible defaults. Pending events and deterministic ordering must be
included in snapshots, not just current instruction counters.

## Audio

XM remains the initial tracker choice; no alternative tracker format is adopted
by this update. The user asked whether another format fits better. Evaluation:

| Choice | Fit |
| --- | --- |
| XM | Practical bounded tracker format with embedded samples, mapped instruments, envelopes and loops; adequate for custom sampled/chiptune arrangements |
| IT | Adds note actions, note/sample mapping controls and filters; useful authoring flexibility, but more playback behavior and no intrinsic MP2K/PSG fidelity |
| S3M | Sample and OPL2 FM instruments; OPL2 is not the original GBA PSG, so this hybrid is not a fidelity shortcut |
| MOD | Restrictive baseline sample/instrument control, no advantage for preserving the original instrument behavior |
| Native sequence/bank assets | A possible future route through the recovered PCM/PSG engine; closest architectural fit, but requires external relocatable data, authoring/import tools and validation, and is not a standard tracker format |

Original audio uses MP2K-style sequence and instrument data (see `src/audio.c`),
not XM or IT. A sample-based module can approximate PSG timbres; changing the
module extension cannot recover live GBA pulse/wave/noise behavior. Do not claim
lossless conversion of the original soundtrack into a tracker module.

| File | Contents |
| --- | --- |
| `*.xm` | FT2-compatible XM 1.04 module with embedded samples/instruments |
| `*.music.json` | Module reference, fixed playback profile, gain, loop policy and optional order/row cue names |
| `*.wav` | RIFF WAVE signed 16-bit PCM; mono positioned sounds, mono/stereo non-positioned sounds and voice |
| `*.sound.json` | Sample references, gain, pitch/variant selection, priority, voice limit and looping |
| `*.emitter.json` | Sound reference, radius/attenuation, looping and activation |
| `*.soundzone.json` | Ambient assignments and transition rules for regions |

XM profile `ft2-v1`: at most 32 channels; embedded mono 8/16-bit samples; standard
FT2 envelopes, effects and sample loops. No plugins, external instruments, MIDI
output, or compressed/stereo-sample extensions. Module orders/effects define
musical flow; wrapper policy selects repeat or finish. Exact playback/finish
semantics and resource limits must be tested with the selected decoder before
release. The playback profile is fixed, not guessed solely from tracker names.
Existing ROM music stays on its current sequencer and Original/SoundFont/MIDI
policies; custom XM is sampled module playback and does not inherit PSG-to-GM
instrument replacement. Both obey user music volume, mute, pause and transitions.
Original calibration/gains are not blindly applied to imported modules.

Keep pre-level map, gameplay, boss, chapter and ending cue assignments separate.
Pre-level start music must not leak into ongoing gameplay. WAV effects and voice
are allowed; WAV/OGG soundtrack playback is not.

Audio freeze blockers: the selected XM decoder/version, exact FT2 effect profile,
end-of-song versus intentional pattern-loop behavior, cue seeks (including effect
state), voice/sample memory limits, and snapshot/resume strategy. A runtime seek
cannot merely set the order/row and assume earlier instrument/effect state is
reconstructed. WAV needs explicit allowed sample rates, RIFF/fmt/data rules,
resampling policy and loop-point units/bounds. Tracker tempo ticks are separate
from 60Hz gameplay ticks. Subtitle/voice timing uses the audio playback position
when attached to a voice cue, not an independently drifting render clock.

## Cutscenes, NETRICSA and text

| File | Contents |
| --- | --- |
| `*.cutscene.json` | Image/text panels or in-engine timeline, music/voice, timing, transitions, skip and replay rules |
| `*.camera.json` | Camera keyframes, pose, FOV, interpolation and target tracking |
| `*.subtitles.json` | String IDs and start/end milliseconds relative to a voice cue or timeline |
| `*.netricsa.json` | Level description, strategic/tactical sections, illustrations, objectives and registered statistic bindings |
| `*.dossier.json` | Weapon/enemy/object entry, illustrations, text, discovery and journal policy |
| `locales/<language>.json` | String dictionary with language tags and declared fallback |

Introductions mean text/image cutscenes, not NETRICSA introductions. Cutscenes
may occur before/after maps, between chapters and at ending. Rules distinguish
normal entry, retry, replay and direct start. Manual/timed panels, fades, voice,
subtitles and later in-engine camera/action timelines share this content system.
Full-screen scenes select one palette; overlays inherit the map's palette.
Localized text uses a bounded rich-text vocabulary, not HTML. Statistics bind to
registered counters; arbitrary code is not a text/statistic expression format.
Campaign-owned journal state includes dossier discovery and read/unread flags.

## Persistence, tools and delivery

| File | Contents |
| --- | --- |
| `*.progress.json` | Campaign unlocks, variables, journal state and totals |
| `*.save.json` | Versioned mid-level snapshot of players/entities, movers/scripts, RNG, progression and resolved content identity |
| `*.editor.json` | Editor viewport, layers, selection and other authoring state |
| `build-report.json` | Validation diagnostics, resource usage, palette conversions and hashes |
| `schemas/*.schema.json` | Published machine-readable definition schemas |

Saves use stable IDs, not pointers/transient pool indices, and content fingerprints
to detect incompatible changes. Snapshot completeness and version migration need
dedicated implementation; a format name alone does not provide mid-level saving.
Base progress/settings retain existing compatibility. Runtime caches are disposable
implementation details, not authored formats.

Snapshot capture occurs at a documented quiescent simulation boundary. Include
pending events, entity allocation/update ordering, animation/interpolation state,
RNG and relevant presentation/audio resume state, not only gameplay values.
Loading validates content identity and reconstructs owners/references before
publishing the restored session; a failed load must not partially replace the
current session. Define atomic save/progress writes, schema migrations and the
policy for content-fingerprint mismatch before advertising persistence support.
No best-effort loading of an incompatible mid-level snapshot by default.

Planned tools include source-map compilation, package validation/building, visual
placement, palette/material previews, collision overlays and script inspection.
Hot reload validates first and swaps at a safe boundary; structural changes can
require restarting a level. Future multiplayer verifies resolved package content.

Implementation order: asset provider/overrides and indexed PNG validation; external maps,
campaigns and progress; tracker audio/cutscenes/NETRICSA; movers/scripts/props;
masked surfaces; advanced gameplay, save snapshots and editing tools. A two-map
sample campaign demonstrates progression and the supported capabilities, with
focused regressions and manual playtesting rather than automatic campaign gates.

## Requirements before freezing v1

The first implementation can proceed in slices, but independent authoring tools
cannot yet use this document as a complete interoperable specification. Required:

| Open item | Needed definition/evidence |
| --- | --- |
| Schemas and identity | Required/optional fields, defaults, ID/version/path grammar, coordinate conversions, JSON numeric precision and dependency ranges |
| Limits and capabilities | Concrete image/audio/package/JSON limits; map and runtime budgets per backend; allocation failure policy; accepted compression methods for ZIP |
| Maps | Source topology/winding rules, empty/root BSP cases, conservative REJECT generation, side/sector metadata, custom-adapter dispatch and spawn ownership |
| Materials | Exact mip sizes/counts, sprite atlas bounds/directions, UV/pegging and fence height rules, palette-blend quantization/ties and draw ordering |
| Execution | Typed opcode/condition catalogue, scheduling, pause clocks, event budgets, deterministic state and spawn failure behavior |
| Audio | Decoder/profile fixtures, loop/end/seek rules, RIFF/sample constraints and resume semantics |
| Presentation | UI coordinates/scaling, text markup, glyph fallback, cutscene skip/transition cleanup and palette ownership |
| Persistence/content identity | Exact lock hashing/encoding, dependency selection, snapshot coverage/migration and atomic writes |

Original binary maxima are not sufficient runtime budgets. For example the
current WOD0 loader accepts a size stored as a 16-bit word count (at most 262140
bytes), while the original scene has a 100-wall command limit, movers have 25
records and the recovered script VM has five active slots. Some limits depend
on the view or execution path. The compatibility table must distinguish format
limits from backend/runtime limits and describe explicit failure behavior.
Do not enlarge or ignore them without a separately validated implementation.

Acceptance fixtures must cover valid and rejected assets, directory/archive
equivalence, duplicate/conflicting overrides, unchanged original content, one-
palette inheritance, opaque versus masked index 0, fences behind/in front of
actors, live palette changes, failed loads and save/resume when supported.
These are required future tests, not test results claimed by this document.

## References

- [Original map layout](map-assets.md)
- [Texture archives](texture-assets.md) and [bindings](map-texture-bindings.md)
- [Original palette sources](sprite-assets.md) and [actor assets](actor-assets.md)
- [Audio recovery](audio.md) and [audio settings](audio-settings.md)
- [PNG specification](https://www.w3.org/TR/png-3/)
- [PNG palette transparency](https://www.w3.org/TR/png-3/#11tRNS)
- [OpenMPT module format comparison](https://wiki.openmpt.org/Manual:_Module_formats)
- [OpenMPT XM format notes](https://wiki.openmpt.org/Development:_Formats/XM)
