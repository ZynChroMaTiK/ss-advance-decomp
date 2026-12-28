# Modding roadmap: selected scope

> **19 December 2026 - Current level scope**
>
> The [level review and migration guide](level-feature-review.md) supersedes
> conflicting entries below. The new scope keeps 89 of 96 level options.
> Original roadmap items 1, 2 and 11 were delivered and subsequently retired.
> The historical 18-item count describes the earlier release.


User decision recorded **2026-11-05**: retain 18 candidates and scrap 33 proposed
features. The lists below reproduce the selections exactly. They establish scope,
not implementation order or scheduling. The subsequent user instruction on
2026-11-05 authorizes implementation of all 18 retained features. Progress and
format details are tracked in [modding-implementation.md](modding-implementation.md).

This decision supersedes conflicting future-scope proposals in the older format,
toolkit and showcase documents. An old template, schema field or design paragraph
does not put a scrapped feature back on the roadmap. Existing implemented behavior,
supported package compatibility and working code remain intact. The original
selection-only update changed no code; the later implementation is tracked below.

## Co-op completion checklist

The 18 retained entries count feature categories, not equal amounts of work.
Co-op combines multiple engine and integration tasks. These substeps track
entry 17 within the 18 selected features and 33 exclusions. The Windows source
build passed [campaign acceptance](coop-acceptance.md) on loopback UDP.

### Completed foundation

- [x] Shared entry, movement, world controls and environmental hazards
- [x] Original pickups, inventories, all ten weapons and Friendly fire policy
- [x] All ten original non-boss controllers, their projectiles and Prion conversion
- [x] Shared original exits, explicit campaign advancement, carry/reset and team retry
- [x] Original boss controllers and their projectile patterns
- [x] Individual player death/respawn lifecycle
- [x] Private network package and rule agreement (descriptor snapshots)
- [x] Private owned live-world binding through network admission
- [x] Private bounded command encoding and round sequencing
- [x] Private admitted UDP command relay and bounded stall handling
- [x] Private owned-world network execution with exact-token stepping

The checked owner now drives the private XM and authored audio, original SFX
consumers, replacement banks and Windows PCM output adapter. The
[Windows launcher](coop-frontend.md) connects these to the Multiplayer menu.

### Numbered remaining work toward 18/18

As of 2026-12-19, **10/10 co-op subtasks are complete** beyond the foundation
above. Co-op campaigns (entry 17) complete the **18/18 retained features**.
Entry 18 covers multiplayer mod compatibility. [Copper Tide](copper-tide.md)
demonstrates the retained features as a separate example project.

The [verified v4 owner and PC scheduler](coop-checked.md) connect the
[native gameplay digest](coop-digest.md) and [agreement protocol](coop-verify.md)
to admitted UDP sessions. Individual respawn now runs after the agreed tick,
using the existing death wait and clearance checks. Team retry, map advancement
and final completion require a positive vote from every player and matching
digests of the prepared state. A cancelled or failed load preserves the prior
world. The private session now plays [gameplay music](coop-gameplay-music.md)
with authored XM priority and original soundtrack replacements. The checked
owner renders [native effects and observer views](coop-visuals.md) and drives
[live audio](coop-checked-audio.md) during verified play. **Multiplayer → Co-op
campaigns** lets each player select a compiled ZIP, host or join, choose a slot
and vote on team decisions. Six teams passed uninterrupted campaign acceptance.

- [x] **1. Simulation checksums and divergence handling.** Define canonical shared
  gameplay state independently of observer/audio/rendering state, exchange checksums
  for matching generation/tick, and stop with useful diagnostics on disagreement.
  Validate cross-observer agreement and deliberate divergence detection.
- [x] **2. Local input and gameplay scheduling.** Connect actual player controls to
  the live command API, sample each command once, and schedule network polling,
  accepted ticks and drawing without duplicate or missing input. Define focus/pause
  behavior consistently with the agreed simulation; validate waiting and stalls.
- [x] **3. Synchronized individual respawn.** Agree a requested respawn across all
  peers at the same generation/tick, retaining current weapons/ammo and applying the
  existing authored-start clearance rules. Validate blocked, stale and duplicate
  requests and identical resulting state on every peer.
- [x] **4. Synchronized team wipe and retry.** Bring peers to the same terminal
  state, agree an explicit retry, and restore the accepted map-entry state together.
  Validate cancellation and failure. Verify the fatal tick before allowing retry.
  No automatic individual respawn on total wipe.
- [x] **5. Synchronized campaign advancement and completion.** Agree exits, next-map
  readiness and commit, preserve existing carry/reset rules, and handle final campaign
  completion on every peer. Validate failed/cancelled loads without mixed generations
  or partially advanced teams.
- [x] **6. Gameplay music and original soundtrack replacements.** Complete co-op
  admission/playback for the retained original soundtrack replacement support and
  original gameplay music cues, including bosses. Integrate them with existing XM
  and authored music policy; validate transitions, retry and advancement.
- [x] **7. Native visual effects and observer presentation.** Integrate original
  impacts, explosions, respawn effects and other remaining native visual presentation
  with the owned network session. Preserve original gameplay/actor rules and validate
  observer views across Original, Software and Vulkan renderers.
- [x] **8. Live-session audio and device integration.** Connect existing music/SFX
  consumers and Windows PCM output to the live owner/frontend, with one PCM reader
  and correct lifecycle flushing/cleanup. Validate actual combined playback through
  waits, respawn, retry, advancement, failure and close.
- [x] **9. Player-facing host/join and session flow.** Expose co-op campaign selection,
  authored player slots, Friendly fire, admission/readiness, errors, departure and
  return-to-menu cleanup through the launcher. Connect the completed input,
  presentation and lifecycle paths; validate a full user-driven host/join flow.
- [x] **10. End-to-end co-op acceptance.** Exercise uninterrupted multi-process
  campaign runs with combat, bosses, deaths, requested respawns, team retry, map
  advancement and final completion. Cover 2/4/16-player fixtures, both Friendly fire
  settings, supported assets/renderers and network faults; rerun the regression and
  evidence audit before marking co-op delivered and the roadmap **18/18**.

Dependencies: 3–5 require 1 and the agreed-tick execution path; 6–7 can progress
independently of network lifecycle, then must be checked against it. Subtask 8
depends on 2, 3–6; 9 integrates 1–8; 10 accepts the combined result. Numbering
provides stable progress references, not a requirement to serialize independent work.
No new gameplay scripting, reconnect, asset transfer or other excluded feature is
introduced. The showcase is documented separately from the 18 delivery checks.

