# Modding support implementation audit

Follow-up: [implementation fixes and SSA ZIP workflow](modding-support-followup.md).
The findings and observations below describe the pre-fix audit snapshot.

Date: 2026-10-24. Scope: the draft format contract, SLADE SSA source changes,
Python backend, build/launch/package scripts, existing tests and game integration
boundaries. This supplements the earlier [contract audit](modding-format-audit.md).
It does not audit unrelated native gameplay or certify every upstream SLADE path.

## Verdict

**Partial authoring support; no end-to-end playable mod support.** The development
editor implements useful image and map-source editing, but validation and export
have reproducible defects. The native game still loads the original ROM content.
The 35 definition templates are not 35 implemented engine features or visual
editors. Existing README warnings and `runtimeReady: false` accurately disclose
this distinction; a successful draft validation is not runtime certification.

All findings below are open. This audit changes no editor/game implementation.
It adds isolated probes, their observations and this report.

## Reproduced findings

Severity uses P1 for broken authoring artifact integrity/recoverability and P2
for validation, portability and workflow defects. Runtime absence is recorded
separately as a release blocker, rather than a regression in existing support.

### A01 — P1: Export can omit or replace registered content

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), `pack`, lines 409–425.
The validator accepts a registered PNG payload named `images/wall.bak`; export
then omits it through a suffix exclusion. A registered locale definition at
`authoring-index.json` also validates, but export replaces its bytes with the
generated archive index. Both commands succeed, producing an archive whose
registry no longer describes the included content. Source files are unchanged.

Reproductions: `registered_payload_omitted_from_archive` and
`registered_definition_replaced_by_generated_index`.

Fix: reserve generated names before authoring/export; enforce payload formats
and extensions consistently; derive required archive membership from validated
references. Reject any exclusion that would remove a registered/transitive
payload. Reopen the completed archive and verify registry closure and hashes.

### A02 — P1: Failed palette migration leaves inconsistent project resources

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), `apply_palette`, lines
166–197. Image files and palette JSON are replaced before resource generation.
A duplicate texture alias in another family makes the final refresh fail after
those writes: the palette and images change, while `resources.pk3` retains the
previous palette. A backup exists, so the result is recoverable, but the failed
operation has already altered the project. This is a predictable preflight
failure, beyond the documented limitation of per-file atomic writes.

Reproduction: `failed_palette_migration_mutates_project`.

Fix: build and validate all resulting images, definitions and resources in
staging before committing; use a recovery journal or rollback for interrupted
multi-file commits. Keep the backup and provide an explicit restore path.

### A03 — P2: Separate texture families collide in global editor resources

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), `refresh_resources`,
lines 200–218. Validation accepts two families with the same alias, each usable
independently by a map, but resource generation rejects their shared alias.
The generator combines all families into one global alias dictionary.

Reproduction: `same_alias_in_separate_families`.

Fix: build/select resources for the map's chosen family, or maintain isolated
resource namespaces. This does not request mixed texture families: each map
still uses exactly one family and the shared palette policy remains unchanged.

### A04 — P2: Manifest and nested definitions are not contract validation

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), `manifest` and `validate`;
[catalog.py](../editors/slade-ssa/backend/catalog.py), `schema` and `REFERENCES`.
Generated schemas mostly describe top-level shapes, and the Python validator
implements a separate limited set of checks. The probes accept:

- Unknown manifest fields, nonexistent required capabilities and unresolved
  dependencies/overrides.
- Boolean format versions and fractional negative lifetime ticks.
- Missing campaign maps/chapter cutscenes and nonexistent animation frame names.
- Negative collision dimensions and out-of-atlas font glyph rectangles.
- Missing NETRICSA illustrations and a cutscene panel with a nonexistent image
  and negative duration. A nested `../missing.png` string is accepted because
  it is not validated; this is not evidence of a filesystem escape being executed.

Reproductions: `manifest_unknown_and_unsupported`, `boolean_format_versions`,
`dangling_campaign_edges`, `missing_animation_frame`, `negative_collision_bounds`,
`fractional_timing`, `invalid_font_glyph`,
`invalid_cutscene_and_netricsa_payloads`.

Fix: freeze nested schemas and capability/version rules, distinguish integer
fields from numbers and booleans, and traverse the full typed reference/payload
graph. Unknown required capabilities must fail. Unavailable runtime checks should
remain explicitly unsupported rather than being represented by shallow success.

### A05 — P2: Invalid map-source semantics pass validation

[map_source.py](../editors/slade-ssa/backend/map_source.py), `parse`, lines 113–144;
[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), map checks, lines 329–348.
A vertex without its X coordinate, an invalid floor-color proxy and an unresolved
`user_ssa_trigger` all pass. Coordinates are checked only when present, and
arbitrary `user_ssa_*` properties bypass the ordinary field allowlist.

