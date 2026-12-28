# Repairs following the current modding audit

Date: 2026-10-24. Follow-up to [C01–C08](modding-current-audit.md).
This implements the authoring reliability and editor restriction stage. It does
not add a WOD0 compiler or runtime mod loading.

## Changes

- **C01:** definitions and known payload references cannot use generated resource,
  schema, index or transaction paths. Checks are case-insensitive and also inspect
  resolved paths. Resource generation rejects redirected output paths before any
  commit. Generated resource/schema refresh can no longer overwrite registered
  author content at those destinations.
- **C02:** `.ssa-transaction` contains rollback data. Its atomic rename to
  `.ssa-transaction-cleanup` is the commit point; deleting that directory is a
  separate, retryable operation. Recovery removes unpublished preparation data,
  restores a published incomplete transaction, or finishes committed cleanup.
  Recovery preflights every backup before restoring targets and retains rollback
  data if restoration fails. Older journals and metadata-less preparation/cleanup
  leftovers are handled. These are process-interruption semantics, not a claim of
  tested power-loss durability or concurrent-writer support.
- **C03:** definition creation commits the definition and manifest together.
  New Map serializes first, then commits its source, definition and registry
  together. Failure rollback allows retry with the same asset name.
- **C04:** authoring export now checks indexed uncompressed size, entry count,
  per-entry size and final container size before replacing the output. Import
  and export use the same bounds, including generated index metadata.
- **C05:** resource generation uses the staged manifest when selecting a family.
  Validation reports a missing selected family, and selecting a valid family can
  repair that state.
- **C06:** source validation rejects wrong flag/placement types, out-of-range
  elevations/headings/light levels, unknown elevation policies and coincident line
  endpoints. Full topology/BSP validation and structural ID retargeting remain open.
- **C07:** backend shape validation consumes the same schema definitions emitted
  for external editors. Alpha/subtitle constraints therefore no longer diverge.
  Companion placements validate exact fields, unique IDs and typed references.
  Scripts and behaviors fail closed for nonempty execution payloads because their
  opcode/state contracts are not implemented; this is explicit rejection, not
  completed scripting support. Refresh Map Resources refreshes generated schemas
  in existing projects too. Other nested gameplay contracts remain draft work.
- **C08:** persisted base resources accept ZIP only. Graphics offset controls are
  hidden, disabled and disconnected; canvas offset dragging and crop-offset
  prompts are removed from the workflow. Direct dispatch also rejects excluded
  graphics actions. Sprite pivots remain definition data. Native integration
  coverage includes the persisted-resource path and actual graphics controls.

## Authoring placement shape

Each companion placement requires `id`, `kind`, signed-16-bit integer `x`, `y`,
`height`, integer `angle` in 0..359 and `elevation` (`floor_relative` or `absolute`).
Kinds are `player`, `respawn`, `object`, `enemy`, `pickup`, `emitter`, `trigger`.
The last five require a registered `definition` of the matching type; markers
must not declare one. IDs are unique within the companion list. Overrides remain
unavailable until overrideable definition fields are specified. The eventual
compiler still must produce one authoritative list from source placements.

## Verification and remaining scope

Windows Release build passed. All **50 backend tests** passed, as did the native
indexed PNG self-test and editor integration test, including normal map-window
Open/Save and the new resource/graphics restrictions. No manual authoring session
or game playthrough was performed.

The regression suite adds failure/retry tests for generated-path protection,
preparation/publication/cleanup failures, interrupted recovery, asset creation,
archive limits, family repair, schema refresh, map fields, companion references
and unsupported execution graphs. See
[slade-ssa-validation.json](slade-ssa-validation.json) for the final run and native
executable/resource hashes. The original audit JSON is retained as historical
evidence rather than overwritten with changed observations.

Reproduction:

```powershell
./scripts/build-slade-ssa.ps1 -SkipDependencies
./scripts/test-slade-ssa.ps1
```

The tracked patch and overlays reproduce the native changes. No original ROM,
native game behavior, multiplayer protocol or user project is changed by these
repairs. Shared-palette, single-family map policy remains in place.

Next substantive runtime work remains WOD0 compilation and the asset provider,
validated by loading a custom room in the actual game, followed by a two-map
campaign and original-asset replacement. Draft schemas/templates and passing
editor tests are not evidence that these game features exist.