### Milestone evidence

The [uninterrupted campaign test](coop-acceptance.md) ran six teams in 44
separate Windows processes. Every team completed 1,524 ticks across three
maps, including an individual death, requested respawn with remaining ammo,
wipe, unanimous retry, both bosses, a regular enemy and final completion.
All players agreed at the wipe, all three exits and completion. The tests
cover 2, 4 and 16 players with both Friendly fire settings. Three runs also
recovered from dropped and duplicated handshake, acknowledgement, command,
checksum and vote packets. The [acceptance report](coop-acceptance-validation.json)
records every team's results. These were automated hidden-window runs on
loopback, with no edits to live gameplay state or timers.

The [launcher test](coop-frontend-validation.json) drives two hidden Windows
game windows over UDP loopback. It checks 16-slot setup, switching to a
two-player campaign, invalid files and ports, cancelled admission, mismatched
Friendly fire, leaving and hosting again. Both players return to setup after
respawn, wipe, veto, retry, advancement and completion. The test substitutes
the file picker and controls placement, floors, death timing, focus and time.
It uses Software and Original with a muted host device and a silent guest.

The [live audio gate](coop-checked-audio-validation.json) compares 385,920 stereo
frames across four two-player mixes. It exercises input waits, checksum holds,
gain changes, failed writes and retryable cleanup. Six teams in 44 Windows
processes use muted waveOut with both Friendly fire settings and 2, 4 and 16
players. All 176 queue resets passed. The wipe and completion digests match
the silent runs. Tests use controlled hazards, placement and inventory.

The [observer rendering gate](coop-visuals-validation.json) runs six checked UDP
teams with 44 observers and 15,400 steps. Original, Software and Vulkan each
show visible particle contributions in 37 paired comparisons across the network
and capacity fixtures. A burst of all 16 original particle types fills the
100-effect display limit while preserving the gameplay digest and sound cues.
The [checked lifecycle gate](coop-checked-validation.json) also checks respawn
effects. These tests use controlled inputs and positions.

The [gameplay music gate](coop-gameplay-music-validation.json) checks both
original boss controllers, all 16 campaign positions, native and XM playback,
authored tracks and silence, late attachment, cancellation, retry, advancement
and completion. It compares 3,506,176 stereo frames across 21 scenarios,
checks 404 unchanged gameplay digests and rejects 12 malformed packages.
Six additional loopback teams in 44 Windows processes agree through completion
with sparse or complete soundtrack banks. The live audio gate covers the same
fixtures with device playback enabled.

The [v4 network and input gate](coop-checked-validation.json) checks 24 teams,
3,124 committed steps, 3,212 matched boundaries and 88 deliberate divergence
stops. PC scheduling adds 264 samples and 264 commits across 2/4/16 players.
The full death wait runs for each roster size with both Friendly fire settings.
The tests verify 88 blocked requests and 84 restored inventories. Another six
teams run as 44 independent Windows processes using loopback UDP and real clocks.
Each team agrees on the digest after a wipe and after retry, advancement and
final completion. Separate native tests cover 88 advances, 88 accepted-entry
retries and 88 completions with both inventory policies. They verify 532 peer
observations of aborted attempts, including four unsupported destination loads.
These fixtures control placement, floor hazards and inventory. The larger
process teams accelerate the death timer. Uninterrupted campaigns remain under
item 10. As with input agreement, a disconnect during release terminates play
and has no rollback or reconnection guarantee.
The [transport sanitizer gate](coop-checked-transport-validation.json) covers
every roster size with substituted native sessions.

### Historical component tests

