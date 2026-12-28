# Live mod reload

Roadmap entry 13 is delivered as **bounded current-map artwork reload** (2026-11-07).
The retained roadmap is 15/18 complete. Multiplayer and the later showcase remain.

Save the source folder or GRO in SLADE, then press **F5** during active custom
campaign gameplay. Play Mod and browser launches remember the source and campaign
choice. Runtime package launches reread their package. A standalone `--map-preview`
launch rereads its compiled ZIP: export again to that same path before pressing F5.
No file watcher or unsaved-buffer bridge is required.

| Edit | F5 behavior |
| --- | --- |
| Wall/fence pixels, including binary hole changes | Reloads in place, including generated mips |
| Existing material animation frame artwork | Reloads in place; phase, durations and loop policy preserved |
| Static scenery or existing directional/animated scenery artwork | Reloads in place; canvases, pivots, frame banks and timeline unchanged |
| Authored panorama pixels | Reloads in place; existing sky presence and layout unchanged |
| Palette, geometry, starts, object placements/collision, dimensions or pivots | Reports restart required; applies nothing |
| Animation frames/count, directions, timing or loop changes | Reports restart required; applies nothing |
| Gameplay, audio, emitters, story, campaign metadata or another map | Reports session restart required; applies nothing |
| Root original graphics/music/SFX replacements | Reports session/catalogue reload required; applies nothing |
| Invalid source or compiled package | Reports failure; keeps the running map and artwork |

**Ctrl+F5** explicitly reloads and restarts a standalone map preview, after full
native initialization. It discards that preview's gameplay progress. Campaign
edits outside the compatible artwork boundary require restarting Play Mod or the
game, which also refreshes the installed-source catalogue. There is no automatic
restart and no partial application of a mixed compatible/incompatible edit.

Reload is available during active single-player custom-map gameplay. Menus,
NETRICSA, story/pause/death/completion screens, transitions and arenas exclude it.
The main thread performs bounded compilation/admission between ticks and draws;
elapsed compilation time is discarded instead of advancing simulation afterward.
Existing audio playback continues and retains its owned banks.

The engine retains up to the existing 8 MiB admitted map ZIP as immutable source.
It compares separately decoded old/new metadata rather than the mutable WOD.
Before commit it validates every image layout and allocates all required owned
source copies. Commit copies indexed pixels into existing allocations; all live
world pointers, inventory, actors, movers, switches, events and clocks stay in
place. The current palette must be byte-identical. Fence holes affect appearance;
the existing plane collision and bullet policy remain unchanged.

The campaign keeps an owned revised map for retry. It preserves immutable audio
storage and map-entry carry, and disables checkpoint writes for the edited
session. Prepared sources use existing reader PID/birth leases, including new
generations loaded by F5; cleanup cannot retire an active generation. SSAMENU3 is
a private bounded browser receipt extension, not a mod/runtime format change.
SSAMENU1/2 remain readable.

This implementation does not serialize or restore arbitrary gameplay state,
introduce mid-level saves, change original asset layouts, allow mixed palettes,
or add any of the 33 scrapped features. It does not claim live audio editing,
multiplayer hot reload, arbitrary structural migration or a full manual playthrough.

Validation: [machine-readable report](live-reload-validation.json),
`scripts/test-live-reload.py`, native core and hidden Windows frontend helpers.
The suite covers static and shared eight-direction scenery banks, changed fence
holes, all three renderers, a runtime-mutated WOD, state/pointer preservation,
failure atomicity, campaign retry ownership, folder/GRO source compilation and
prepared generation leases. Existing browser and Play Mod regressions remain
part of the delivery gate.