Reproductions: `missing_vertex_coordinate`, `invalid_floor_proxy`,
`unresolved_map_trigger`.

Fix: require the necessary fields per block, enumerate typed SSA properties,
validate every line/sector/placement reference and surface mode. Topology, BSP,
visibility and actual runtime capacity validation remain additional compiler work.

### A06 — P2: Malformed inputs escape structured validation

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), lines 290, 298 and 394–403;
[png_profile.py](../editors/slade-ssa/backend/png_profile.py), PNG decompression.
An integer `format` raises `AttributeError`, a huge JSON integer raises
`OverflowError`, and a CRC-valid PNG containing invalid deflate raises
`zlib.error`. These abort validation instead of returning asset-specific errors.

Reproductions: `nonstring_format`, `oversized_json_integer`, `corrupt_png_deflate`.

Fix: validate types before string/numeric operations, bound integers without
converting them to floats, and translate decoder errors into the validation error
model. Exercise the CLI as well as direct calls; do not swallow unrelated internal
programming errors under a generic successful result.

### A07 — P2: Mip paths bypass exact-case checks

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), lines 391–394.
On Windows, `images/WALL.png` resolves to `images/wall.png` in a mip list and
passes. Primary payloads use the exact-case file inventory; mips do not. The
result violates the contract's case-sensitive paths and can fail after export or
on a case-sensitive filesystem.

Reproduction: `wrong_case_mip_path` (Windows-specific observation).

Fix: route every nested payload through the same canonical path resolver and
exact-case check. Also finish the unresolved mip count/dimension contract.

### A08 — P2: Material transparent-index assertion is ignored

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), material opacity checks,
lines 376–379. A correctly masked index-0 PNG with
`opacity.transparentIndex: 99` passes. The PNG codec enforces index-0 masking,
but redundant material metadata can contradict it.

Reproduction: `contradictory_transparent_index`.

Fix: permit only the contract's fixed index 0 assertion, or remove that redundant
field consistently from schemas/templates. This is separate from missing fence
rendering and collision support.

### A09 — P2: Positioned sound assignment accepts stereo data

[ssa_tool.py](../editors/slade-ssa/backend/ssa_tool.py), `validate_audio`, lines
235–260. A definition marked `spatial: "mono"` passes with a two-channel PCM16 WAV.
The structural checker permits mono/stereo without consulting the assignment,
despite the contract requiring mono positioned sounds.

Reproduction: `stereo_positioned_sound`.

Fix: return audio metadata from structural decoding and validate channel count
against the sound's spatial mode. Freeze the accepted sample-rate and memory
limits before selecting a runtime mixer/import path.

## Coverage against the requested feature set

| Area | Present | Missing or blocked |
| --- | --- | --- |
| Project/editor | Pinned SLADE source variant, Windows build, SSA menu, Python bridge, project creation and 35 editable definition templates | Complete typed forms, comprehensive diagnostics and hardened failure/recovery behavior |
| Maps | SSA UDMF configuration, starter-room WAD, basic indices/IDs, family/placement checks; prior native round-trip test | Original WOD0 import/export compiler, topology/BSP/visibility generation, source-to-record mapping and runtime budgets |
| Map editing identity | Missing stable IDs assigned on save; duplicates rejected by backend | Automatic copy/split/merge reference retargeting and undo/redo preservation tests; current patch retains existing duplicate IDs |
| Campaigns | Registry and editable campaign/map definitions | Custom selection, progression, exits, loadout/carry rules and game loading |
| Textures, skies and palettes | Indexed PNG creation/codec, native strict image writer, RGB555 palette editing/migration, aliases/previews | A02/A03/A07/A08; composite-to-SSA compilation, complete consumer closure including inherited HUD/weapons, derived-cache integration |
| Sprites and animation | Image editing, atlas rectangle checks, animation duration checks, sprite/object definitions | Frame/pivot/timeline GUI, frame-name closure, custom actor rendering/animation bindings |
| Props with/without collision | Collision shape declarations and editable placements | Bounds enforcement and engine integration for custom props/colliders; no proven custom runtime behavior |
| Transparent fences | Index-0 masked image assets and material metadata | Two-sided masked middle surfaces, visibility/depth ordering, supported-backend rendering and independent geometric collision/shot policy |
| Original asset replacement | Manifest override fields and `base:` reference placeholders | ROM asset browser/import, typed base registry, dependency/override resolution and actual provider replacement |
| Gameplay definitions | Enemy, weapon, projectile, pickup, behavior, script, trigger, mover, hazard, secret and objective templates | Complete semantics, ordering/budgets, native adapters, event execution, state ownership and determinism tests |
| Music | XM `ft2-v1` structural checks: bounded patterns/instruments, embedded mono samples and supported commands | Pinned decoder, audible/timing fixtures, cue/loop/end/seek behavior, game playback and replacement; original ROM music remains separate |
| Sound/voice | PCM16 WAV structure checks; sound/emitter/zone/subtitle definitions | A09, spatial playback, voices/limits, cue bindings, subtitles and snapshot/resume integration |
| Cutscenes and NETRICSA | Image/text panel, camera, dossier and level-data templates | Nested asset checks, previews and game-side execution/lookup; original story panels do not consume these definitions |
| Fonts, UI, localization | Definitions and indexed atlas support | Glyph/layout/binding validation, previews, runtime loading and fallback semantics |
| Packaging | Deterministic `.ssaproj` authoring ZIP and source hash index | A01, playable `.ssamod` export/loading, dependency solver, content lock and engine capability admission |
| Saves and development | Backup before palette migration; explicit resource refresh | Custom campaign progress, snapshots/migrations, safe reload ownership and live structural hot reload |
| Multiplayer | Existing original-map arena implementation | Custom content admission, matching resolved-content fingerprints, modded deterministic state and peer compatibility checks |