The following notes describe individual APIs at the time each was tested.
References to unfinished integration in these notes apply to that milestone.
The [numbered checklist](#numbered-remaining-work-toward-1818) tracks current status.

The [private owned execution milestone](coop-live.md) joins the live-session owner
to the admitted UDP relay. Polling stays separate from explicit exact-token steps;
each step executes at most one agreed batch and validates native postconditions
before acknowledging it. The gate passes 36 teams, 264 observer worlds and 25,344
owned-versus-direct ticks, plus cancellation, stale-token and retained-failure
checks. Fatal stops in that v2 API are local and can leave peers at earlier
ticks. The checked path verifies fatal ticks before settling a team wipe.

The [private UDP relay milestone](coop-relay.md) connects admission and canonical
command rounds in a separate co-op protocol domain. It preserves verified slot
mapping, buffers one next-tick input per guest and enforces round deadlines. The
portable gate passes 559 cases; native caller-owned worlds pass 25,344 relayed-
versus-direct ticks across 36 teams. The later v2 owner adds explicit session
execution. The checked path adds checksum verification and individual respawn.

The [private command-round milestone](coop-commands.md) collects one validated
input per authored slot, produces canonical bundles, retains pending input under
backpressure and advances only after explicit commit. Portable sanitizer tests
pass 1,935 rounds; native tests pass 25,344 decoded-versus-direct ticks and 528
pause/rejection guards. That gate hands messages off in memory; the later relay
above adds admitted UDP and the owner milestone adds explicit execution. Simulation
verification and synchronized lifecycle run in the later checked owner.

The [private live-world admission milestone](coop-connection.md) owns the actual
native session throughout UDP admission, derives agreement from that world and
retains it on failure. Guarded polling rejects local entry changes; cancellation
and retryable close preserve ownership. The gate passes 36 teams, 264 observer
worlds, 348 cancelled opens and 792 renderer draws, with separate owner sanitizer
coverage. The later checked owner handles simulation checksums and synchronized
lifecycle operations for the launcher.

The [private co-op agreement milestone](coop-agreement.md) adds a separate UDP
admission barrier for full package/ROM digests, initial map/generation, authored
player count, Friendly fire and the chosen respawn policy. Every authored slot
must match and confirm readiness; duplicate claims and malformed messages fail.
The agreement component itself owns descriptor snapshots; the later connection
wrapper above supplies live-world ownership and later milestones add command
exchange and execution.

The [private Windows output milestone](coop-audio-device.md) connects the existing
co-op PCM mixer to an owner-thread device adapter, with retained buffer ownership,
pause/epoch flushing and isolated output failures. Its gate checks 264 observer
cases, 14,060,256 combined PCM frames and nine muted real-device runs; sanitizer
and driver-failure checks cover queue lifetime and cleanup. The launcher now
uses the adapter through the checked owner.

The [original sound replacement milestone](coop-sound-replacements.md) admits
existing root SFX mappings in private co-op exports. Owned complete or partial
banks apply to every original sound consumer, retain ROM fallback, and survive
retry, advancement and PCM reattachment. Authored sounds and XM stay independent;
legacy exports retain their exact payloads and identity. Its gate passes 14 audio
suites, 2,424 fixture cases and 1,822,272 PCM comparisons. Gameplay music/devices,
native visual presentation, networking, launch and end-to-end validation remain.
The audio substep stays unchecked and the overall total stays 17/18.

The [original effect-sound milestone](coop-effect-sounds.md) adds private impact,
explosion, Time Strike landing and requested respawn cues. Its expanded gate
passes 197,120 PCM/quiet-world comparisons across 308 cases. Original cue selection
uses detached presentation storage and a free gameplay-slot check, without
allocating visual particle actors. The later replacement milestone covers SFX
banks. Gameplay music/devices,
native visual presentation, networking, launch and end-to-end validation remain.
The audio substep stays unchecked and the overall total stays 17/18.

The [original hurt-sound milestone](coop-damage-sounds.md) adds private player
hurt cues with per-player native hurt/bomb/Time Strike presentation gates,
including environmental lava. Its gate passes 98,560 PCM/quiet-world comparisons
across 154 observer/weapon cases. The later effect milestone covers impact,
projectile and respawn sounds. Replacement banks, gameplay music/devices, native
visual presentation, network and launch validation remain.
The audio substep stays unchecked and the overall total stays 17/18.

The [original mover-sound milestone](coop-mover-sounds.md) adds private door/lift
loops and endpoint cues with native callback positions and command ordering.
Its gate passes 45,056 native PCM/quiet-world comparisons across 88 observer/map
cases, including each format's 8/16/25 mover limit. The later hurt milestone
covers damage cues; impact/projectile/respawn sounds, replacement banks,
gameplay music/devices, network and launch validation
remain. The audio substep stays unchecked and the overall total stays 17/18.

The [original enemy-sound milestone](coop-enemy-sounds.md) adds private controller
cues and native CD/CE distance loops, with muted loop history and source ownership
that survives enemy retirement without following reused projectile slots. Its
gate passes479600 native PCM/quiet-world comparisons across264 observer cases.
The later mover and hurt milestones cover door/lift and damage cues;
impact/projectile/respawn sounds,
replacement banks and device/network/launch work remain. The audio substep stays
unchecked and the overall total stays17/18.

The [original player-sound milestone](coop-player-sounds.md) adds private weapon,
pickup, switch, jump/landing and individual death cues with per-player loop/source
ownership and publication after accepted ticks. Native gameplay remains unchanged.
Other gameplay sounds, replacement-bank/device integration, networking and launch
still keep the audio/integration substeps unchecked and the overall total17/18.

The [individual lifecycle milestone](coop-lifecycle.md) implements the selected
requested respawn policy: keep current weapons/ammo, restore original health100
and armor0 at a clear authored start after the original death delay. Living
teammates continue; a total wipe requires explicit team retry. Pending weapon
acquisitions retain original settlement rules. The private opt-in survives retry
and advancement. Its gate covers44 observer/map cases,44 respawns,44 wipes/retries,
22 advances and6 actual boss-projectile deaths, plus original lifecycle comparisons
and sanitizer checks. Audio/devices, networking and player-facing launch remain.
The overall total stays17/18.

The [bounded boss milestone](coop-boss.md) completes the boss substep with the
user-selected two authored reinforcement groups, original D7/D8 controllers and
splitting projectiles. Its gate compares 237,600 full single-player scheduler
steps, 198 summons and 44 boss removals, plus phase waiting, retry, advancement,
malformed-package and actual SLADE editing checks. Groups remain one-shot; no
general scripting or respawn rewards were added. The overall total stays 17/18.

## Retained candidates

All 18 selections are delivered within the documented scope. The numbering
is for reference only and does not assign priority.

1. [x] Animated wall textures
2. [x] Animated fence textures
3. [x] Replace original soundtrack with XM
4. [x] Event-driven music changes
5. [x] Add or replace sound effects
6. [x] Ambient sound emitters
7. [x] Dedicated asset editors
8. [x] Sprite timeline and pivot editor
9. [x] Automatic map reference retargeting
10. [x] Original SSA map importer
11. [x] Composite texture compilation
12. [x] Campaign and original replacements in one mod
13. [x] Live mod reload (bounded current-map artwork)
14. [x] Per-asset incremental compilation
15. [x] Automatic cache cleanup
16. [x] Custom multiplayer arenas (existing competitive gameplay)
17. [x] Co-op campaigns — [Windows host and join](coop-frontend.md) with [uninterrupted campaign acceptance](coop-acceptance.md)
18. [x] Multiplayer mod compatibility (explicit matched packs in original arenas)

Entry 9 includes numeric migration, stable identities/merge aliases, native
copy/split/merge handling and undo/redo in folders and GRO archives. Entry 14 now
reuses map, material, image, original-graphics, sprite, presentation and audio
stages. Entry 8 adds SLADE scenery
frame/timeline grids, directional playback and offline pivot normalization,
preserving original actor schedules and static-map support. Entry 15 covers owned
artifacts and managed prepared generations, with process-lifetime leases for
the native browser, direct source launch and Play Mod. Legacy/unrecognized
caches and active readers are preserved. See the implementation record for
validation and limits.

Entry 18 adds strict native version/mode/capability and full package-identity
agreement for explicitly selected original replacement packs using `--arena-mod`.
Matching folder/GRO and compiled packages play together; changed metadata or
payloads fail before play. Stock arenas remain isolated, and returning to the
Host/Join menu retains the explicit pack and agreement gate. Entry 18 originally delivered this gate for original arenas. Entry 16 now adds
its own admitted mode-2 custom-arena packages and synchronized competitive play.
Co-op has separate admission and synchronized campaign transitions under
**Multiplayer → Co-op campaigns**.
No scrapped feature or automatic content download is introduced. See the
[compatibility contract](multiplayer-mod-compatibility.md) and
[delivery evidence](multiplayer-content-validation.json).

Entry 10 is delivered as a **bounded original-map importer**. SLADE's **Import
Original Map...** offers sector drafts and validated convex map adaptations for
all 16 ROM maps, preserving indexed wall artwork and the original family palette.
Supported untriggered enemies/pickups become editable placements. The delivery
gate passes native admission, simulation, all three renderers and folder/GRO
editing with identical runtime recompilation. Original scripts, door behavior,
hazards, controls and progression require manual adaptation; the report records
omissions, source provenance and the explicit map-1 side-ownership repair.
This does not claim lossless original campaign conversion. See the
[importer guide](original-map-import.md) and
[validation evidence](original-map-adaptation-validation.json).

Entry 7 is delivered for the supported asset contracts: SLADE has a material/layer/animation editor with
compiler-backed previews, music/sound/emitter/map-audio/original-replacement
inspectors and a texture-family binding editor with compiled previews, alongside
its image/palette tools and scenery timeline. Campaign ordering/exit retargeting
and original-controller story-panel inspectors are also available; custom
NETRICSA level definitions remain unsupported drafts. Sky/map-entry inspectors
now expose stationary panoramas, fixed palette checks, level titles and existing
starting loadouts, with compiled sky previews.
They also expose a map's single-family binding and explicit spatial profile,
with a fixed palette and full selected-map compilation on binding changes.
Passive scenery bindings/cylinders and original enemy/pickup settings also have
inspectors, with affected-map compilation and first-frame scenery previews.
Map mover/switch/teleport grids now edit the existing controls with stable
geometry references and full selected-map compilation. Event/encounter grids now
edit existing one-shot regions, dependencies and actor activation conditions,
with gameplay and audio-consumer validation. Original graphics bindings now have
a target/image grid and before/after previews using the existing layout compiler.
The single-exit inspector binds a stable sector marker and map destination
together, checks shared campaign routes and exposes existing sector/Ankh modes.
Package title/release now have an inspector; the creation menu offers supported
types while preserving historical drafts. Scenery atlas source selection now
initializes empty sprites and safely replaces authored/owned images with existing
layout, palette and map admission. Build-profile controls now select saved source
packages, campaigns and explicit override winners, with read-only dependency
reports and full linked compilation. A separate package declaration editor now
edits exact dependencies, required capabilities and owned custom overrides;
dependency folders also save/reopen as editable GRO drafts. All 16 stages of the
[editor workflow gate](editor-workflow-coverage.md) pass, including real SLADE
controls, native consumers and 41 composed inspector edits. Eighteen of those
edits turn blank templates into usable assets without raw definition edits.
Folder/GRO round trips, native runtime exports, cross-editor stale rejection,
preserved geometry/artwork and byte-identical re-export are verified. These
results do not authorize new gameplay systems or certify unsupported drafts.

Entry 13 provides real in-place reload of compatible current-map walls, fences,
material frames, static/directional/animated scenery and authored skies. Save and
press F5 in a map preview, Play Mod or browser-launched custom campaign. The
palette, geometry, layouts, timelines and gameplay must match; audio, presentation,
other maps and original replacements remain unchanged. Incompatible edits report
an explicit restart requirement; they never partially apply or automatically
restart. Ctrl+F5 explicitly reloads/restarts a standalone preview. Campaign
changes outside this boundary require restarting Play Mod or the game. See
[live reload](live-mod-reload.md) and its validation report.

All retained entries are delivered. [Copper Tide and Dry Dock](copper-tide.md)
are the featured examples. Asterion remains available as an earlier campaign.

### Historical co-op development notes

The following entries record the scope and progress at each earlier milestone.
See the [completion checklist](#co-op-completion-checklist) for current status.

Entry 17 now compiles a separate bounded team-spawn plan for every campaign map
and independently admits it natively, preserving the single-player campaign bytes.
The private preview supports 2..16 canonical player slots and checks geometry,
dry/static/non-exit placement, scenery clearance and conservative original-actor
reservation. Folder/GRO exports agree; malformed content and cancellation never
publish partial state. See [co-op admission](coop-admission.md) and its
[validation evidence](coop-admission-validation.json). This does not initialize
a playable co-op game. The subsequent [frozen-entry milestone](coop-entry.md)
constructs all admitted players in one native world, with exact slots, independent
runtime/inventory bindings, original actors/scenery and per-observer rendering.
All 44 observer/map combinations for 2/4/16 players pass Original/Software/Vulkan
checks. Simulation, carry/checkpoint, exit and reload paths remain blocked for
these private entries. Shared simulation, progression, death/retry, networking,
editor controls and launch support remain. Entry 17 stays unchecked; the count
stays 17/18. See [entry evidence](coop-entry-validation.json).

The next [shared-traversal milestone](coop-motion.md) now advances a complete
canonical movement batch in dry maps without gameplay actors or controls.
All 44 observer/map combinations agree over 26,400 steps, with wall/scenery
collision, peer pushing, jumping, pause/input rejection and all three renderers.
This private probe preserves inventory and keeps ordinary ticks, combat,
campaign progression, checkpoints and networking disabled. It is not a playable
co-op campaign. See [movement evidence](coop-motion-validation.json).

The [shared-control milestone](coop-controls.md) extends private traversal with
any-player region activation, existing event dependencies/delays and independent
teleports. Occupied arrivals wait in canonical slot order; pause and rejected
batches consume no clocks. The gate checks 7,920 steps across all 44 observer/map
combinations and three renderers. Actors, movers, switches and hazards remain
blocked pending full campaign updates. Entry 17 remains partial and 17/18 are
delivered. See [control evidence](coop-controls-validation.json).

The [mover milestone](coop-movers.md) now admits lifts with full player headroom
and event-opened doors. Every co-op passenger's motion stays synchronized with the
existing lift controller. Across 44 observer/map combinations, 11,264 steps match
an independent single-player baseline for mover heights, waits and passenger
motion, with remote jumping/landing and all three renderers. Closing/proximity
doors, switches, actors and hazards remain blocked. Co-op remains partial; see
[mover evidence](coop-movers-validation.json).

The [switch milestone](coop-switches.md) now lets every player use existing
line switches. It preserves reach/facing, per-player view/control gating,
one-shot latches and next-tick event/mover timing. Remote and simultaneous Use
pass 7,920 steps across 44 observer/map combinations against a single-player
baseline, including on-texture updates and all three renderers. Closing-door
damage, actors/combat, progression, death/retry, audio, networking and launch
integration remain. Entry 17 stays partial; see [switch evidence](coop-switches-validation.json).

The [environmental-hazard milestone](coop-hazards.md) extends traversal through
its first fatal tick. Original proximity doors, closing hazards, legacy void and
campaign lava damage now apply to every player; convex doors retain their
stay-open rule. The gate passes 9,922 shared/single-player baseline steps across
44 observer/map cases, 154 additional damage-policy probes, the original ROM
lava regression and all three renderers. Fatal ticks finish the whole batch and
stop explicitly; subsequent calls reject unchanged until free/rebuild. Death
animation, respawn/team retry, actors/combat, progression, audio, networking and
launch integration remain. Entry 17 stays partial and 17/18 remain delivered.
See [hazard evidence](coop-hazards-validation.json).

The [explicit team-retry milestone](coop-retry.md) adds an opaque owner for the
admitted content and current native world. A fatal attempt can be explicitly
rebuilt from its exact authored entry; construction/cancellation failure retains
the old world. Generation plus tick guards reject commands from earlier attempts.
The gate passes 10,604 steps, 88 retries, 88 retry cancellations, 12 open
cancellation checkpoints and six native construction failures across all 44
observer/map cases and three renderers. This adds no automatic respawn, carry,
progression or network authority. Entry 17 remains partial; 17/18 are delivered.
See [retry evidence](coop-retry-validation.json).

The [shared-consumable milestone](coop-pickups.md) adds all 20 original health,
armor and ammo pickups to private traversal. Canonical first-eligible collection
preserves original caps and cell-based contacts; any teammate can arm existing
sector/switch/event/delay conditions. The gate covers 6,160 single-player baseline
steps, 880 item visits, 132 contention cases and three retry/restock cases across
2/4/16 players and all three renderers. Enemies, kill prerequisites and Ankh completion remain rejected; the later
weapon milestone adds bounded passive acquisition. Co-op stays partial; 17/18 are delivered.
See [pickup evidence](coop-pickups-validation.json).

The [original weapon acquisition milestone](coop-weapons.md) adds nine original
weapon pickups and passive acquisition/equip timing to private traversal. Existing
LIFO queue order, ammo grants, PC priority and lower/switch/raise animation match
single-player across 32,560 baseline steps and 44 observer/map views. All three
renderers pass. A conservative preflight requires outstanding weapon items plus
each player pending queue to fit ten entries. Firing remains disabled; maps without
weapon definitions keep their prior traversal behavior until an explicit choice
activates the later selection phase. Entry 17 remains partial;
17/18 are delivered. See [weapon evidence](coop-weapons-validation.json).

The [agreed weapon-selection milestone](coop-selection.md) adds per-player direct
weapon choices to the complete traversal batch, including carried weapons on maps
without pickups. Existing availability, input gates and equip animation remain;
observer-local selector APIs reject co-op. The gate compares 33,440 single-player
steps across 44 observer/map views, including 22 selection/pickup priority cases,
simultaneous team choices, pause/rejection and fresh-entry retry. All three renderers
pass. Firing and shared campaign combat remain unfinished; entry 17 stays partial
and 17/18 are delivered. See [selection evidence](coop-selection-validation.json).

The [shared direct-damage milestone](coop-damage.md) adds a private campaign
adapter for registered players/enemies, preserving original difficulty, armor,
immunity and shared enemy rewards without arena frag rules or observer effects.
It passes 179,420 original-routine comparisons, 968 rejection guards and all three
renderers; the existing combat sanitizer suite passes 26,435 assertions on all
16 original maps. Player-sourced player hits and explosions reject pending team
rules. Weapon/enemy dispatch remains disabled. Entry 17 stays partial; 17/18 are
delivered. See [damage evidence](coop-damage-validation.json).

The [shared blast-planning milestone](coop-blasts.md) adds preflighted enemy-owned
blasts and player-owned enemy-only blasts to the private campaign adapter. Each
target receives the original single-player formula independently, preventing the
0x67 reduction from compounding across teammates. Existing single-player/arena
blast behavior remains unchanged. The gate passes 19,184 plans, 298,224 original
single-target evaluations and 572 rejection guards across all three renderers.
The later [friendly-fire policy](coop-friendly-fire.md) admits player-owned blasts including players;
attack dispatch was absent at that milestone. Entry 17 remains partial; 17/18 are delivered.
See [blast evidence](coop-blasts-validation.json).

The [co-op ranged-enemy milestone](coop-ranged.md) completes original non-boss
controller admission: CF/D1/D2/D3/D4/D6 join CD/CE/D0/D5. Native66/67/6B attacks,
Prion conversion and corpse lifecycle run in shared traversal. Private provenance
keeps projectile ownership valid after shooter removal or slot reuse, without
player credit. The gate compares290400 single-player steps across264 observer/map
cases, plus actual projectile fatalities/retries and capacity recovery. The subsequent [boss milestone](coop-boss.md) admits bounded bosses.
Individual lifecycle, remaining audio/devices, networking and launch remain.
Entry17 remains partial;17/18 are delivered. See [evidence](coop-ranged-validation.json).

The [co-op Prion milestone](coop-prion.md) adds original weapon7/type69 conversion
and its E2 attachment for the admitted CD/CE/D0/D5 enemies. All ten original
weapons now execute in private traversal. First enabled Prion intent enables the
native nearest-hostile policy, doubled converted updates/animation, health boost
and drain. Converted enemies can still attack players; they are not teammates.
The gate compares 31,680 single-player steps and 88 conversions, with simultaneous
fire, capacity exhaustion, converted melee, effect cleanup and explicit retry.
Remaining original controllers, individual lifecycle, remaining audio/devices,
network and launch remain. Entry17 stays partial; 17/18 are delivered.
See [evidence](coop-prion-validation.json).

The [co-op Time Strike milestone](coop-strike.md) adds original weapon9/typeE3:
native targeting, empty gestures, freeze, falling cadence and delayed explosion.
Original E3 grants no player hit/kill credit; separate private caster metadata
preserves self-damage and the Friendly fire setting. The gate compares 31,680
single-player steps, 88 effects and all admitted CD/CE/D0/D5 targets, plus actual
blast retries, simultaneous casts and full-pool recovery. Prion7/conversion,
remaining original controllers, individual lifecycle, remaining audio/devices,
network and launch remain. Entry17 stays partial; 17/18 are delivered.
See [evidence](coop-strike-validation.json).

The [co-op bomb milestone](coop-bomb.md) adds original weapon 8: native cooldown,
ammo, switching and enemy-only sector-reject damage, with shared rewards and
next-phase kill-count encounters. Bombs exclude players under either Friendly
fire setting and do not allocate projectiles or change projectile scheduling.
The gate compares 31,680 single-player steps and 132 shots across every observer
in 2/4/16-player teams. Dedicated cases cover simultaneous firing, rejected
sectors, disabled controls, pause, switching and explicit hazard retry.
Weapons 7/9, other original controllers/conversion, individual lifecycle,
remaining audio/devices/network/launch remain. Entry 17 stays partial; 17/18
are delivered. See [evidence](coop-bomb-validation.json).

The [co-op cannon milestone](coop-cannon.md) adds original weapon 10/type67
flight, rolling, wall bounces, penetration and explosions. Per-projectile owner
credit preserves shared rewards and hit statistics. Actual teammate contacts use
the agreed Friendly fire rule; cannon/rocket contacts retain native projectile
health transitions. The gate compares 31,680 single-player steps, 352 shots,
1,922 bounces and 14,674 rolling steps, plus 44 teammate cases, 22 fatal retries,
three full-pool cases and six projectile contacts. Weapons 7-9, other original
controllers, individual lifecycle, remaining audio/network/launch remain.
Entry 17 stays partial; 17/18 are delivered. See [evidence](coop-cannon-validation.json).

The [co-op rocket milestone](coop-rockets.md) adds original weapon 6/type65
creation, flight, collision and explosions to private co-op. Original self-damage
and toggleable Friendly fire apply to actual impacts. Authored pickup/enemy
identities survive shared-slot reuse; mixed actors follow original mutable-pool
scheduling. Full-pool firing preserves ammo and recovers when capacity is freed.
The gate covers 31,680 single-player comparison steps, 748 rockets, 44 authored-slot
reuse cases, 44 teammate/self-hit cases, 22 fatal retries and three full-pool/swap
cases across 2/4/16 players and all three renderers. Other projectile types,
controllers, conversion, individual lifecycle, remaining audio/network/launch
remain. Entry 17 stays partial; 17/18 are delivered. See [evidence](coop-rockets-validation.json).

The [co-op melee/hitscan milestone](coop-hitscan.md) adds original weapon IDs 1-5
through explicit canonical held/pressed fire. It retains native aiming, ammo,
buffering, animation/cadence, enemy damage/rewards and the chosen friendly-fire
policy. Actual kills feed shared defeat accounting. The gate compares 105,600
steps with single-player execution, including 4,576 shots and 110 enemy kills;
44 simultaneous teammate-policy cases include 22 real-fire fatal retries.
The later rocket milestone admits weapon 6. Firing IDs 7-9 still rejects; other
controllers, projectile types, individual lifecycle, remaining audio/network/
launch remain unfinished; entry 17 stays partial and the total stays 17/18.
See [evidence](coop-hitscan-validation.json).

The [co-op friendly-fire milestone](coop-friendly-fire.md) implements the chosen
policy: original self-damage stays enabled, while teammate damage is toggleable
and defaults off. Direct hits and player-owned blasts share the policy; protected
teammates remain part of full blast preflight. The private session setting invalidates
stale commands on change and survives retry and map advancement. Expanded gates
cover 2,325,596 original damage comparisons, 50,864 blast plans, 44 policy lifecycle
cases and 176 policy cancellations. Individual lifecycle, remaining controllers/audio,
network and launch are still unfinished; later weapon milestones admit IDs 1-6 and 10.
Entry 17 remains partial; 17/18 are delivered. See [evidence](coop-friendly-fire-validation.json).

The [co-op original footsteps milestone](coop-footsteps.md) adds original walking
cues to the private PCM stream through a separate opt-in. Capture uses the original
camera cadence and PC grounded-displacement filter, then publishes only after a
successful living-team tick. Observer audio is centered; teammates use existing
PC positional routing. An independent quiet world verifies unchanged traversal
and camera history. The gate covers 44 observer/map cases, 10,560 traversal/PCM
comparisons and 220 cancellations, with mixed XM/authored audio and all three
renderers. Other native sounds, replacement-sound layering, devices, networking
and launch remain unfinished. Entry 17 stays partial; 17/18 are delivered.
See [footstep evidence](coop-footsteps-validation.json).

The [co-op authored sounds milestone](coop-sounds.md) adds optional event cues
and ambient emitters to the private PCM consumer. It preserves ordinary campaign
sound ordering, observer spatialization, looping, voice limits and start/stop
conditions. Disabled history prevents late one-shot replay; retry and advancement
replace effects atomically. The gate covers 46 observer/map cases, 3,680 exact
frontend-policy PCM comparisons, 230 cancellations and seven late attachments,
including 64 sounds/events and 16 emitters. The later footsteps milestone adds
original walking cues; other native gameplay SFX, audio devices, networking and
launch remain unfinished. Entry 17 stays partial; 17/18 are
delivered. See [sound evidence](coop-sounds-validation.json).

The [co-op XM music milestone](coop-music.md) adds optional synchronous PCM
playback for map-entry tracks and shared event-driven changes. Selection is
observer-independent, including same-track restarts and authored silence. Pause,
fatal/error and completion suspend transport; retry and advancement replace music
atomically with the new world. The gate covers 46 observer/map cases, 3,680
single-player event/PCM comparisons, 222 cue changes, 322 cancellations and the
64-track boundary. This introduced the private music consumer; authored effects/ambient routing
is covered by the later sounds milestone. Device, worker and launch integration
remain unfinished. Entry 17 stays partial; 17/18 are
delivered. See [music evidence](coop-music-validation.json).

The [explicit campaign advancement milestone](coop-advance.md) adds atomic
next-map transitions with the existing inventory carry/reset policy, per-player
view preferences and a shared score copied once. Fatal retry restores the accepted
map-entry state; final completion retains a frozen inspectable world. Cancellation,
construction failure and unsupported destinations preserve the current attempt.
The gate covers 44 single-player inventory baselines, 44 advances, 44 accepted-entry
retries, 44 completions and 220 cancellations in all three renderers. This remains
a private session API without network or launch integration. Entry 17 stays partial;
17/18 are delivered. See [advancement evidence](coop-advance-validation.json).

The [shared original exit milestone](coop-exits.md) admits the original Ankh
pickup and adds read-only session exit eligibility. Any canonical teammate may
occupy a sector exit; Ankh mode uses shared collection observed at the next
active control phase. Fatal and paused attempts remain ineligible, and fresh
retry restores the item and clears collection. Validation covers 1,760 native
single-player steps, 276 canonical exit-slot cases, 22 contention cases and 44
fatal/retry cases across all three renderers. That milestone did not advance maps
or carry inventory; explicit advancement is added above. Entry 17 remains partial;
17/18 are delivered. See [exit evidence](coop-exits-validation.json).

The [original CE knockback milestone](coop-knockback.md) adds thing11 to private
co-op traversal. Damage and push follow the actual contacted teammate, even when
pursuit selects another player. Enemy impulses survive until the next movement
phase; existing ordered peer pushes retain priority. Pause/rejection preserve
pending pushes, and explicit fatal retry clears them. The gate passes 48,400
single-player comparison steps, 22 contact/pursuit and peer-priority cases,
three controlled-contact fatal/retry cases and all three renderers. Original
controller ROM checks and enemy/player/combat sanitizers also pass. Entry 17
remains partial; 17/18 are delivered. See [knockback evidence](coop-knockback-validation.json).

The [shared encounter-progress milestone](coop-encounters.md) enables existing
`afterKills` conditions for supported private co-op enemies and fixed pickups.
Each defeated authored enemy counts once, including uncredited CD suicides;
counts survive corpse removal and reset on explicit retry. Existing switch,
region, event, delay and spawn-clearance conditions still apply. The gate compares
44,000 single-player steps across 44 observer/map cases, with 132 counted enemies,
conditional pickup collection and progress/fatal/retry checks in all three
renderers. This adds no objectives, drop rules or scripting. Entry 17 remains
partial; 17/18 are delivered. See [encounter evidence](coop-encounters-validation.json).

The [original melee-enemy milestone](coop-melee.md) adds D0/thing7 and D5/thing6
controllers to the private shared enemy phase. Their original contact attacks,
pain/death/corpse handling and D5 hide/emerge cycle run alongside CD. Enemy
activation now retains the existing 128-unit clearance rule around every living
teammate. Validation covers single-player baselines, mixed controllers, observer
independence, clearance boundaries and real contact-death retry. Other enemies,
weapon/projectile dispatch, team damage rules and campaign/network integration
remain unfinished. Entry 17 stays partial; 17/18 are delivered. See
[melee evidence](coop-melee-validation.json).

The [original CD enemy milestone](coop-cd.md) runs the existing thing9 controller
in private co-op traversal: activation, pursuit, damage, detonation and corpse
removal. Each actor targets the nearest living teammate independently of the
render observer; ties use canonical player order. The gate compares 30,800 native
single-player steps across 44 observer/map cases and all three renderers, with
real blast fatal/retry and target tie/reselection checks. Other enemies, firing,
team damage rules and campaign progression remain unfinished. Entry 17 stays
partial; 17/18 are delivered. See [CD evidence](coop-cd-validation.json).

### Custom multiplayer arenas

Entry 16 is delivered for **custom competitive arenas using existing gameplay**.
Author BSP/convex geometry, single-palette artwork, supported animated materials
and scenery, 1..16 player starts, original pickups and item pads with one of the
four original replenishment schedules. Existing arena-aware asset inspectors,
**Arena Settings**, **Compile Arena Preview**, **Play Arena** and **Export Arena
Mod** cover the folder/GRO authoring workflow. Runtime packages contain one arena;
no new weapons, AI, pickup effects or campaign behavior are introduced.

The native browser discovers arena-only sources and exported `.ssamod` files.
**Multiplayer > Arena selection** lists enabled arenas and their capacities, plus
**Original arenas**. Host/Join revalidates the selected package and exact catalogue
identity before owning bytes or networking. Matching source and runtime packages
interoperate; changed metadata/content rejects. Cancellation and rejoin retain
sealed bytes, while disabling the owner or rescanning requires reselection.
Original/custom single-player entry retires the selection. There are no automatic
content downloads, arena saves or live arena reloads.

The [selection guide](arena-selection.md) and
[delivery evidence](arena-selection-validation.json) complete the earlier
[native geometry](custom-arena-preview.md), [network](custom-arena-network.md),
[original items](custom-arena-items.md), [source launch](custom-arena-source.md),
[asset inspectors](arena-editor-validation.md), [settings](arena-settings.md),
[runtime packages](arena-runtime-packages.md) and [discovery](arena-discovery.md)
milestones. Validation covers native admission, 1/4/16-player simulation, all three
renderers, actual editor workflows, two/four-process matches, real menu controls,
immutable retries and original campaign/multiplayer regressions. These automated
local tests do not claim a manual LAN/Internet playthrough.

## Scrapped from planned scope

These are removed from the future feature list, not deferred. This does not remove
an existing narrower feature that shares a name or underlying subsystem.

- Scrolling wall textures
- Translucent glass
- Textured floors
- Textured ceilings
- Per-pixel fence bullet masking
- Configurable surface effects
- Destructible scenery
- Interactable scenery
- Object drops and rewards
- Box and oriented-box colliders
- New enemy AI and attacks
- New weapon mechanics
- New projectile behaviors
- New pickup effects
- General gameplay scripting
- Additional mover behaviors
- Custom effect definitions
- Branching campaigns
- Persistent campaign variables
- Custom objectives and secrets
- Mid-level saves
- New NETRICSA dossiers
- Custom dossier discovery rules
- Sound zones
- Cutscene voiceover
- Synchronized subtitles
- Scripted cameras
- General cinematic sequencing
- Custom replacement sprite layouts
- Custom actor animation schedules
- Custom HUD and menu layouts
- New fonts and glyph metrics
- Mod localization

## Existing features stay available

Preserve the current native consumers and their profile-specific limits:

- Custom sector maps, wide/convex geometry, skies, water/lava and existing surface
  effects; static fences and short railings with their current collision policy.
- Static and animated/directional scenery with existing collision shapes. Scenery
  animation is distinct from new schedules or behavior for original gameplay actors.
- Original enemy/item adapters, health overrides, existing loadouts, encounters,
  region events, switches, doors/lifts and teleports. Existing objective-like
  exit/encounter conditions are not removed by scrapping general objectives.
- Linear campaigns, inventory carry/reset, map-entry checkpoints, original
  completion screens, text/image chapter stories and supported NETRICSA level
  text/discovery carry. Existing original dossiers remain.
- Custom campaign level XM music and original audio behavior.
- Original graphic/frame/font-sheet replacements within their admitted layouts,
  existing semantic decal replacements and ordered graphics layers.
- Editable `.gro` sources, SLADE's existing tools, automatic source preparation,
  package validation, linked profiles, mod browser and separate content progress.
- Existing original multiplayer arenas and their gameplay/network contracts.

Keep one selected texture family and shared world palette per scene, strict
indexed artwork, binary transparency and sector-based flat geometry. RGB materials,
mixed texture families in a scene, slopes, arbitrary world meshes and the removed
per-wall sky-height extension are not reopened by this decision. Original consumer
palette domains and existing per-map palette selection remain unchanged.

## Dependencies and boundary decisions

These are implementation considerations, not additional retained features. None
automatically reinstates a scrapped item or silently drops a retained candidate.

| Retained candidate | Relationship to scrapped scope | Resolution or decision needed |
| --- | --- | --- |
| Animated walls and fences | Could be confused with scrolling, glass, configurable effects or per-pixel collision. | Timed frame selection can use existing opaque/index-0 material policies and unchanged geometry/collision. These scrapped features are not prerequisites. Sharing an animation mechanism between walls and fences is a possible design, not a settled contract. |
| Event-driven music changes | General gameplay scripting and sound zones are scrapped. | Implemented through named existing one-shot gameplay events, including their region/switch/dependency/delay conditions. Music bindings only select a predecoded track or silence; no script VM, sound zones or new encounter conditions. |
| Sound effects and ambient emitters | New weapon/projectile/pickup behavior, sound zones, voiceover and general effects are scrapped. | Bind audio to existing actions and positional emitters. Audio replacement must not change those actions' gameplay semantics. Radius/attenuation for an emitter does not authorize zone transitions. |
| Dedicated asset editors | Many draft asset kinds are now out of scope; custom game UI is scrapped. | Target implemented features and retained candidates. Toolkit UI work is distinct from mod-authored HUD/menu layouts. Existing draft templates remain untouched; their presence is not an implementation promise. |
| Sprite timeline and pivot editor | Custom actor schedules and replacement sprite layouts are scrapped. | Edit supported scenery animation and pivots within current admission limits. Original-asset inspection/repainting must preserve original schedules, dimensions and part layouts. |
| Original SSA map importer | Original maps can contain scripts/events that cannot be expressed by the retained custom subset. | The delivered importer provides source drafts and admitted map previews with explicit adaptation/omission reports. Complete behavioral import remains a limitation; it must not silently add general scripting or claim lossless parity. Original archives may be read internally from the ROM without restoring unrelated archive editing to SLADE. |
| Composite texture compilation | Glass, scrolling and independent material palettes are excluded. | Produce ordinary admitted indexed textures or binary masks using the selected palette. Do not infer runtime layering, partial alpha or scrolling support from editor composition. |
| Live mod reload | Arbitrary state restoration can overlap with scrapped mid-level saves and persistent authored variables. | Delivered as bounded in-place current-map artwork reload with identical palette, geometry, layouts, timelines and gameplay. The existing live world stays allocated; no state serialization/restoration is introduced. Other edits require an explicit preview restart or campaign session relaunch. This is real asset reload, not restart-only support; live audio, original replacements and arbitrary structural updates remain outside this boundary. |
| Per-asset incremental compilation | Live reload and combined packages need accurate dependency invalidation. | Track transitive source dependencies and validate results; incremental compilation does not by itself require or provide live reload. |
| Automatic cache cleanup | Deleting sources, installed mods, saves or active cache generations is not authorized by this feature. | Prune only disposable prepared-content generations under the cache ownership/locking contract. This candidate is separate from the earlier blocked repository cleanup task. |
| Custom multiplayer arenas | No new weapons, projectile logic or pickup effects are planned. | Geometry/scenery previews and explicit folder/GRO launches reuse existing competitive behavior, authored starts, original pickups and original item-pad schedules with mode-2 content agreement and native/network validation. SLADE has arena settings, runtime export, compile and solo play actions. Single-arena runtime packages support explicit Host/Join, native catalogue discovery and Multiplayer > Arena selection. Entry 16 is delivered within this existing competitive gameplay scope. Additional gameplay must be synchronized and tested without reviving excluded mechanics. |
| Co-op campaigns | General scripting, new enemy AI, branching, persistent authored variables and mid-level saves are scrapped. | The launcher uses authored team starts, original controllers, bounded boss phases, shared encounter and exit conditions and existing campaign inventory rules. Players request individual respawn with current weapons and ammo. The entire team must agree to retry from map entry, advance or finish. |
| Multiplayer mod compatibility | Content agreement alone does not synchronize custom gameplay. | Delivered for original replacement packs and custom competitive arenas with distinct admitted modes and synchronized gameplay. Stock protocol and simulation are preserved. Co-op uses its own v4 admission, agreed commands and per-tick gameplay checksums. |
| Campaign and original replacements in one mod | Existing independent consumers and graphics layering must coexist without enabling scrapped gameplay changes. | Define ownership, conflicts, validation and cache identity for combined content; preserve original-layout restrictions and separate existing progress contracts. |
| Automatic map reference retargeting | Stable references are needed by current events and importer/editor changes. | Retarget references to supported definitions during editing; do not expand the action vocabulary or revive general scripting. |

The main retained relationships are: wall animation with fence animation; sound
effect bindings with ambient emitters; source dependency tracking with incremental
compilation/reload/combined packages; and mod compatibility with custom arenas and
co-op. These relationships do not specify delivery order.

## Current implementation references

- [Gameplay, encounters, movers and NETRICSA](modding-gameplay.md)
- [Static and animated scenery](modding-static-sprites.md)
- [Masked walls](modding-masked-portals.md)
- [Story presentation](modding-campaign-presentation.md)
- [XM playback](xm-music.md)
- [Original graphics](modding-original-graphics.md) and [decals](modding-decals.md)
- [Editable sources/cache](modding-source-mods.md) and [mod browser](mod-browser.md)
- [SLADE SSA](../editors/slade-ssa/README.md)
- [Windows co-op setup and controls](coop-frontend.md)

This roadmap changes documentation only. Existing draft schemas are retained for
compatibility/reference; their runtime support is still determined by native
admission and the implemented consumer contracts.
