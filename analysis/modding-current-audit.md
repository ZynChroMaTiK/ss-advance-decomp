# Modding support audit — current implementation

Later implementation updates: [runtime packages](modding-runtime-packages.md),
[static map previews](modding-map-preview.md),
[campaign previews](modding-campaign-preview.md),
[package linking](modding-package-resolution.md), and
[original wall texture overrides](modding-texture-overrides.md) supersede the
runtime-status claims below. The findings and evidence remain the audit snapshot.

Date: 2026-10-24. Audit of the implementation after the
[SSA ZIP follow-up](modding-support-followup.md). This report supersedes earlier
implementation assessments for current status; earlier evidence remains historical.

**Verdict: partial authoring support, not playable mod support.** The editor can
create and edit indexed artwork, map sources and draft definitions, validate
selected constraints and exchange authoring projects. The native game still loads
ROM assets. There is no WOD0 compiler, runtime package exporter or game-side mod
asset provider. A passing draft validation explicitly returns `runtimeReady: false`.

## Findings

P1 means author data can be overwritten. P2 means a reproducible workflow failure,
validation gap or incomplete enforcement of the requested editor scope.

### C01 — P1: generated resources can overwrite registered author content

**Reproduced.** Register a valid locale definition at `resources.zip`. Validation
passes. Refresh Resources replaces that file with the generated texture ZIP and
reports success; subsequent validation fails decoding the registered definition.
The successful commit discards its journal, so this operation provides no retained
recovery copy. The fixture retains another copy of its locale only to measure the
overwrite; the registry is allowed to point at the overwritten path.

The generator writes `resources.zip` and per-family resource paths without checking
whether they are owned by author content. Reserving only `authoring-index.json`
does not protect these outputs. Reserve all generated destinations and reject
collisions, including case/path aliases, before mutation.