The chosen constraints remain: one family per map, one shared palette per scene,
restricted indexed PNG, tracker XM and PCM16 WAV. No mixed texture sets,
independent material palettes or RGB runtime textures are introduced. SLADE
remains the image/map/resource editor; OpenMPT and Audacity remain the selected
external audio tools. No additional art or modeling application is required here.

## Runtime release blocker and source-level risks

[native_game.c](../src/native_game.c), lines 956–966, requires the 8 MiB ROM,
admits level indices 0–15 and directly loads ROM maps, textures, sprites, skies,
animations and rules. Campaign paths remain tied to the original twelve maps.
Searches of `src`, `include`, `platform` and CMake found no integration for
`.ssamod`, `mod.json`, `ssaproj`, `ft2-v1` or a mod loader. Therefore none of the
external authoring definitions presently make a playable custom level/campaign.
Adding filenames or templates cannot supply this missing adapter.

Two additional source-level workflow risks were identified but not exercised:

- `launch-slade-ssa.ps1 -Project` forwards the path through stock archive opening;
  it does not use the SSA reopen path that loads generated map resources. Test a
  fresh application profile to confirm automatic resource loading on this path.
- The native bridge uses synchronous `wxExecute` without a cancellation/timeout
  path. Test large projects and helper failure without losing unsaved work.

Native strict PNG writes and Python validation use separate implementations.
Their acceptance boundaries need a common negative-fixture corpus and ordinary
interactive import/save tests. The current native fixture is narrower than all
possible editing operations. No untested native codec exploit is claimed.

## Evidence and limitations

- All **19 existing Python tests pass** in this audit.
- [audit-modding-support.py](../scripts/audit-modding-support.py) ran **22 isolated
  cases**, comprising one valid baseline and 21 adversarial/workflow observations.
  Invalid input returning `pass` records a finding, not a successful acceptance
  test. The script exits according to the baseline suite, so its zero exit status
  must not be treated as release approval.
- Full results: [modding-support-audit.json](modding-support-audit.json).
- The existing [native validation report](slade-ssa-validation.json) records a
  successful native configuration/PNG writer test and Python-bridge map round
  trip at 2026-10-24T10:52:17Z. The current executable SHA-256 matches that report.
  These native tests were not rerun: an existing SLADE session was left untouched
  to avoid single-instance forwarding into the user's editor.
- Source/build pins, packaging scripts and license-copy behavior were inspected.
  No fresh clean-checkout build, Linux/macOS run, manual editing session, audio
  listening test, modded multiplayer test or campaign playthrough was performed.
- Temporary fixture projects were confined to `build/`; original content, user
  projects, the running editor and unrelated working-tree changes were untouched.

Reproduce the backend audit with:

```powershell
python scripts/audit-modding-support.py
```

## Recommended implementation order

1. Repair A01/A02 first, with archive round-trip and failed-migration recovery
   regressions. Then fix family resources, path handling and malformed inputs.
2. Freeze and enforce the smallest complete manifest/palette/material/map schema
   set, including capability admission and reference closure. Extend the same
   validation model across every nested definition instead of adding more shallow
   templates. Preserve the one-palette/one-family constraints.
3. Deliver an end-to-end custom room: compile WOD0 plus authoritative companion
   data, resolve assets through a native provider, load in the game and preserve
   original ROM behavior through its existing adapter. Add a two-map campaign to
   verify exits, progression and original-asset replacement.
4. Integrate custom sprite props and collision, then masked fences with renderer,
   visibility and collision tests. Add tracker/audio playback, cutscene and
   NETRICSA consumers using the same asset-resolution contract.
5. Complete gameplay extensions, UI/localization, persistence and multiplayer
   content identity only after their runtime schemas and ownership are defined.
   Use actual game-level fixtures as release gates; template counts and authoring
   ZIP reproducibility are insufficient.
