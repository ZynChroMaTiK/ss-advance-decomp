# Dedicated editor completion gate

Roadmap entry 7 covers dedicated editing of the existing supported SSA asset
contracts. The authoritative run is
[editor-workflow-validation.json](editor-workflow-validation.json). Completion
requires every stage to pass; individual inspector reports alone do not close
the entry. The other retained features and the later showcase have separate
roadmap entries.

Run `python scripts/test-editor-workflows.py` against the built SLADE SSA editor.
The runner executes real editor checks serially because they share the editor's
self-test output directory. It records the executable/backend fingerprint,
script hashes, logs and complete per-stage results. `--only` can rerun failed
stages while retaining evidence only for the same build fingerprint. Initial
failures are preserved separately when a build is repaired.

## Coverage

| Authoring area | Controls and workflow verified |
| --- | --- |
| Materials | Base image/opacity, composite layers, frame order and duration, playback, previews, resource refresh, opaque walls and binary fences |
| Texture families | Named materials and aliases, fixed palette/profile limits, used-alias protection, preview ownership |
| Sprites and scenery | Atlas selection, empty draft setup, frame crops and pivots, directional banks and idle timelines, optional cylinders |
| Original actors | Existing enemy types/health and pickup types with unchanged behavior and layouts |
| Maps | Native geometry/image/resource integration, reference migration and undo/redo; entry title/loadout, family/profile binding, sky, exits |
| Existing gameplay controls | Door/lift, switch and teleport grids; event/encounter conditions and placed-actor activation |
| Audio | XM and PCM settings, original replacements, existing event cues and ambient emitter bindings |
| Campaigns and stories | Linear ordering and named exits, intro/chapter-end/ending panels, image/text/holds, native presentation admission |
| Original graphics | Target/image bindings, original/replacement previews, admitted original layouts and palettes |
| Package metadata | Title/release, read-only ID, supported creation menu, preserved historical drafts |
| Package declarations | Exact dependencies, supported capabilities, owned custom overrides, local checks, folder/GRO save and reopen |
| Build profiles | Package and campaign selection, explicit conflict winners, full linked validation, source-review binding |

The 15 editor stages exercise folder/GRO controls and native consumers using
generated test assets and the locally supplied original ROM. Their common SLADE
integration also exercises indexed graphics controls and actual map save paths.
Original asset data remains local; no extracted asset pack is installed or shared.

The sixteenth stage, [editor composition](editor-composition-validation.json),
performs consecutive inspector edits on one two-map campaign. It continues
editing after the folder is saved to GRO, then restores and exports the result.
It checks each edit's permitted write set, preserved authored imagery/palettes,
geometry/placements, cross-editor stale-request rejection, native combined
package admission and cancellation cleanup. A further GRO round trip must
produce a byte-identical runtime package. A separate linked branch exercises
declarations, source export, profile validation/save and runtime export while
respecting the linker's existing restrictions.

A further creation branch starts from New Mod/New Map and blank New Definition
templates. Inspector operations supply material/family bindings, sprite artwork,
object/actor references, XM/PCM paths, emitter settings, sky, story panels, exit
and campaign order. The scenery timeline creates its animation definition. The
branch performs no raw definition edits, then saves/restores GRO and requires
native admission of the exported campaign. Payload artwork and audio are generated
test inputs; the matrix separately exercises SLADE's actual indexed image controls.

## Scope boundaries

- Keep one selected family and shared world palette per scene, indexed art,
  binary transparency, flat sector geometry and existing profile budgets.
- Tracker/sample composition uses the established OpenMPT/Audacity workflow;
  SLADE provides the supported binding/settings inspectors and indexed artwork
  editing. No new audio-composition or audition system is implied.
- Scenery timelines do not change original actor animation schedules. Actor
  inspectors bind existing mechanics; they do not introduce scripts or attacks.
- Original NETRICSA behavior remains; unsupported custom NETRICSA definitions
  and other historical draft types are not certified by this gate.
- Profiles still reject original replacement banks and animated scenery where
  the existing linker does not support them. Their standalone campaign support
  remains available and is verified separately in the combined workflow.
- No multiplayer feature, original-map importer, live reload or replacement
  showcase is certified by the dedicated-editor gate.

All 33 scrapped exclusions remain in force. Automated native checks are not a
manual editor session or a complete campaign playthrough. Installed packs,
Asterion, ROM and saves remain untouched.
