# Arena-aware asset inspectors

The 2026-11-08 inspector milestone advances entry 16, which remains partial.
Six existing SLADE backend inspector modules now validate their affected arena
maps using the private arena compiler. The roadmap remains 16/18 delivered.

| Inspector | Arena scope |
| --- | --- |
| Scenery and Original Actors | Passive scenery bindings/cylinder collision and original pickup bindings; unplaced original enemy definitions remain drafts |
| Scenery Atlas Source | Indexed atlas selection, including owned timeline canvases |
| Scenery Timeline and Pivots | Existing static/animated/directional scenery rules and normalized pivots |
| Material Layers and Animation | Existing material layers, masks and frame timing |
| Texture Family Bindings | Named materials, aliases and generated editor previews |
| Sky and Map Entry Settings | Fixed-palette sky, title, family and explicit spatial profile; arena loadouts remain rejected |

The inspectors retain their existing dialogs, private request formats, bounds,
source digest checks and atomic GRO/recoverable folder publication. No map geometry,
placements, arena start/pad order, collision policy, palette or animation schedule
is implicitly converted. A rejected edit publishes no candidate updates.

## Validation routing

The new private `editor_maps` module recognizes arena intent from valid type-2/
type-3 source markers or an existing `gameplay.arenaRespawn` binding. It routes
inspector checks to the arena compiler. Mixed campaign/arena starts still fail;
there is no fallback to a campaign compile after an arena validation error.
The public campaign compiler still rejects arena maps.

Actor and atlas editors retain complete affected-map validation, now selecting
the correct compiler. For material, family, timeline and entry/sky edits, typed
asset references identify affected arena consumers. References include family
materials/aliases, placed definitions, scenery sprites/animations, sky and the
map itself. Every affected recognized arena is fully compiled before publication.
Unrelated arena drafts do not block edits to assets they do not reference.

Ordinary campaign and incomplete-draft editor contracts remain unchanged. Missing
or malformed unrelated definitions are not newly required to be complete. When
an incomplete source cannot be classified as an arena and has no arena binding,
existing draft behavior remains; this is not playable-map admission. Full source
export and native admission remain authoritative.

Arena compilation enforces the already delivered subset: all player starts and
item pads, solid-floor/clearance rules, original pickup bindings, fixed palettes,
geometry/profile limits and supported scenery/material behavior. In particular,
Ankh pickups, authored loadouts, enemies, campaign controls and incompatible BSP
animation downgrades cannot be admitted through these editors. Enemy definitions
may still be edited as unplaced drafts or for existing campaign consumers.

The original `arenaRespawn` selection is preserved by map-entry edits. Its authoring
still uses JSON; this milestone does not add an Arena Settings dialog or integrated
Compile/Play Arena actions. Campaign-only control/audio/story inspectors are not
arena authoring workflows. Runtime arena package registration, browser discovery,
the remaining editor workflow and co-op remain pending.

## Evidence

Run the focused Python suite and native/UI gate:

```powershell
python -m unittest discover -s editors/slade-ssa/tests -p test_arena_editors.py
python scripts/test-arena-editors.py --skip-unit
```

Omit `--skip-unit` to run the focused suite inside the gate. The eight tests cover
composed folder/GRO edits, stale-request rejection, Ankh/loadout rejection,
item-pad clearance, BSP downgrade rejection, related/unrelated consumer handling
and isolation from the public campaign compiler. The seven existing inspector
suites pass 76 tests.

The composed protocol workflow performs 16 saved edits across folder/GRO forms,
using all six inspector modules. Real SLADE actor and atlas dialog routines also
run against arena fixtures, including owned-canvas editing and stale rejection.
Those UI fixtures keep their enemy definitions unplaced. Source geometry and
original artwork stay unchanged, allowed write sets are checked, and folder/GRO
runtime exports match. Seven resulting exports pass native arena admission,
exact-start checks, 360-tick viewpoint agreement and Original/Software/Vulkan
rendering. These checks do not claim manual playthrough or real UI coverage of
every inspector on an arena fixture.

The atlas integration routine now creates a fresh temporary ZIP for every open
and reopen. Its old repeated snapshot filename caused a Windows sharing denial;
the fix changes only the test harness and leaves transaction rules intact.

See [arena-editor-validation.json](arena-editor-validation.json) for evidence.
All 53 backend files, including the shared validator, match both native and SLADE
distributions. No runtime/network format or scrapped feature is added.