Source: [resource_updates](../editors/slade-ssa/backend/ssa_tool.py#L263).
Probe: `generated_resource_overwrites_registered_definition`.

### C02 — P2: recovery cannot handle journal preparation or cleanup interruptions

**Reproduced in isolated states and fault injection.** A transaction directory
with a backup but no `journal.json` blocks validation and editing. Recover then
raises `FileNotFoundError`. This state is possible between backup creation and
journal publication. It is also possible after commit: injecting failure in
directory cleanup leaves changed content and a transaction directory without
metadata, with the same unrecoverable-through-the-command lock.

Use explicit preparation/commit states and idempotent cleanup/recovery. Preserve
the distinction between an unpublished transaction and a completed transaction.
The existing rollback test only covers failures after metadata publication.

Source: [commit_files and recover](../editors/slade-ssa/backend/ssa_tool.py#L217).
Probes: `interruption_before_journal_publication`, `cleanup_failure_after_commit`.

### C03 — P2: definition and map creation are not transactional

**Reproduced with write/serialization failures.** If writing the manifest fails,
Add Definition leaves an unregistered file; retry reports that the asset exists.
If source-map serialization fails, New Map leaves a registered definition pointing
to a missing source; retry likewise fails. Neither operation uses the multi-file
transaction mechanism. Stage all outputs and publish them together, with a
recoverable, retryable failure result.

Source: [add](../editors/slade-ssa/backend/ssa_tool.py#L105),
[new_map](../editors/slade-ssa/backend/ssa_tool.py#L133).
Probes: `definition_creation_partial_failure`, `map_creation_partial_failure`.

### C04 — P2: export and import disagree about the project size limit

**Reproduced with a scaled limit.** Export budgets project files, then adds
`authoring-index.json`. Import counts that index against the same total limit.
Consequently, an export near the limit succeeds but cannot be imported.
The fixture uses a 554,816-byte limit; it is not a 256 MiB stress test.
Define one accounting rule for export and import, including generated metadata.

Source: [pack/unpack](../editors/slade-ssa/backend/ssa_tool.py#L536).
Probe: `export_import_limit_disagreement`.

### C05 — P2: selecting a valid family cannot repair a missing selected family

**Reproduced.** A manifest with a missing `editor.family` passes validation.
Selecting an existing family then fails with “missing editor texture family”.
`resource_updates` reads the old manifest instead of the staged replacement and
rejects the stale selection before the caller can apply the requested selection.
Validate editor references and generate resources from the effective staged manifest.

Source: [resource_updates/refresh_resources](../editors/slade-ssa/backend/ssa_tool.py#L263).
Probe: `cannot_switch_away_from_missing_editor_family`.

### C06 — P2: map field types and semantic constraints are incomplete

**Reproduced.** Draft validation accepts `blocking = "false"`, `type = true`,
placement height `1e100`, and an unknown elevation policy. It also accepts a line
whose distinct vertex indices have identical coordinates. The latter belongs to
the already-disclosed unfinished topology validation; the other cases are missing
field checks that can be enforced before compilation exists.

Require exact boolean/integer types, bounded coordinates and enumerated elevation
policies. Complete topology checks before treating source validation as a compiler
admission gate. Preserve stable IDs through editor structural operations and test
split/merge/copy/undo separately; current ID assignment is not proof of that behavior.

Source: [map validation](../editors/slade-ssa/backend/map_source.py#L125).
Probes: `string_blocking_flag`, `boolean_placement_type`,
`unbounded_placement_height`, `unknown_elevation_policy`, `coincident_line_vertices`.

### C07 — P2: published schemas and backend validation disagree

**Reproduced.** Material opacity alpha `2` passes backend validation despite the
generated schema maximum of `1`; a cutscene subtitle array passes despite its
schema string type. An unresolved companion placement, malformed behavior state
payload/missing initial state, and an unknown script opcode also pass.

The warning about unfinished nested semantics is accurate, but these examples
prevent using “pass” as complete asset validation. Share authoritative constraints
between schemas and backend checks, then resolve every typed reference and nested
graph. Do not expose unsupported gameplay definitions as runtime-ready content.

Source: [schema constraints](../editors/slade-ssa/backend/catalog.py#L93),
[definition checks](../editors/slade-ssa/backend/definition_checks.py#L36).
Probes: `blend_alpha_outside_schema`, `subtitle_payload_wrong_type`,
`unresolved_companion_placement`, `malformed_behavior_states`, `malformed_script_actions`.

### C08 — P2: SSA-only editor restrictions are incomplete

**Source-confirmed; not reproduced through the running GUI in this audit.** Normal
archive opening rejects WAD, as the previous native regression confirms. However,
`ArchiveManager::openBaseResource` still constructs WAD archives from persisted
base-resource configuration, and initialization invokes that path. The claim that
all legacy archive entry points are removed is therefore too broad.

The graphics panel also retains working X/Y offset controls, while the SSA PNG
save path rejects nonzero offsets and directs users to JSON pivots. This is a
reachable authoring control with no supported SSA save result. Remove it or bind
it to the actual sprite definition rather than PNG metadata.

Source: `tools/slade-ssa/src/Archive/ArchiveManager.cpp:184,813,836` and
`tools/slade-ssa/src/MainEditor/UI/EntryPanel/GfxEntryPanel.cpp:185,1119,1135`;
[SSA save restriction](../editors/slade-ssa/overlay/src/MainEditor/SSA/SSAIntegration.cpp#L360).
Make fixes in the tracked patch/overlay, not only the ignored upstream checkout.

## Coverage of the requested modding scope

| Area | Available now | Still required |
| --- | --- | --- |
| Packaging | Project directory, indexed `.ssaproj` export/import, SSA ZIP source/resource containers | Above safety fixes; `.ssamod` export, dependency/override resolution, runtime package admission |
| Maps | SLADE SSA configuration, editable UDMF ZIP, stable-ID assignment, partial interchange checks | Original WOD0 import, topology/BSP compilation, full structural editing fidelity, custom map loading |
| Campaigns | Editable definitions and selected map references | Campaign selection, progression, transitions, unlock/loadout rules and persistence in the game |
| Original asset replacement | Draft registry/override contract; unsupported nonempty overrides rejected | ROM asset browsing/extraction, stable replacement identities, provider and compatibility checks |
| Textures/families | Indexed PNG8, exact RGB555 palette, one family per map, isolated family resource ZIPs | Complete reference/consumer validation, material compilation, runtime replacement |
| Palette | Shared project palette, strict image checks, explicit migration with backup | Recovery fixes and complete consumer consistency; retain the user's single-palette policy |
| Sprites/animation | Indexed painting, draft frames/pivots/sequences, selected bounds/timing checks | Frame/pivot/timeline tools, compiled sprite assets and runtime animations |
| Props with/without collision | Object definitions and selected collision-size checks | Custom actor registration, collision/lifecycle/interaction adapters and game tests |
| Transparent fences/material effects | Masked image profile and draft opacity metadata | Renderer, visibility, ray/collision and material behavior; original-format feasibility is not established by an image format |
| Skies/palette effects | Draft definitions | Runtime bindings, preview and complete validation |
| Music | Restricted FT2 XM structural validation and assignments; OpenMPT workflow | Decoder/playback, timing/effect parity, loops/cues, original music replacement and game integration |
| Sounds/voice/ambience | PCM16 WAV checks and draft sound/emitter/zone definitions; Audacity workflow | Runtime mixer bindings, spatial/loop behavior, voice limits and replacement |
| Cutscenes | Image/text panel definitions and selected duration/reference checks | Authoring preview, playback, skip/replay/transition policy, camera/subtitle execution |
| NETRICSA | Level-data and dossier templates with selected illustration checks | Runtime pages, discovery/objectives/statistics bindings and layout preview |
| Gameplay | Templates for enemies, weapons, pickups, projectiles, effects and loadouts | Complete nested schemas, typed graphs, runtime adapters and deterministic behavior |
| Scripts/world interactions | Script/trigger/mover/objective/secret/hazard templates | Opcode contract, compiler/VM integration, limits, execution and diagnostics |
| UI/fonts/localization | Templates and selected glyph/image checks | Text layout, fallback/translation validation, runtime UI/font replacement |
| Saves/hot reload | Draft design | Content identity, save migration, safe reload boundaries and diagnostics |
| Multiplayer mod content | Existing original-content arena implementation remains separate | Package identity agreement, custom-map/content admission and deterministic custom behavior |

The native initialization still requires the 8 MiB ROM and level indices 0..15,
then loads maps, textures, sprites and other data through ROM loaders:
[native_game.c](../src/native_game.c#L956). None of the draft asset templates
establishes end-to-end game support. Mixed texture sets and independent material
palettes/RGB assets remain outside the requested scope.

## Evidence and limitations

- **35 existing backend tests pass** in this audit, including previous fixes for
  indexed images, archive integrity, family isolation, rollback and malformed inputs.
- **19 isolated observation cases** were run: the baseline, a palette rejection
  positive control and 17 defect/gap cases. These are observations, not 19 passing
  acceptance tests. Faults were injected only into temporary audit projects.
- [Machine-readable results](modding-current-audit.json) contain each outcome and
  the baseline test log. Reproduce with `python scripts/audit-modding-current.py`.
- The earlier native result at `2026-10-24T11:30:09Z` passed. Both the current
  executable and `ssa-editor.zip` hashes match that report. Its normal map-window
  test covers Open/Save; it does not establish normal-window Save As coverage.
- The existing running SLADE session was left untouched. No native GUI rerun,
  build, runtime playtest or original-ROM modification was performed for this audit.
- Further native checks should cover generated-resource/archive edit protection,
  indexed-package edits, project-to-project resource isolation, native/backend ZIP
  admission consistency, and the remaining subdialogs/shortcuts. These are coverage
  gaps, not additional reproduced defects in this report.

## Recommended implementation order

1. Reserve generated paths and prevent author-content overwrites.
2. Complete transaction states/recovery; include asset and map creation. Align
   export/import limits and repair effective-manifest family selection.
3. Unify schemas and validation; finish typed references, map field checks and
   capability admission while preserving the single-palette/one-family policy.
4. Finish the SSA-only UI restrictions and native workflow regressions.
5. Implement WOD0 compilation plus the native asset provider; load one custom room
   in the actual game before expanding the runtime surface.
6. Add a two-map campaign and one validated original-asset replacement, then
   sprites/collision/fences, audio, cutscenes/NETRICSA, gameplay and persistence.

This audit adds probes and evidence only. It does not fix the findings or change
gameplay, networking, editor implementation, original assets or user projects.
