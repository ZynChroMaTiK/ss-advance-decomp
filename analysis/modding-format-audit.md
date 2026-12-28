# Mod format contract audit

Date: 2026-10-23. Scope: [modding-formats.md](modding-formats.md), its examples,
relevant native loaders/renderers/ownership contracts, and the PNG/XM references.
This is a design/documentation audit, not a runtime implementation test.

## Verdict

The indexed PNG decision is technically coherent. The overall document was an
asset inventory and architectural proposal, not a sufficiently complete v1
interchange specification. It is now explicitly marked as a draft. Clear
ambiguities were corrected; schemas and execution/capacity details remain release
blockers. All requested feature areas remain on the roadmap.

## Findings and disposition

| ID | Severity | Finding | Disposition |
| --- | --- | --- | --- |
| M01 | High | File-extension tables and one example were presented under a v1 title without complete schemas, defaults, limits or capability versions. Independent implementations could disagree. | Marked draft, separated staged capabilities, and added explicit freeze blockers. Full schemas remain open. |
| M02 | High | Both WOD0 things and companion placements could spawn entities. Legacy trigger tags and custom events could also execute twice. | Defined companion placements as authoritative for custom maps, zero compiled thing count, explicit import conversion and disabled parallel legacy dispatch. Original ROM adapter remains separate. |
| M03 | High | A single custom-map palette conflicted with inherited original HUD/weapon/world palette domains. A loader could accidentally introduce a second palette or recolor base assets. | Defined palette-compatible inheritance/remapped variants, original-consumer override validation and custom versus base adapter separation. Conversion tools remain unimplemented. |
| M04 | High | Bounds were deferred even though engine assumptions are narrower than generic asset IDs/WOD0 fields: entity pools, collision broadphase, movers, script slots and view-dependent renderer queues. | Recorded actual examples and required backend/runtime capacity tables. No arbitrary expansion or support claim. Numeric release budgets remain open. |
| M05 | Medium | Overrides had no precise winner/chain policy; case-sensitive logical paths can alias on Windows. | Added type checks, explicit profile conflict selection, one-step resolution, dependency-order rules, case-fold/alias rejection and owning-package payload resolution. Grammar/version solver remain open. |
| M06 | Medium | Content hashes could depend on ZIP layout or include their own lock file. Geometry can change during loader preparation and movers. | Defined uncompressed file-byte identity, exclusions and pre-mutation WOD0 hashing. Exact manifest/hash composition remains open. |
| M07 | Medium | PNG matching did not distinguish the immutable base palette from a live damage/fade palette; derived blending caches could become stale. | Clarified RGB555 packing, base-palette validation, shared palette updates and cache invalidation. Independent-palette crossfades excluded. |
| M08 | Medium | Index zero meant transparent artwork, ordinary opaque color and original sector sky in different places. Fence shot behavior was also ambiguous. | Separated PNG masking, explicit custom floor/ceiling modes and geometric collision from texel holes. Original sky semantics retained by the base adapter. |
| M09 | Medium | PNG format checks lacked an explicit inflated byte count and trailing-data policy; redundant transparentIndex could conflict with tRNS. | Required exact row payload, final IEND, bounded ignored metadata, no extra stream/data and fixed index-0 assertion. Existing binary tRNS profile confirmed against PNG. |
| M10 | High | Typed custom scripts and snapshots lacked execution ordering, event budgets, failure policy and complete serializable ownership/state. | Added mandatory execution contract and quiescent/atomic snapshot requirements. Full runtime/save schema remains open. |
| M11 | Medium | XM loop/end/seek and WAV sample constraints were unspecified, despite promising reproducible music and mid-level resume. | Added decoder/profile fixtures, timing separation, seek-state reconstruction and audio freeze blockers. XM remains the selected initial format. |

The dispositions above are documentation corrections. They do not fix engine
behavior or supply missing loaders. Unsupported required capabilities must fail
explicitly, including when a renderer falls back; they cannot silently change
visibility or collision.

## Evidence checked

- [map_assets.c](../src/map_assets.c): WOD0 size/count bounds and line preparation
  writes; source hash must precede mutation. Loader still obtains compressed ROM
  resources, not arbitrary external maps.
- [spawn.c](../src/spawn.c): original type-ordered thing iteration, floor-based
  placement, original level assumptions and 100-slot admission.
- [entity_pool.h](../include/ssa/entity_pool.h), [world.h](../include/ssa/world.h):
  pool capacity, stable registered bodies, query mutation contracts and 128-unit
  broadphase assumptions.
- [sector_movers.h](../include/ssa/sector_movers.h),
  [level_script.h](../include/ssa/level_script.h): 25 mover records, five script
  slots and fixed-size original state. Namespaced authoring does not remove them.
- [world_visibility.h](../include/ssa/world_visibility.h): original 100-wall queue.
- [pc_renderer_pitch.inc](../src/pc_renderer_pitch.inc),
  [wall_renderer.c](../src/wall_renderer.c): existing two-sided walls have upper/
  lower paths; masked middle rendering is new work.
- [palette_effect.c](../src/palette_effect.c): live palette replacement selected
  from original level-dependent ROM tables.
- [game.c](../platform/win32/game.c): fixed 60Hz frontend update loop; gameplay and
  presentation can advance on different paths during frozen overlays/cutscenes.
- [PNG specification](https://www.w3.org/TR/png-3/): indexed 8-bit data, PLTE,
  tRNS omitted-entry alpha, filters, chunk ordering and stream layout. A 256-entry
  palette plus a single zero tRNS byte is valid. The project's profile is stricter
  than PNG (for example it rejects all-opaque tRNS and partial alpha).
- [XM developer notes](https://wiki.openmpt.org/Development:_Formats/XM): tracker
  variants and extensions make a pinned playback profile necessary. This audit
  does not validate a decoder or XM playback.

## Verification and remaining work

Documentation verification: parse the material JSON example, resolve local links,
check profile consistency and whitespace. No C code, original assets or ROM were
changed. No game build, campaign replay, PNG decoder or tracker playback test was
performed for this documentation-only audit.

Next concrete design task: freeze the smallest loader slice (manifest/asset
registry, palette/material definitions, indexed PNG, resolution/override rules and
limits) with actual JSON Schemas and positive/negative fixtures. Then define the
custom map adapter and campaign schemas. Runtime support must follow those
contracts; the feature inventory alone is not an implementation specification.
