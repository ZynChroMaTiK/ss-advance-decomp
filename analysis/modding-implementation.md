# Retained modding implementation

> **19 December 2026 - Current level scope**
>
> The [level review and migration guide](level-feature-review.md) supersedes
> conflicting entries below. The new scope keeps 89 of 96 level options.
> Original roadmap items 1, 2 and 11 were delivered and subsequently retired.
> The historical 18-item count describes the earlier release.


Implementation was authorized on 2026-11-05 for the 18 retained entries in
[the roadmap](modding-roadmap.md). The 33 scrapped entries remain excluded.
All 18 retained features passed their respective delivery checks.
[Copper Tide and Dry Dock](copper-tide.md) are the new showcase. The existing
Asterion Signal pack, other installed packs, ROM and saves remain intact.

As of 2026-12-19, **18/18** retained features are
delivered. Dedicated asset editors (entry 7) passed the
[integrated workflow gate](editor-workflow-coverage.md). The bounded original SSA
map importer (entry 10), bounded live artwork reload (entry 13) and multiplayer
mod compatibility for original arenas (entry 18) and custom multiplayer arenas
(entry 16) are delivered. Co-op campaigns (entry 17) passed
[uninterrupted acceptance](coop-acceptance.md). The showcase has its own
[feature guide](../editors/slade-ssa/examples/copper-tide/README.md).

The [numbered remaining co-op checklist](modding-roadmap.md#numbered-remaining-work-toward-1818)
tracks **10/10 subtasks complete** beyond the existing private foundation. The
[verified v4 owner](coop-checked.md) runs a checksum exchange before gameplay
and after each accepted tick, retains mismatch diagnostics, samples PC controls
and processes individual respawn requests in slot order. The native checks cover
2, 4 and 16 players with both Friendly fire settings. Each player explicitly
accepts a retry, map change or final completion. A cancelled load leaves the
prior world intact. All peers check the proposed state before committing it.
The private [gameplay music path](coop-gameplay-music.md) supports native
level and boss music, optional root soundtrack replacements and authored XM
tracks and stops. [Native observer presentation](coop-visuals.md) adds classic
HUD and weapon views, player colors and original animated effects to the checked
owner in Original, Software and Vulkan.
[Live audio](coop-checked-audio.md) connects the session mixer to Windows
output, including waits, respawn, team decisions and failure cleanup.
The [Windows launcher](coop-frontend.md) adds campaign ZIP selection, host
and guest setup, slot and rule choices, readiness, voting, departure and
return to setup. Six teams in 44 Windows processes finished a three-map
campaign over UDP loopback with both boss types, full death waits, requested
respawn, team retry, advancement and completion. Three runs recovered from
packet loss and duplication. See the [report](coop-acceptance-validation.json).

## Multiplayer mod compatibility

The following milestones describe earlier components at the time they shipped.
The checked owner builds on the earlier v1 admission and v2 command APIs.

The [private owned execution milestone](coop-live.md) adds opt-in live constructors
and exact-token submit/step calls to the existing connection owner. Polling never
ticks gameplay. Each accepted step executes one agreed UDP batch, validates native
postconditions and then acknowledges the relay. Failure retains the world without
replay; fatal stops are local, not synchronized lifecycle operations. The native
gate passes 36 teams, 264 observer worlds and 25,344 owned-versus-direct ticks,
with 1,056 guards and 792 renderer draws. Owner sanitizers pass 48 legacy and 64
live cases. Private owned execution is checked; simulation checksums, network
lifecycle, input/presentation/frontend integration and end-to-end validation
remain. Entry 17 stays partial and overall delivery remains **17/18**.

The [private UDP relay milestone](coop-relay.md) joins admission to bounded command
rounds in protocol domain `0x53434f02`, preserving the older admission and arena
paths. Verified canonical slot mapping, one future input per guest, reliable-send
backpressure and absolute round deadlines are implemented. Portable sanitizers
pass 559 cases. Actual UDP drives 264 native observer worlds through 25,344 ticks
matching direct-input references across 36 teams. That gate uses caller-owned
worlds; the later owner milestone adds explicit owned execution. Checksums, lifecycle agreement and playable
integration remain. Entry 17 stays partial; overall delivery remains **17/18**.

The [private command-round milestone](coop-commands.md) adds a bounded codec and
one-round sequencer for canonical co-op input. It validates full batches, preserves
pending sends under backpressure, rejects wrong epochs and duplicate messages,
and requires explicit commit after native execution. Portable sanitizer tests
pass 1,935 rounds; native twin-world tests pass 25,344 decoded-versus-direct ticks,
528 pause/rejection guards and 792 renderer draws. The messages are handed off in
memory; the later relay adds admitted UDP and the owner adds explicit execution.
Simulation verification remains unfinished. Entry
17 stays partial and the delivered total remains **17/18**.

The [private live-world admission milestone](coop-connection.md) adds an owned
native session around the existing agreement transport. It derives the descriptor
from that exact fresh world, keeps its address stable through admission, rejects
local entry drift and retains the world after failure. Cancellation and failed
close preserve ownership. The gate passes 36 teams, 264 observer worlds, 348
cancelled opens, 792 renderer draws and separate owner sanitizer checks. This
completes private live binding through admission. Later milestones add ordered
commands and owned execution; simulation
checksums, synchronized lifecycle operations and playable integration remain;
entry 17 is partial and the delivered total remains **17/18**.

The [private co-op agreement milestone](coop-agreement.md) adds a new admission
domain over existing reliable UDP. Native tick-zero sessions produce immutable
descriptors binding full package and ROM digests, map, generation, player count,
Friendly fire and requested respawn with current weapons/ammo. Host slot zero
and distinct guest slot claims must fill the authored roster before the
confirm/ready/commit barrier. Arena protocols remain unchanged. This validates
descriptor agreement only; the later connection wrapper supplies live binding.
Later milestones supply command ordering and owned execution. Simulation checksums
and campaign lifecycle operations still need network integration.
Entry 17 remains partial and the delivered count remains **17/18**.

The [private Windows output milestone](coop-audio-device.md) adds an owner-thread
adapter for existing combined co-op PCM. Three 10 ms buffers retain ownership
until returned by the sink; pause, detach and session epoch changes flush output.
Failed driver cleanup keeps buffers alive for retry. Output failures remain
isolated from committed gameplay and consumer enablement. The gate passes 264
observer cases, 25,344 unchanged simulation steps, 14,060,256 matched PCM frames,
792 guards and nine muted Windows device runs. Portable queue sanitizers and
WinMM fault substitution cover error recovery. This is a private library, with
no launch UI integration or listening-test claim. Gameplay music policy, native
visual effects, frontend scheduling, networking and end-to-end validation keep
entry 17 partial and the overall count **17/18**.

The [original sound replacement milestone](coop-sound-replacements.md) extends
the private co-op export with an optional owned `SSASFX01` bank compiled from
existing root `sounds` mappings. All original sound consumers use it, missing
slots retain ROM fallback, and retry/advance/reattachment preserve the bank.
Authored sounds/emitters and XM remain independent. Legacy payloads and identity
are unchanged; banked sessions include the bank digest in their identity.
The gate passes three authoring tests, 26 malformed-input checks, cancellation
at all admission checkpoints and 14 audio suites: 2,424 cases and 1,822,272 PCM
comparisons with complete and sparse banks. This closes the private SFX-bank
gap; gameplay music/device, visual, network, launch and end-to-end integration
remain. Entry 17 stays partial and the overall count stays **17/18**.

The [original effect-sound milestone](coop-effect-sounds.md) adds a private
consumer for original weapon impacts, projectile explosions, Time Strike landing
and requested respawn cues. Original particle/impact routines operate on detached
storage; full gameplay-pool capacity suppresses particle cues without allocating
cosmetic actors or changing gameplay. Its expanded gate passes 197,120 PCM/world
comparisons across 308 cases and 22 requested respawns. Visual particle lifetimes,
gameplay music/devices, networking, launch and end-to-end
validation remain. Entry 17 stays partial; the total remains 17/18.

The [original hurt-sound milestone](coop-damage-sounds.md) adds a private consumer
for player hurt15/16 and environmental lava. Copied candidates and original
weapon8/9 flash requests drive per-player native presentation clocks, without
changing damage, visible palettes or Friendly fire. Its gate passes 98,560
PCM/quiet-world comparisons across154 observer/weapon cases, plus49,152 original
damage comparisons in the focused sanitizer test. The later effect milestone
covers impact/projectile and respawn sounds. Replacement banks, native visual
presentation, gameplay music/devices, networking and launch remain;
entry17 stays partial and the overall total stays17/18.

The [original mover-sound milestone](coop-mover-sounds.md) adds an independent
private consumer for original door/lift loops and endpoint cues. Copied callback
snapshots preserve native positions and command order, including simultaneous
stops. Accepted muted ticks retain history; enablement resumes active loops
without replaying endpoints. The gate passes 45,056 PCM/quiet-world comparisons
across 88 observer/map cases, with 12,614 endpoints and 155,730 loop observations.
The later hurt milestone covers damage cues. Impact/projectile/respawn sounds,
replacement banks, gameplay music
and devices, networking and launch keep entry 17 partial and the total 17/18.

The [original enemy-sound milestone](coop-enemy-sounds.md) adds an independent
private consumer for enemy-controller cues and native CD/CE distance loops.
Copied batches publish after accepted ticks; muted ticks retain loop history.
Enemy retirement freezes one-shot tails and stops loops without following a
replacement projectile. The original D0/D5 controller silence is preserved.
The gate passes479600 native PCM/quiet-world comparisons across264 observer
cases, plus lifecycle and overflow checks. Remaining gameplay sounds,
replacement-bank/device integration, networking and launch keep entry17 partial.

The [original player-sound milestone](coop-player-sounds.md) adds a private PCM
consumer for all ten weapons, pickups, switches, jump/landing and individual
player death. Copied cue batches publish after accepted ticks, with isolated
presentation errors, observer/peer positioning and native held-loop lifetime.
Disable/re-enable, retry and advancement preserve their established contracts.
The rest of gameplay audio, replacement-bank/device integration, networking and
launch remain; this does not complete the audio substep or entry17.

The [individual lifecycle milestone](coop-lifecycle.md) implements the user's
requested respawn policy in the private session: retain current weapons/ammo,
including pending original acquisitions; restore health100/armor0 at a clear
authored start after the original death delay. Surviving teammates continue while
the dead player waits. All-player death requires explicit team retry; exit still
requires everybody alive. Opt-in persists across retry and advancement, with
generation checks protecting stale commands. The gate covers44 observer/map cases,
28688 survivor ticks,44 respawns,44 wipes/retries,22 advances and6 actual boss
projectile deaths. Original lifecycle ROM comparisons, long-wait and gameplay
sanitizers preserve the original single-player/arena paths. See
[the evidence](coop-lifecycle-validation.json). Remaining audio/devices, networking,
launch and end-to-end campaign validation keep entry17 partial and the total17/18.

The [bounded original boss milestone](coop-boss.md) completes the private boss
substep. The user's two authored reinforcement-group choice is implemented in the
compiler, bounded `SSABOSS1` payload and actual SLADE editor. D7/D8 keep original
volleys, phase alternation, waiting, pain/death and splitting projectiles. Groups
retain all authored conditions and spawn clearance, activate on the next active
control phase, and never respawn after defeat. No general scripting was added.
The gate compares 237,600 full single-player scheduler steps across 44 observer
cases, with 198 summons, 44 boss removals, genuine Prion immunity, phase waiting,
retry/cancellation, bound-map advancement and malformed-map rejection. See
[the evidence](coop-boss-validation.json). Original source/provenance and boss
immunity also retain the separate [projectile component gate](coop-boss-projectiles.md).
At that milestone, individual lifecycle, remaining audio/devices, networking and launch remained;
entry17 stays partial and the delivered total stays17/18.

The [co-op ranged-enemy milestone](coop-ranged.md) completes original non-boss
controller admission: CF/D1/D2/D3/D4/D6 join CD/CE/D0/D5. Native66/67/6B attacks,
Prion conversion and corpse lifecycle run in shared traversal. Private provenance
keeps projectile ownership valid after shooter removal or slot reuse, without
player credit. The gate compares290400 single-player steps across264 observer/map
cases, plus actual projectile fatalities/retries and capacity recovery. The subsequent boss milestone above admits bounded bosses.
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

The [shared blast-planning milestone](coop-blasts.md) adds preflighted enemy-owned
blasts and player-owned enemy-only blasts to the private campaign adapter. Each
target receives the original single-player formula independently, preventing the
0x67 reduction from compounding across teammates. Existing single-player/arena
blast behavior remains unchanged. The gate passes 19,184 plans, 298,224 original
single-target evaluations and 572 rejection guards across all three renderers.
The later [friendly-fire policy](coop-friendly-fire.md) admits player-owned blasts including players;
attack dispatch was absent at that milestone. Entry 17 remains partial; 17/18 are delivered.
See [blast evidence](coop-blasts-validation.json).

The [shared direct-damage milestone](coop-damage.md) adds a private campaign
adapter for registered players/enemies, preserving original difficulty, armor,
immunity and shared enemy rewards without arena frag rules or observer effects.
It passes 179,420 original-routine comparisons, 968 rejection guards and all three
renderers; the existing combat sanitizer suite passes 26,435 assertions on all
16 original maps. Player-sourced player hits and explosions reject pending team
rules. Weapon/enemy dispatch remains disabled. Entry 17 stays partial; 17/18 are
delivered. See [damage evidence](coop-damage-validation.json).

The [agreed weapon-selection milestone](coop-selection.md) adds per-player direct
weapon choices to the complete traversal batch, including carried weapons on maps
without pickups. Existing availability, input gates and equip animation remain;
observer-local selector APIs reject co-op. The gate compares 33,440 single-player
steps across 44 observer/map views, including 22 selection/pickup priority cases,
simultaneous team choices, pause/rejection and fresh-entry retry. All three renderers
pass. Firing and shared campaign combat remain unfinished; entry 17 stays partial
and 17/18 are delivered. See [selection evidence](coop-selection-validation.json).

The [original weapon acquisition milestone](coop-weapons.md) adds nine original
weapon pickups and passive acquisition/equip timing to private traversal. Existing
LIFO queue order, ammo grants, PC priority and lower/switch/raise animation match
single-player across 32,560 baseline steps and 44 observer/map views. All three
renderers pass. A conservative preflight requires outstanding weapon items plus
each player pending queue to fit ten entries. Firing remains disabled; maps without
weapon definitions keep their prior traversal behavior until an explicit choice
activates the later selection phase. Entry 17 remains partial;
17/18 are delivered. See [weapon evidence](coop-weapons-validation.json).

The [shared-consumable milestone](coop-pickups.md) adds all 20 original health,
armor and ammo pickups to private traversal. Canonical first-eligible collection
preserves original caps and cell-based contacts; any teammate can arm existing
sector/switch/event/delay conditions. The gate covers 6,160 single-player baseline
steps, 880 item visits, 132 contention cases and three retry/restock cases across
2/4/16 players and all three renderers. Enemies, kill prerequisites and Ankh completion remain rejected; the later
weapon milestone adds bounded passive acquisition. Co-op stays partial; 17/18 are delivered.
See [pickup evidence](coop-pickups-validation.json).


The [explicit team-retry milestone](coop-retry.md) adds an opaque owner for the
admitted content and current native world. A fatal attempt can be explicitly
rebuilt from its exact authored entry; construction/cancellation failure retains
the old world. Generation plus tick guards reject commands from earlier attempts.
The gate passes 10,604 steps, 88 retries, 88 retry cancellations, 12 open
cancellation checkpoints and six native construction failures across all 44
observer/map cases and three renderers. This adds no automatic respawn, carry,
progression or network authority. Entry 17 remains partial; 17/18 are delivered.
See [retry evidence](coop-retry-validation.json).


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


The first [co-op milestone](coop-admission.md) now compiles explicit 2..16-slot
team starts for every campaign map while preserving the exact compiled campaign.
A separate native reader checks the complete campaign, spawn geometry/collision,
map order, payload binding, ownership and cancellation. The private ZIP has no
runtime mod kind or network capability; its admission reader does not initialize a game. Its
[gate](coop-admission-validation.json) passes nine source tests, BSP/convex/wide
native admission, 67 malformed previews and nine cancellation checkpoints per
profile. Folder/GRO exports match, source/plan files stay unchanged and all 55
backend files match both distributions. Current native arena-selection and
campaign-browser regressions pass. Entry 17 remains partial; the count stays
17/18. Shared simulation, combat, progression, death/retry, networking, editor
controls and launch integration remain.

The subsequent [frozen co-op entry milestone](coop-entry.md) constructs one
native world containing every admitted player, without advancing a tick or binding
campaign progress. Strict spawning preserves canonical markers; the existing
authored starting loadout is copied to every player. Original actors/scenery,
map/palette and default loadouts are retained. The new `coop_entry` guard rejects
ordinary simulation, carry/checkpoint/exit progression and artwork reload; it
does not enable arena gameplay. The [entry gate](coop-entry-validation.json)
passes all 44 observer/map combinations for 2/4/16-player BSP/convex/wide fixtures
in Original, Software and Vulkan, plus ownership, invalid-input and construction/
spawn rollback checks. Normal single-player entries still capture carry and tick.
Shared simulation and the remaining co-op workflow are not implemented; entry 17
stays partial and 17/18 remain complete.

The next [private shared-traversal milestone](coop-motion.md) adds complete,
numbered movement batches for 2..16 canonical players in dry maps without actors
or controls. Existing movement, collision, jump and body-animation routines run
independently of the render observer. Whole-batch preflight, pause and stale-tick
rejection preserve state; ordinary ticks/carry/checkpoint/exit/reload remain blocked.
The [movement gate](coop-motion-validation.json) passes 26,400 steps across all
44 observer/map combinations, wall/scenery collision, peer push, jumping and all
three renderers. No gameplay/network mode or launch UI is enabled. Full campaign
simulation/combat, encounters, inventory/rewards, progression, death/retry and
networking remain; entry 17 stays partial and the total stays 17/18.

The [shared-control milestone](coop-controls.md) now adds any-player region
activation, existing all/any event dependencies and delays, and per-player
teleports/cooldowns to private traversal. Native destination collision and player
clearance make occupied arrivals wait, with canonical slot priority. The
[control gate](coop-controls-validation.json) checks 7,920 agreed steps across
44 observer/map combinations and all three renderers. Original single-player
events/teleports retain their policy. Actors, movers, switches and hazards remain
blocked; combat, progression, death/retry, networking and launch support are still
unfinished. Entry 17 remains partial; 17/18 features are delivered.

The next [shared-mover milestone](coop-movers.md) admits existing lifts with
sufficient headroom and event-opened doors, preserving the original contact,
player and mover phase order. Lift passengers now synchronize every co-op slot.
The [mover gate](coop-movers-validation.json) passes 11,264 steps across all 44
observer/map combinations against an independent single-player mover/passenger
baseline, including jumping, landing, pause, rejection and all three renderers.
Closing doors, switches, hazard damage, actors/combat and the remaining campaign
and network workflow are still unfinished. The total remains 17/18 delivered.

The [shared-switch milestone](coop-switches.md) adds original Use to private
traversal, with per-player reach/facing/view/control gates and native one-shot
switch latches. Switch-opened doors now join the admitted permanent-open subset.
The [switch gate](coop-switches-validation.json) passes 7,920 shared steps across
44 observer/map combinations, matching single-player texture/map, switch and mover
state while verifying remote/simultaneous Use, exactly-once triggers and all three
renderers. Closing-door damage, actor/combat and the remaining campaign/network
workflow are still unfinished; entry 17 stays partial and 17/18 remain delivered.

The subsequent custom-arena milestone is recorded in
[custom-arena-preview.md](custom-arena-preview.md). The earlier partial milestone:
private source compilation/native admission now supports authored geometry,
scenery and exact multiplayer starts, with 1/4/16-player deterministic simulation,
combat, respawn and renderer validation. The next
[network milestone](custom-arena-network.md) adds `--arena-preview` Host/Join and
menu re-entry with a separate mode-2 descriptor, full native logical identity and
admitted capacity. Two/four real game processes synchronize 180 ticks; changed
starts/artwork reject before play. The hidden menu gate completes two matches
after the guest's source file is removed, preserving sealed bytes and excluding
profile writes, installed stacks and live reload. Stock regressions pass and all
52 backend files still match. See [network evidence](custom-arena-network-validation.json).
The [original-item extension](custom-arena-items.md) now adds placed original
pickups and authored item pads selecting the four unchanged ROM schedules.
Native checks cover remote collection, player-0 death, hidden activation,
occupied-pad skipping and 1/4/16-player viewpoint agreement; two/four actual
processes run 1,000 synchronized ticks. Its v2 starts extension and mode-2
capability 32 reject incompatible clients before play; geometry-only previews
retain v1/capability 16. See [item evidence](custom-arena-items-validation.json).
The [source-launch milestone](custom-arena-source.md) adds `--arena-source`
folder/GRO launches with explicit `--arena-id`, frozen snapshots and managed
reader/compiler leases. Native admission still owns every cache hit; source and
compiled peers interoperate and cancel/rejoin retains sealed bytes. See
[source evidence](custom-arena-source-validation.json).
The [arena inspector milestone](arena-editor-validation.md) now routes affected
maps through arena validation in the actor, atlas, timeline, material, family and
entry/sky inspectors. Its folder/GRO workflow and native evidence preserve the
existing restricted gameplay, palettes and transactions. The
[arena settings milestone](arena-settings.md) adds read-only placement counts,
original item-schedule selection, Compile Arena Preview and solo Play Arena for
saved folders/GRO. Its bounded inspector publishes only the selected definition;
preview exports recheck snapshots and native source play retains cache leases
and independent admission. See [settings evidence](arena-settings-validation.json).
The [runtime arena package milestone](arena-runtime-packages.md) adds single-arena
flat v2 export, native kind-4 admission, metadata-bound mode-2 agreement and
explicit `--arena-mod` Host/Join. SLADE Export Arena Mod handles folders/GRO.
Native bytes stay owned across cancel/rejoin, with no saves or arena live reload.
See [package evidence](arena-package-validation.json). The subsequent
[discovery milestone](arena-discovery.md) adds source/runtime arena catalogue
admission, owner mapping and deferred loading with native identity/capacity checks.
See [discovery evidence](arena-discovery-validation.json). The final
[selection milestone](arena-selection.md) adds Multiplayer > Arena selection,
player limits, explicit Original arenas, fresh native identity admission before
Host/Join, sealed cancel/rejoin ownership and invalidation on disable/rescan.
Original/custom single-player entry retires the arena selection. The
[delivery gate](arena-selection-validation.json) passes real menu input, source/
package matches, changed-file and capacity rejection, two 180-tick matches,
Original/Vulkan rendering, deleted-file retries and both single-player return
paths. Current-binary package, discovery, original multiplayer and campaign-browser
regressions pass (5,415 browser checks). All 54 backend files match both packages.
**Entry 16 is complete; 17/18 retained entries are delivered.** Co-op and the later
showcase remain; no arena live reload, saves or new gameplay is introduced.

Entry 18 is delivered for explicitly selected original replacement packs in the
existing original arenas. `--host`/`--join` plus `--arena-mod` admits a saved
folder/GRO or compiled replacement-only pack, then exchanges the full native
SHA-256 identity, agreement version, mode and capabilities before configuration
or gameplay. Repacked identical logical content agrees; changed release or PCM
does not. The stock transport compatibility and gameplay packets are unchanged;
opt-in sessions occupy a separate transport domain. Host/Join menu re-entry keeps
the selected pack and gate. No installed stack or implicit mod fallback is used.

Graphics apply before tick zero, including regenerated player shirt colors;
palette/layout/collision/rules/checksums retain the original contract. Existing
XM targets 110..133 and original SFX can be replaced. Arena music outside that
target range retains ROM fallback. Campaign/combined packages, legacy texture
packs, custom modes and live reload are rejected for these sessions.

The [delivery gate](multiplayer-content-validation.json) passes descriptor and
mismatch cases, idle lobby admission, departures, 1/4/16-peer loss/reordering,
native consumers in four arenas, all three renderers, real threaded audio,
menu re-entry and separate game processes. Matching folder/GRO versus compiled
packs reach 180 synchronized ticks; changed release/PCM fail before play. Stock
transport/session/native-arena and hidden Windows-menu regressions pass. All 52
backend files still match native/editor distributions; no backend format changes
were needed. See [the contract and launch examples](multiplayer-mod-compatibility.md).

Custom arenas (16) and co-op (17) must add distinct admitted modes and synchronized
gameplay; comparison of content does not implement those modes. Tests cover local
UDP, not physical LAN/Internet play or authentication. The 33 exclusions and
later showcase remain unchanged.

## Live mod reload

Entry 13 is delivered within the [explicit artwork boundary](live-mod-reload.md).
F5 recompiles saved campaign sources or rereads a compiled standalone preview,
then admits the candidate before changing any live artwork. Compatible wall/fence
mips and material frames, static/scenery frames and custom sky pixels replace
existing owned bytes. Image addresses, animation phases and the entire live
simulation stay intact. Original and Software renderers see the new bytes;
Vulkan's existing per-frame cache comparison uploads them without a renderer change.

The immutable admitted map is retained separately from the WOD that movers and
switches mutate. Native readers validate both revisions. All geometry, palettes,
start positions, placements, image dimensions/pivots, animation schedules and
gameplay metadata must agree. Campaign reload additionally requires unchanged
audio, story, other maps, campaign metadata and root original replacement banks.
Incompatible edits leave the live world/art intact and report the restart
boundary. Ctrl+F5 explicitly restarts a standalone preview after full admission;
campaign changes outside the boundary require restarting Play Mod or the game.
No mid-level save, generalized state migration, multiplayer reload or live audio
bank replacement is introduced.

Campaigns retain owned revised map bytes for retry without moving immutable audio
storage. Accepted reload disables checkpoint writes for the edited session.
Source preparation uses native PID/birth leases; old generations remain pinned.
Play Mod now passes the source locator, campaign choice and cache option through
to the game. Private SSAMENU3 adds bounded source/choice fields to browser receipts,
while preserving SSAMENU1/2 readers and default writer behavior. Compilation
blocks simulation, and the main loop discards elapsed compilation time.

`scripts/test-live-reload.py` checks static and shared eight-direction/two-pose
scenery, changed binary fence holes, mip/frame/sky pixels, all three renderers,
full state/pointer preservation, mutated mover WOD, atomic incompatibility and
malformed rejection, campaign audio/presentation metadata rejection and retry
ownership. Its hidden native frontend exercises F5, explicit preview restart,
folder/GRO compilation, active audio, source receipts and leased generations.
See `analysis/live-reload-validation.json` and `build/live-reload/` logs.

## Original SSA map import

Entry 10 is delivered as a bounded importer with two modes; its delivery gate
passes all 16 maps and the retained draft-mode regression. **SSA > Import Original Map...** reads all 16 maps from the pinned
8 MiB AENP ROM into a new folder. `--map-conversion draft` retains the earlier
sector draft, while `--map-conversion adapted` generates a custom map preview
and refuses publication unless compilation passes. The default CLI mode remains
`draft`. See [the importer guide](original-map-import.md) for commands and limits.

Both modes keep original indexed wall artwork and the selected family palette,
use ordinary UDMF/JSON/PNG sources, and round-trip through GRO. Bounded ROM reads,
source digest rechecks, staged authoring validation, no-link destination checks
and absent-target publication protect existing files. No original archive editor,
engine format, renderer, network protocol or map-budget expansion was introduced.

The preview adaptation adds convex subdivision, normal editable original enemy/
pickup definitions and UDMF placements, source-to-cell/vertex provenance and
per-record conversion reports. Only supported untriggered actors transfer;
health zero retains original enemy defaults. The index-only partition recipes
resolve against the user's ROM. Shapely 2.1.2 is needed only to reproduce those
recipes during development, not to run the distributed backend.

All wall boundaries and source coordinates are retained. One original map-1
ownership defect needs an explicit repair: line 560's front side changes from
sector 84 to 85, closing both boundaries without moving the wall or changing its
sector-87 back side. The draft mode retains the original assignment. Original
mover records, all 116 campaign scripts and their spawn lists, special lines,
things, sectors and vertices remain available in the import report as data.

This is **not a lossless behavioral conversion**. Closed sectors remain static
openings with at least 128 units of clearance. Unsupported floor selectors use
reported colors from the same unchanged palette; original hazards are not
inferred. Portal middles, unsupported pegging/blocking policies and unsupported
or trigger-bound actors are reported. A start may move within its original sector
for cell clearance, with both positions recorded. Original scripts, movers,
switches, teleports, story, audio, exits and multiplayer behavior require authoring.
No scrapped scripting or other excluded feature is restored to obtain parity.

`compiledPreviewReady` indicates successful compilation; `runtimeReady` stays
false for source authoring. Native admission still runs on load. The adapted map
can be compiled and tested as a map preview; authors add its exit/campaign and
other supported controls before using Play Mod or campaign export. The inspector
and map-editor workflows remain available for that work.

`scripts/test-original-map-adaptation.py` writes the delivery evidence to
`analysis/original-map-adaptation-validation.json`: original decoded hashes,
area and wall-boundary conservation, actor mapping/provenance, malformed recipe
and native-data rejection, all 16 source compilations and native loads, every
cell lookup, simulation and Original/Software/Vulkan views, and real Egypt/Rome
folder/GRO map editing with identical runtime recompilation. The earlier draft
checks remain in `scripts/test-original-map-import.py`. No full manual playthrough
or faithful original campaign progression is claimed. Asterion, installed packs,
ROM, saves, all implemented features and all 33 exclusions remain intact.

## Material animation

Authored gameplay maps accept an optional `animation` on `ssa.material`:

```json
"animation": {
  "frames": [
    {"image": "images/fence.png", "ticks": 3},
    {"image": "images/fence-next.png", "ticks": 5}
  ],
  "loop": true
}
```

There are 2..32 frames, each lasting 1..3600 active 60 Hz ticks. All frames use
the map's single palette, base dimensions and opacity policy; the first compiled
frame must match the base image. Each frame receives the existing three nearest
mips. Binary index-zero fences remain binary. Animation never changes collision,
shot blocking, UV scale, wrapping, geometry, or the original actor schedules.

Each material starts at phase zero on entry/retry. All banks advance on active
simulation ticks, including offscreen banks; pause and completed levels freeze
them. Repeated renders do not advance time. Nonlooping sequences hold their final
frame. Switch texture selection selects the corresponding bank at its current
phase; switches do not reset a material's timeline. Original ROM wall replacement
and the legacy single-room preview reject animated definitions explicitly.

`material-animation-v1` is required exactly when a campaign contains animation.
SSAMAP04 flag bit 12 adds `SSATEXA1` after any `SSAARCH1` block. The block contains
u16 bank count and zero reserved word, then ascending unique texture-index banks:

- Four u16 words: base texture index, frame count, loop (0/1), reserved zero.
- Per frame: u16 ticks, u16 reserved zero, u32 byte count, column-major pixels.

Dimensions come from the existing texture descriptor. At most 64 banks and 6 MiB
of frame pixels are allowed within the existing 8 MiB prepared-map limit. Native
admission checks all counts, lengths, first-frame equality, flags and reserved
fields before publishing owned frame/mip allocations. Bit 10 remains rejected.
ROM, multiplayer protocol and legacy static-map bytes are unchanged.

Validation: [native/source report](material-animation-validation.json), generated
by `python scripts/test-material-animation.py`. It checks malformed inputs,
campaign capability admission, all mips, loop/finish, overflow-safe clock advance,
pause, unchanged fence blocking, and Software/Original/Vulkan rendering at both
level and pitched views. No full playthrough or reflected-animation visual test
is claimed.

## Composite textures

An optional `layers` array on a material overlays indexed PNGs on its existing
base `image`. Layers are applied in list order:

```json
"layers": [{"image": "images/grille.png", "x": 0, "y": 16}]
```

There are 1..32 layers, canvas/layer dimensions at most 512x512, integer offsets
in -512..512, clipping at the canvas edges, and at least partial overlap. A masked
layer skips index zero; an opaque layer copies every index. The output keeps the
base image's palette and opacity. No blending, scrolling, RGB conversion or
runtime layers are introduced. Animated composites apply the same layers to
every frame before mip generation.

SLADE's generated texture resources, custom-map compiler and original-wall
replacement compiler use the same compositor. Linked packages relocate each layer
path. Existing indexed image editing and JSON definition editing author these
inputs. The dedicated material editor below now provides layer ordering, offsets,
frame timing and compiler-backed previews. Compiler tests remain in
`editors/slade-ssa/tests/test_material_layers.py`.

## Combined campaign and original graphics

A single editable `.gro` may contain campaigns plus canonical `graphics`
replacement mappings. Import Original Assets can add replacements to that source.
The browser presents one owner/enabled/order entry and its playable campaigns.
The owner's graphics layer follows the existing last-matching-target rule and
applies to original campaigns and shared original assets in custom campaigns.
Authored custom walls, palettes, skies and scenery remain authored. Legacy
`overrides` sources must still be converted to canonical graphics mappings first.

For standalone play, choose `--mod-campaign ID` (or `--campaign-id` in
`scripts/play-mod.py`). Without a campaign choice, a mixed source selects its
original-graphics consumer. `ssa_tool export-mod --campaign-id ID --rom ROM`
exports a combined compiled campaign. The browser automatically prepares both
consumers, under the same source owner.

Runtime format v2 adds `content/graphics.bin` to a campaign, with exact
`campaign-replacements-v1` and `original-graphics-v1` capabilities and
`surface-decals-v1` when applicable. The flat entry limit increases from 55 to 56;
existing byte/resource limits remain. Graphics and campaign admission both must
pass before publication. Payload identity includes both; changing replacements
therefore changes the combined campaign's checkpoint identity. Legacy v1 cannot
carry this extension. Plain campaign and graphics packages remain compatible.

Validation: [combined-mod report](combined-mod-validation.json), generated by
`python scripts/test-combined-mod.py`. Native tests reject missing capabilities,
missing/corrupt graphics, validate owned playback and release-bound checkpoints.
The hidden frontend checks one browser owner, direct application, retry,
enable/disable, preservation of authored world data and all three renderers.

## Original soundtrack replacements

The optional root `soundtrack` mapping binds original song targets `music/110`
through `music/133` to registered `ssa.music` definitions, for example:

```json
"soundtrack": {"music/111": "example:music/title"}
```

Definitions retain the existing embedded FT2 XM profile, gain 0..4, and
`repeat`/`finish` playback. A bank has at most 24 tracks, 8 MiB per module and
64 MiB including its table. The complete runtime package retains its 65 MiB cap.
Soundtrack-only sources, soundtrack plus graphics, and combined campaigns all
use the same `.gro` source. Original replacements remain standalone to the
dependency linker; ordinary linked campaign music is supported separately.

Enabled mod layers merge each original song independently, last match winning.
Unmapped songs use the selected original/SoundFont/MIDI fallback. Authored
custom-campaign music takes priority, including intentional silence. Existing
arenas remain isolated. Original requests, global fades, pause, mute, volume,
one-shot intro completion and automatic return to level music remain intact.

Runtime v2 adds exact `original-xm-v1` capability and
`content/original-music.bin`. This can accompany a campaign or the existing
kind `graphics` replacement consumer; that internal kind now permits audio-only
content without declaring `original-graphics-v1`. Replacement packages carrying
music use `{"format":"ssa.original-replacements","version":1}\n` as their
preview profile. Legacy graphics-only profiles remain unchanged. The flat entry
limit is now 57 to allow a full combined package.

The bank is `SSAXMR01`, u32 count 24, u32 zero, followed by 24 16-byte records
(offset, size, gain 16.16, repeat). An absent record is all zero; present modules
are contiguous in ascending song order without padding or trailing bytes.
Native validation decodes every module before publication and polls cancellation
between records. Encoded composites own their bytes; the Windows audio frontend
predecodes replacements outside its worker lock and swaps decoder banks under
the lock. No source file is opened on the audio thread.

Validation: [original-music-validation.json](original-music-validation.json),
from `scripts/test-original-music.py`, covers malformed packages, owned layering,
exact PCM, pause, volume, independent SFX, fades, intro transitions, toggles,
order changes, direct combined packages and custom campaign entry/retry/return.

## Event-driven campaign music

Maps may add `musicEvents`, mapping existing `gameplay.events` IDs to registered
music IDs. An empty string stops music:

```json
"music": {"level": "example:music/explore"},
"musicEvents": {
  "battle-start": "example:music/battle",
  "quiet": "",
  "battle-finished": "example:music/explore"
}
```

Only existing one-shot event conditions are used. No general scripts, extra
gameplay actions, sound zones or actor behaviors are introduced. The highest
event index wins if multiple bound events fire in one active tick. Each binding
fires once; selecting a track starts it from the beginning. Pause freezes event
progress and playback. Completion/death suppress further music changes; retry
and map entry restore the initial music and clear the observed-event mask.

The campaign embeds at most 64 unique tracks and 64 bindings per map, within the
existing 16-map, 8 MiB/module and 64 MiB campaign limits. All event tracks used by
the current map are decoded at entry; firing an event only swaps an owned decoder
under the audio lock. There is no filesystem access or decoding at event time.
Original replacements do not override these authored cues. Linked campaigns
resolve cue track IDs using their ordinary dependency rules.

Exact `event-music-v1` and `xm-music-v1` capabilities accompany `music.bin` with
magic `SSAXM002`. After the magic come four u16 values: map count, track count,
binding count, reserved zero. Each map has u16 initial track index and zero;
65535 selects silence. Then ascending unique map/event bindings contain four
u16 values: map, existing event index, track index (or 65535), zero. Finally,
16-byte track descriptors contain u32 offset, size, gain 16.16 and repeat,
followed by contiguous XM bytes. All tracks must be referenced. Existing
`SSAXM001` readers remain in place for campaigns without event music; no map
scene, geometry, collision or multiplayer protocol change is needed.

Validation: [event-music-validation.json](event-music-validation.json), from
`scripts/test-event-music.py`, checks actual native event ticks, malformed banks,
single firing, simultaneous priority, pause/completion, retry and the threaded
frontend's predecoded playback, stop/resume and decoder release.

## Sound replacements, event sounds and ambient emitters

Root `sounds` maps original targets `sound/000`..`sound/109` to registered
`ssa.sound` definitions. For example, `"sounds":{"sound/007":"example:sound/shot"}`.
These can accompany graphics, XM replacements and campaigns in one `.gro`.
Each enabled layer replaces only its declared targets; the last match wins.
Unmapped requests retain original audio. Original source commands still control
position, looping, retirement and repeated cues. Existing arenas ignore these banks.

Sound definitions use `sample` (a relative WAV path), `gain` 0..4, `spatial`
(`mono` or `none`), boolean `loop`, `priority` 0..255 and `voiceLimit` 1..32.
WAV is RIFF PCM format 1, signed little-endian 16-bit, at 8000, 11025, 16000,
22050, 24000, 32000, 44100 or 48000 Hz. The file has one 16-byte `fmt ` chunk
and one `data` chunk; bounded JUNK/LIST metadata and zero alignment padding are
allowed. Each sample is at most 10 seconds and 2 MiB of PCM. Stereo is allowed
only with `spatial:none`; positional sounds are mono. Original replacements
require mono, `spatial:mono`, `loop:false`; recovered source commands decide loops.

Maps may bind one-shot sounds to existing named events and place fixed emitters:

```json
"soundEvents": {"gate-open": "example:sound/gate"},
"ambientEmitters": [{
  "emitter": "example:emitter/wind",
  "x": 160, "y": 128, "z": 64,
  "afterEvent": "wind-start", "stopEvent": "wind-stop"
}]
```

`ssa.emitter` selects `sound`, integer `radius` 1..32000, boolean `loop` matching
the sound, and `activation` (`level-start` or `event`). Event activation requires
`afterEvent`; level-start forbids it. Optional `stopEvent` wins when both fire
in the same tick and permanently stops that placement until reentry/retry.
Placement coordinates are integer absolute map units in -32000..32000, strictly
inside one admitted cell and between its floor (inclusive) and ceiling (exclusive).
Emitters do not move with sectors or add collision. Gain falls linearly to zero
at the radius. Out-of-range emitters release their player; loops restart when
audible again, while one-shots triggered out of range are consumed silently.
When a loop's sample voice limit is occupied, later placements wait for a slot
instead of restarting a playing emitter. There are at most 16 emitters per map, 64 sound-event bindings per
map, 64 unique custom sounds per campaign, and the existing 16-map limit.
Positional event sounds start at the player's current location; nonpositional
ones play locally. All newly fired sound bindings play once, in event-index order.

Playback uses the existing 32 effect players, per-sample voice limits and existing
local/world priority classes. Samples with higher authored priority resist
displacement within a class; no extra actor/audio pools are added. Pause freezes
playback and dispatch. Completion/death stops emitters; normal screen commands
retain their sound cleanup. Retry/map entry resets bindings and emitter state;
menu return releases the custom bank. The audio thread only reads owned decoded
PCM. Banks are copied before acquiring its lock, then old sample borrows are
stopped and the bank is swapped under the lock before freeing previous storage.

Runtime v2 accepts `content/original-sounds.bin` with exact capability
`original-sounds-v1` in a replacement or campaign package. Like XM-only packs,
sound-only replacement packs use `ssa.original-replacements` preview version 1.
Custom `content/sounds.bin` requires `campaign-sounds-v1`; nonempty emitter tables
also require `ambient-emitters-v1`. Campaign preview versions 9..16 add bit 3 to
the existing version-minus-one flags. Linked `resolution.bin` precedes
`sounds.bin` lexically. Legacy versions 1..8 remain readable. Flat package admission
is bounded at 59 entries; the campaign adapter allows 23. Banks are at most 32 MiB;
the existing 64 MiB consumer and 65 MiB complete package limits remain.

Both banks use `SSASFX01`, u32 count, u32 zero, then ascending unique 32-byte
records: seven u32 values (key, offset, byte count, rate, frames, gain 16.16, flags)
and two u16 values (priority, voice limit). Flags are stereo=1, loop=2 and
nonpositional=4. Payloads are contiguous raw PCM without trailing bytes. Original
keys are 0..109, custom keys 0..63. Native admission checks all flags, counts,
rates, lengths, offsets, policies and reserved values before owned publication.

`sounds.bin` starts with `SSASND01` and four u16 values (map count, cue count,
emitter count, zero). Sorted unique eight-byte cues contain u16 map, event,
sound and zero. Each 24-byte emitter contains u16 map and sound; i16 x/y/z;
u16 radius, start event, stop event, loop, zero; and u32 zero. Event 65535 means
absent. The custom `SSASFX01` bank follows immediately and every sound must be
referenced. Source and native admission both check placement geometry. Linked
profiles resolve sound/emitter references and sample payloads through their
existing dependency rules; original replacement mappings stay outside linking.

This adds no sound zones, scripts, cutscene voiceover or actor/weapon mechanics.
Authoring uses the dedicated audio inspectors below, alongside SLADE's resource
editing and WAV imports. Runtime validation:
[sounds-validation.json](sounds-validation.json), generated by `scripts/test-sounds.py`.

## Automatic map reference retargeting

SLADE map saves now update every registered definition that shares the edited
UDMF source. Actor and encounter `activateSector`, mover and teleport `sector`,
and switch `line` fields accept stable `user_ssa_id` strings. Legacy numeric
references are converted using the **previously saved** map's element order,
then checked against the edited geometry. Numeric activation sentinel 65535
remains unchanged. Direct compilation still accepts legacy numeric references.
For a new, unsaved element, use its stable ID or save its geometry before adding
a numeric binding; numeric migration deliberately uses the old saved table.

The editor uses these rules:

- Copies receive new IDs and no merge aliases. Property paste preserves the
  recipient's identity. External gameplay controls are not duplicated.
- A split retains the original object's ID on the original piece. New wall,
  side, vertex and sector objects receive new IDs. Existing controls stay on
  the original piece; authors can explicitly bind a new piece afterward.
- Sector joins and overlapping-wall merges transfer the removed identities to
  the surviving element as aliases. Existing reference strings remain intact.
- Undo/redo restores identities and aliases with ordinary map property backups,
  so a reference follows its original owner again when a merge is undone.

`user_ssa_aliases` is optional, editor-owned metadata on sectors and linedefs.
It encodes repeated decimal UTF-8 byte length, colon, and identity bytes, such as
`7:sector2`. Lengths are canonical decimal 1..512; identities remain 1..128
characters. At most 64 aliases and 32 KiB are admitted per element. Primary IDs
and aliases are globally unique across the map. The compiler resolves aliases
before generating runtime indices; they add no runtime block or capability.

Deleted targets, ambiguous IDs, and merges collapsing multiple movers, teleport
origins or switches onto one element reject the save. Removing a referenced
shared wall during a sector merge likewise requires an explicit binding edit.
The editor does not guess which control to discard. Geometry and gameplay still
must pass normal preview/campaign compilation and native admission.

Map and companion-definition updates are prepared from a private, bounded
snapshot. Definition paths need not end in `.json`. Open unsaved resource edits
must be saved first; map editing is disabled during validation and captured
entry paths/bytes are rechecked. All validated updates publish into archive memory
by owned-buffer swaps only after every check succeeds. Normal archive Save then
persists them. Failed reference validation changes neither saved map bytes nor
companion definitions. Folders and editable GRO archives use the same path.

Private `SSAREF01` IPC is not a mod format: it carries the source archive's
4096-file/32 MiB-per-file/256 MiB limits plus edited UDMF (8 MiB) and its path.
The consumer bounds counts, record sizes, duplicate names and trailing data.
All registered definitions sharing a source are updated together. Legacy room
preview accepts the identity metadata without executing new gameplay.

Validation is recorded in [map-reference-validation.json](map-reference-validation.json).
Tests cover numeric/stable/alias compiled-byte equivalence, table reordering,
Unicode and alias bounds, conflicting merges, missing references, multiple
registered views, malformed IPC, output preservation, and native folder/GRO
copy/paste, property paste, wall/sector splits, sector joins and undo/redo.
The Windows GRO unpack publication also retries transient sharing errors up to
five attempts (750 ms total delay), rejects a newly occupied destination, and
leaves the destination unchanged on exhaustion. No full campaign playthrough is
claimed; no installed mod, ROM or save was changed.

## Per-asset incremental compilation

Source preparation reuses derived assets under `Cache/Mods/.artifacts-v1`:

- Compiled maps and indexed composite materials, including animation frames.
- Authored indexed PNG decoding, including skies and sprite sheets.
- Original-graphics layout conversion (columns, tiled images, sprites, fonts,
  logos and built-in decal replacement targets).
- Static/directional/animated scenery frame extraction into column-major pixels.
- Cutscene panel conversion into the existing RGB555 presentation representation.
- WAV PCM extraction and structural FT2 XM validation. XM payloads remain the
  authored modules; this does not introduce an audio converter or new format.

Keys bind compiler version, typed source bytes, palette, layout, crop and other
relevant stage inputs. Map keys also include selected compilation mode,
definitions and transitive payload bytes, including UDMF actor references and
families/materials. Dependency sets are conservative: an unused family alias can
still invalidate a map. A geometry or placement edit may rebuild its map while
reusing unchanged imagery. Editing one original replacement reuses other target
conversions; changing panel prose reuses its image conversion. Audio gain and
playback bindings are still checked and assembled from current definitions.

Campaign/bank assembly, source-definition and dependency checks, geometry and
collision admission, and native package validation remain mandatory. Generated
editor resource images are validated directly rather than cached: the 256 palette
proxies must not displace authored work. No user Python, scripts or cache-provided
executable code runs. Warm whole-source hits preserve the existing no-staging,
no-write behavior. New stages run only during source preparation; direct authoring
commands without a cache session retain their normal behavior.

Records bind input key, checksum and exact length; the reader bounds both ZIP
container and expanded payload, rejects duplicate members, and checks decoded
image/audio metadata and fixed output sizes. Corruption rebuilds the affected
artifact. Atomic publication and the cache lock protect reads, writes and
cleanup; returned bytes are independently owned. Legal authoring results larger
than the 8 MiB artifact bound bypass storage. Runtime size limits are unchanged.

Validation: [incremental-asset-validation.json](incremental-asset-validation.json).
It includes cached/uncached byte equivalence, dependency invalidation, damaged
records, original-target edits, sprite placement changes, palette validation,
presentation text edits, and native cached sprite/material-animation checks.
A compatibility follow-up also resolves stable sector IDs/merge aliases in the
extended-map mover surface check, preserving byte equivalence with numeric
references and rejection of movers on lava.

## Dedicated asset editors: material editor, entry 7 partial

**SSA > Material Layers and Animation** opens the selected registered material
in a saved folder or GRO archive. It offers a base-image selector, opaque or
index-zero fence policy, ordered layer rows with offsets, animated-frame rows
with 60 Hz durations, row insertion/removal/reordering, loop/hold-final playback,
pause/reset and **Compile preview**. Existing indexed artwork is painted in
SLADE's graphics editor. Empty draft image fields and missing base-image
references can be repaired through the selector.

Previews use `material_image` and `material_animation`, the same indexed
composition and frame validators used by map compilation. A material bound to
the selected family uses that family's palette; an unassigned material retains
its valid current image palette, with the shared mod palette for empty/unreadable
draft references. Selecting a new image does not remap colors or create an
independent palette. PNG transparency must match the definition. Later layer
rows cover earlier rows; masked zero skips and opaque zero copies, including
erasing a masked fence texel. All images, indices and palettes remain unchanged
in the source files.

The editor retains existing limits: 0..32 layers, offsets -512..512, at least
partial overlap; animation absent or 2..32 frames of 1..3600 ticks; matching
dimensions/transparency and first-frame/base equality after composition. Legal
material dimensions are 32/64/128, plus 256/512 for the wide map profile. Per-map
shared imagery and profile limits remain enforced by compilation; a single
animation preview is capped at 6 MiB. Repeating 2-unit texels and generated mips
remain fixed. Animation still requires a gameplay map, and binary fences still
require portal placement. Original-wall replacement animation is rejected;
declared custom linked overrides with local payloads remain editable/animated.
No scrolling, partial alpha, collision masking or material effects are added.

The private `SSAMED01` exchange is bounded to 64 KiB and binds the complete
logical source digest. Preview never writes the mod. Apply validates the current
inputs again, checks for external source edits, then publishes the definition
and its selected-family `resources/textures` previews together. GRO uses atomic
replacement and folders use the existing recovery journal. Other definitions,
source images, palette, manifest and geometry are preserved; invalid or stale
edits are rejected. Source/native compilation is still required to validate the
material's map uses and campaign capabilities.

[Material editor validation](material-editor-validation.json) covers the actual
SLADE controls, compiler previews, row operations, loop/finish, folder/GRO
save/reopen, resource refresh, stale edits, invalid palettes/transparency/counts,
source preservation and injected-write rollback. Edited campaign packages pass
native animated wall/fence checks, all mips, fixed collision, pause and rendering
with Original, Software and Vulkan. No manual editing session is claimed.

Roadmap entry 7 remains unchecked: material, scenery, audio, family and campaign/
story inspectors are present. Other supported-definition inspectors still require
implementation. The total remains twelve of eighteen
retained entries delivered.

## Dedicated asset editors: audio settings and bindings

**SSA > Audio Settings and Bindings** opens the selected registered music, sound,
emitter or map definition. Select `mod.json` to edit original audio replacements.
The saved folder/GRO workflow provides five inspectors:

- Music: existing XM payload, gain 0..4 and repeat/finish policy.
- Sound: existing PCM WAV payload, gain, mono positional/nonpositional policy,
  looping, priority 0..255 and per-sample voice limit 1..32.
- Emitter: positional mono sound, radius 1..32000, matching loop policy and
  level-start/event activation.
- Map audio: initial level music, existing-event music and one-shot sound bindings,
  and up to 16 fixed emitters with absolute integer X/Y/Z and start/stop events.
- Original replacements: music/110..133 and sound/000..109 target-to-asset rows.

Tabs use editable grids with asset/event/enum selectors and add/remove controls
for binding tables. Property names are fixed. A blank music-event asset explicitly
stops music; deleting the row leaves music unchanged when that event fires. Empty
initial music selects the existing no-authored-track policy. Original sound
replacements require mono nonlooping definitions; recovered source commands still
control their loops. Shared asset edits check affected local map bindings and
original replacements, so changing an emitter's activation or a shared sound's
loop policy cannot silently invalidate its existing uses.

**Validate audio** checks payloads and definitions without writing. **Apply to
mod** repeats validation, checks the logical source digest, then writes only the
selected definition or the manifest's soundtrack/sounds mappings. Unrelated
manifest fields, map gameplay/event definitions, geometry, XM/WAV bytes and other
assets remain unchanged. The private `SSAAED01` table exchange caps at 64 KiB,
1024 UTF-8 bytes per string, 64 event bindings, 16 emitters and the original target
limits. GRO saves use atomic replacement; folders use the recovery journal.
Invalid rows and stale source snapshots do not publish changes.

The existing compiler enforces self-contained FT2 XM, signed 16-bit PCM WAV,
mono/stereo spatial rules, one-shot event sounds, event activation and strict
emitter cell/height containment. Per-module, sample and original-bank limits
remain unchanged. Compile affected campaigns afterward to check campaign-wide
resource limits, geometry and native admission. No events, sound zones, voiceover,
subtitles or gameplay actions are created. These are settings/binding inspectors;
XM notes and WAV content remain editable in OpenMPT and Audacity. There is no
new audio audition control.

[Audio editor validation](audio-editor-validation.json) records real SLADE grid
changes across all five inspectors, invalid-input checks, folder/GRO save/reopen
and stale rejection. Resulting combined music/event/SFX/emitter campaigns and
original replacements pass native admission and cancellation at every admission
checkpoint. Python tests cover source preservation, limits, malformed exchange,
stop-vs-unbound semantics, draft repair and publication failures. The snapshot
reader now requests each measured file size plus one byte instead of allocating
the 32 MiB cap for every small resource; growth/truncation during reading is
rejected. Source hashing, limits, rechecks, linked resolution and native admission
remain mandatory. Snapshot/source-cache/link regressions cover that change.
All 43 focused Python tests pass, as do the SLADE build/integration and native
campaign admission checks. Both packaged backends match all 37 source files.
No manual editing session or listening test is claimed. Entry 7 remains partial and the
delivered total remains twelve of eighteen; the showcase is still outstanding.

## Dedicated asset editors: texture-family bindings

**SSA > Texture Family Bindings** opens a selected registered `ssa.family` in a
saved folder or GRO. Separate grids edit named material bindings and the short
aliases used on map walls. Both provide material selectors and add/remove rows.
The fixed palette and active/inactive editor-family status are displayed.
**Preview selected** compiles the chosen binding's base frame, including indexed
layers and binary transparency. Animation timing remains in the material editor.

Aliases use 1..8 ASCII letters, digits or underscores and are unique ignoring
case; Windows reserved resource filenames are rejected. Named material labels
are unique as written. References resolve to local
registered material definitions, including local assets in declared linked
packages. External package bindings require the existing linked build workflow.
Every referenced material must match the family's resolved palette, binary/opaque
policy, repeating 2-unit texels, supported dimensions and generated-mip policy.
Animations use existing frame validation and the 6 MiB limit; original-wall
replacements remain static. No palette selector, remapping or mixed texture set
support is added. Existing map palettes must match the family palette.

Validation checks registered maps using the family, including their UDMF wall
aliases and switch `onTexture` aliases. A used alias cannot be removed or renamed
away. Used material dimensions must fit each referencing map profile. Empty map
drafts without source geometry have no wall references to check. This is a
binding/material check: compile maps and campaigns to check portal placement,
switch-state compatibility, geometry, aggregate budgets and native admission.

**Validate family** and previews are read-only. **Apply to mod** checks the full
logical source digest again, then publishes the family JSON and active-family
texture previews atomically for GRO or through the folder recovery journal.
Inactive-family edits leave the active resources unchanged. Removed alias
previews are deleted only when their decoded indexed image matches the old
binding's compiled image. Independently edited previews, new-alias filename
collisions and filename-case conflicts reject the edit. Unrelated resources,
source artwork, palettes, material definitions, maps and manifests are preserved.
Stale previews must be reconciled through the existing resource workflow first.

The private `SSAFED01` exchange caps at 1 MiB, 4096 rows per grid and 1024 UTF-8
bytes per string. Decoded family imagery is bounded to 64 MiB; source entry/byte
limits still apply. These are editor working bounds, not larger runtime limits.
The family editor does not change the selected editor family or maps' family
assignments; use the existing family-selection and map-definition workflow.

[Family editor validation](family-editor-validation.json) records backend edge
cases, real SLADE grid/preview/save/reopen controls, active-resource refresh and
removal, source preservation, native map movement/rendering and campaign
admission. All 27 distinct focused Python tests pass (28 runs including the final
alias check). SLADE/native builds pass and both packaged backends match all 38
source files. Native map checks cover Original and Software; no new Vulkan or
manual playthrough test is claimed. Dedicated editors remain partial: other supported-definition inspectors
are still outstanding. The roadmap remains
12 of 18 delivered, and the replacement showcase is not finished.

## Dedicated asset editors: campaigns and story panels

**SSA > Campaign and Story Panels** opens a registered campaign or cutscene
in a saved folder/GRO. Campaign controls edit the title, inventory carry policy,
ordered maps and intro/chapter-end/ending bindings. The first map becomes the
entry map. Add/remove/up/down controls change the route; existing exit names and
source exit sectors stay fixed. Apply rewrites only the selected campaign and
exit targets of included maps that need a new successor. Removed maps remain in
the mod. If another campaign shares a changed map and expects a different
successor, validation rejects the edit rather than changing that campaign.

Campaigns retain 1..16 unique maps, a single existing named exit per map and one
matching authored exit sector. Map geometry, starts, gameplay, placements and
artwork are untouched. Story events remain one intro, one final ending and at
most one chapter-end after each nonfinal map. Reordering maps keeps chapter-end
references attached to their named maps; invalid/final/removed references must
be corrected by the author. No branching, variables, unlocks or campaign-level
loadout adapter is introduced. Existing map-level gameplay/loadouts are preserved.

Story controls edit 1..4 ordered panels with image selection, multiline text and
base hold milliseconds, plus the existing unused-ROM song choices. Panel image
previews use the presentation compiler's validation and the same indexed pixels;
they do not simulate the native font, scrolling or story layout. Images remain
opaque 128x128 indexed PNGs. The current cutscene palette is fixed; an empty draft
palette is filled from the mod's shared palette. No recoloring, image rewriting,
independent RGB mode or palette selector is added.

The original controller still supplies scrolling, image movement, fades and skip
behavior. Holds remain 1000..600000 ms, text 1..2047 printable ASCII characters
with at most 48 newlines and no `*` markup. Campaign titles permit 127 characters,
or 63 single-line characters when used by stories. Existing normal-entry replay,
skippability and non-overlay policy remain fixed. Story music is blank or one of
`base:music/unused-72`, `unused-79`, `unused-80`; level/event XM is still managed by
the audio editor. Voiceover, subtitles and scripted cameras remain excluded.
Shared cutscene edits validate the presentation bindings of their local campaign
consumers, including the aggregate 32-panel limit.

Validate and image previews are read-only. The bounded private `SSACED01`
exchange (64 KiB, 2047 UTF-8 bytes/string and existing row limits) binds the full
source digest. Apply checks it again and publishes all changed definitions with
atomic GRO replacement or the existing recoverable folder transaction. Unchanged
JSON stays byte-identical. External changes reject the stale request; failed
folder publication rolls back campaign and map updates together. Local assets in
declared linked packages can be inspected, but dependencies still require the
existing linked build before runtime admission.

Compile the campaign afterward to check topology, start/exit clearance, native
wrapped-text capacity, all resource budgets and ownership. Custom `map.netricsa`
remains an unsupported draft, as documented by the earlier story correction;
this editor does not add NETRICSA level-data or dossier support. Original NETRICSA
is unchanged. Do not label the older generic NETRICSA templates runtime-ready.

[Story editor validation](story-editor-validation.json) records source edge cases,
real SLADE controls, folder/GRO save/reopen, exit retargeting and rollback. Native
checks exercise reordered-map progression, inventory reset, checkpoints, story
text/images/timing, scrolling, pause, skip and cancellation at every admission
checkpoint. All 17 focused Python tests pass. The unchanged original story screen
passes 87,851 assertions across 27 scenarios. SLADE/native builds pass; both
packaged backends match all 39 source files. This is synthetic automated evidence,
not a manual playthrough. Dedicated editors and the replacement showcase remain unfinished; the roadmap
still records 12 of 18 retained entries delivered.

## Dedicated asset editors: skies and map-entry settings

**SSA > Sky and Map Entry Settings** edits registered local `ssa.sky` and
`ssa.map` definitions in saved folders/GRO. Sky controls select existing artwork;
map controls select a sky, explicit level-title override, the existing
`gameplay.loadout`, one texture family and an explicit `bsp`/`convex-cells`
spatial profile. They do not edit the geometry, palette, encounters,
events, exit policy, original actor mechanics or unrelated definitions.

Skies retain stationary 360-degree, zero-offset panoramas: opaque 640x120 indexed
PNGs. Every local map referencing an edited sky must match its palette exactly.
Unreferenced skies use the shared project palette for validation. A blank image
draft can be repaired by selecting valid artwork. Preview compiles the selected
sky into an indexed PNG without changing indices or source files. Blank map skies
retain original fallback behavior and have no authored preview. No scrolling,
palette remapping, mixed sets or new rendering formats are introduced.

Map entry controls expose the current bounded ASCII title and starting health,
armor, original weapon ownership, selected weapon and ammunition. Slot 1 is
always owned; slots 1/2 use unlimited ammunition. Slots 3..10 retain their exact
100/300/300/25/10/3/10/10 capacities, and the selected weapon must be owned and
usable. Validation calls the existing gameplay compiler on the title/loadout/sky
subset; it does not duplicate or alter those runtime rules. Turning an override
off removes it; unchanged sparse loadouts retain their source representation.
Campaign carry/reset and map-entry checkpoints retain their existing behavior.
Custom NETRICSA and standalone `ssa.loadout` definitions remain unsupported drafts.

Family/profile changes require a resolved local project and complete selected-map
compilation. The selected family's fixed palette must match the map's palette
exactly, including every color index. There is no palette selector or remapping.
The compiler checks wall and switch aliases, texture sizes and binary masks,
geometry limits, scenery compatibility and existing gameplay. Convex cells require
an existing admitted gameplay definition; conversion never inserts one implicitly.
An invalid downgrade is rejected without rewriting geometry. Unchanged bindings
retain the inspector's existing draft/linked-metadata workflow and sparse defaults.
Source path and palette appear as read-only rows, also enforced by the backend.

The family/profile continuation is recorded in
[map-binding-editor-validation.json](map-binding-editor-validation.json): ten
binding tests plus eleven entry-editor and five campaign regressions pass.
Coverage includes fixed palette equality, alias/type/mask/dimension errors,
explicit BSP/convex roundtrip, wide-coordinate and directional-scenery downgrade
rejection, sparse defaults/loadouts, linked metadata, old private requests,
stale edits and failed publication. The wide-map fixture initially passed parser
metadata to a geometry-only test serializer; its corrected focused rerun passes.
Real folder/GRO dialogs save/reopen and enforce the read-only fields. Native
packages contain the selected family's exact 4096 wall indices and the convex
profile, retain sky/loadout checks, draw, restore checkpoints and advance maps.
Both builds pass; all 45 backend files match both distributions. No runtime
format change, manual playthrough or completion of entry 7 is claimed.

The global editor texture preview is independently selected through **Choose Map
Texture Resources**. Changing a map binding does not replace the active family's
resources, artwork or manifest. The dialog and validation output explain this
separation. Use the matching preview family when editing that map's geometry.

Private `SSAEED02` requests carry the full logical source digest, selected path,
kind and bounded tables. Requests cap at 64 KiB with 1024-byte UTF-8 strings,
eleven settings rows and ten fixed weapon rows. Old private `SSAEED01` requests
are rejected; reopen the inspector after updating. LF is permitted for existing
multiline titles; runtime ASCII/63-character bounds remain authoritative. Validate
and Preview are read-only. Apply rechecks source bytes and publishes only changed
selected JSON using the existing folder journal or atomic GRO replacement. Local
linked-package metadata is preserved; final linked/campaign compilation remains
required for geometry, aggregate resources and native admission.

The original entry-only validation is recorded in
[entry-editor-validation.json](entry-editor-validation.json).
Eleven inspector tests and five existing campaign compiler tests cover folder/GRO,
indexed preview agreement, source preservation, sparse/no-op/removal behavior,
all finite ammunition limits, title/ownership constraints, shared sky palettes,
image shape/opacity, unsupported features, malformed exchange, stale checks,
failed publication and local linked-package edits. The real native dialogs and
runtime checks are driven by `scripts/test-entry-editor.py`.

Real folder/GRO dialogs, invalid-input rejection, preview, save/reopen and stale
request rejection pass. Native checks admit the resulting packages, verify all
76,800 sky indices and actual starting inventory/title, draw the level, restore
the map-entry checkpoint and cross to the next map with inventory reset and
original sky fallback. SLADE builds successfully and all 40 bundled backend
files match in both distributions. The new native check builds successfully;
the optional full frontend relink at that time was blocked by a pre-existing running game
process, which was left running. Its backend was copied and verified separately.
No manual editor session, all-renderer sky comparison or full playthrough is claimed.

Entry 7 remains partial, with other supported-definition inspectors outstanding;
the delivered total remains twelve of eighteen. No installed mods, ROM or saves
are changed, and Asterion remains installed.

## Dedicated asset editors: scenery and original actors

**SSA > Scenery and Original Actors** provides three inspectors for registered
local `ssa.object`, `ssa.enemy` and `ssa.pickup` definitions in saved folders/GRO.
Objects select an existing sprite/idle animation and no collision or a cylinder.
The first-frame preview preserves the indexed pixels and binary mask. Enemies
select original slots 5..16 and health 0..30000 (zero retains original health).
Pickups select only the existing supported original slots with recovered amounts
and effects. Original actor artwork, body rules, behavior and schedules remain
unchanged. Unsupported nonempty draft mechanics are rejected, never erased.

The inspector reuses static/decorative scenery compilation and original actor
placement/gameplay compilation for definition checks. It also compiles every
affected local authored map before publication, enforcing start clearance,
cylinder bounds/overlaps, vertical clearance, matching palettes, original enemy
height, ankh requirements, shared uses and static/convex profile restrictions.
It does not move placements or migrate BSP maps to the animated convex profile.
Unplaced scenery uses wide maxima (radius128/height1024 and 512px imagery);
ordinary referencing maps retain radius32/height256 and 128px imagery.

Affected maps using replacement overrides explicitly require a resolved local
project before these inspector edits. Otherwise local linked metadata is retained
and unresolved dependencies fail validation. Final campaign/link compilation
remains required for aggregate resources and native admission. No source graph
is silently rewritten, and no mixed palettes or gameplay scripting is introduced.

Private `SSAOED01` requests cap at 64 KiB, 1024-byte strings and five fixed property
rows, with full logical source digests. Validate/Preview are read-only; Apply
rechecks source bytes and atomically publishes only selected JSON through the
existing GRO replacement or recoverable folder journal. Sprite/timeline sources,
map geometry, placements and unrelated definitions remain untouched.

The eleven tests in `test_actor_editor.py` cover folder/GRO roundtrips, indexed
preview agreement, no-op/removal, shared map collisions/palettes, BSP-animation
rejection, original actor height/slot/health bounds, ankh exits, excluded mechanics,
wide orphan bounds, linked override boundaries, malformed exchange, stale sources
and publication failure. Native integration is recorded in
[actor-editor-validation.json](actor-editor-validation.json), driven by
`scripts/test-actor-editor.py`. Real controls, preview and folder/GRO save/reopen
pass. Native comparisons of original and edited output verify cylinder movement
blocking, unchanged projectile pass-through, exact sprite pixels, recovered enemy
body dimensions and selected health, pickup binding, Original/Software drawing
and world ownership. Compiled geometry bytes are identical. SLADE and the native
check build successfully; all 41 backend files match both packaged distributions.
The existing game remains running; no full frontend relink is needed for these
inspector changes. No manual session, Vulkan comparison or full playthrough is
claimed. Entry 7 remains partial and the delivered total
remains twelve of eighteen; remaining inspectors and the later showcase are
unfinished. Installed mods, ROM, saves and Asterion are preserved.

## Dedicated asset editors: map movers, switches and teleports

**SSA > Map Movers, Switches and Teleports** edits the selected map's existing
`gameplay.movers`, `switches` and `teleports` arrays in saved folders/GRO. Three
grids offer stable sector/wall identity choices, door/lift settings, on-texture
selection, mover targets and teleport destinations/headings. `id:` explicitly
selects a source identity or merge alias; `index:` retains legacy numeric inputs.
The distinction avoids confusing numeric-looking IDs with array positions.

Mover row numbers are immutable. New rows append; removal is tail-only, so other
rows never change indices. Existing event and switch targets remain intact, and
referenced removals fail compilation. Switch renames/removals must retain valid
named event/encounter consumers. Geometry, marker placements and all other map
settings remain unchanged. Untouched rows preserve optional-key omission and
JSON representation; blank optional mover fields use existing compiler defaults.

Each Validate/Apply invokes the current map compiler. It enforces BSP/convex/wide
mover limits 8/16/25, switch limits 8/16, 16 teleports, original door/lift heights,
speed/wait/radius limits, switch states/placement/actions, stable identities,
encounter/event dependencies and teleport containment/dry headroom. Legacy/v2
control blocks and numeric runtime tables are unchanged. No new mover behavior,
event vocabulary, scripting or native controller changes are introduced.

Private `SSACTL01` requests bind the full logical source digest and cap at 64 KiB,
1024-byte strings and 25 eight-column mover rows, 16 four-column switch rows and
16 four-column teleport rows. Validate is read-only. Apply rechecks source bytes
and updates only selected map JSON through the existing folder journal or atomic
GRO replacement. Maps with replacement overrides explicitly require a resolved
local project first. Full campaign/link compilation and native admission remain
authoritative for aggregate resources.

Source validation covers folder/GRO publication, unchanged geometry, sparse
no-ops, numeric/stable/merged-reference equivalence, mover bounds, tail/removal
rules, switch and named dependency checks, teleport constraints, malformed IPC,
unsupported fields, linked overrides, stale snapshots and failed publication.
Native integration is recorded in
[control-editor-validation.json](control-editor-validation.json), driven by
`scripts/test-control-editor.py`. Sixteen distinct Python tests pass, including
the existing extended-mover and switch suites. Real folder/GRO grids, validation,
save/reopen and stale rejection pass. Native tests exercise edited doors and
lifts through E-switch activation to their endpoints, preserving the lift's
initial wait, then verify teleport position/heading/cooldown and Original/Software
drawing. Both source geometry and compiled WOD bytes remain identical for these
edits. SLADE and the native check build; all 42 backend files match both packaged
distributions. No manual editor session, Vulkan comparison or full playthrough
is claimed. Dedicated editors remain partial; event/encounter authoring is covered
by the following continuation and other supported-definition workflows remain.
The delivered total remains twelve of eighteen; no installed mods, ROM, saves
or Asterion are changed.

## Dedicated asset editors: events and encounter conditions

**SSA > Events and Encounter Conditions** edits the selected registered map's
existing one-shot events and original actor activation conditions in saved
folders/GRO. Event grids expose IDs, rectangular bounds, all-switch/all-event/
any-event dependencies, delays and existing mover targets. Dependency cells use
JSON lists to preserve commas and quotes within IDs. Events append/remove only
at the tail; row order stays fixed, including its existing music-cue priority.

Encounter grids expose named groups and the activation conditions of legacy JSON
actors: stable/numeric sector references, defeat counts, delays, switches and
events. A separate read-only grid shows UDMF assignments. Authors still assign
`user_ssa_group` in the map editor. Actor order, positions, type, angle and health
are preserved; this inspector does not add actors or alter their mechanics.
Blank optional cells omit conditions; `index:65535` retains the sector sentinel.
Existing bounds apply: 64 events, 64 total compiled gameplay actors, 0..64 defeat
counts and 0..36000 active-tick delays. The inspector admits at most 64 groups
and 1..64 printable-character names. Unused groups are checked as well.

Validate compiles the complete selected map and separately checks its music,
sound and ambient-emitter consumers. Renames/removals cannot orphan these
bindings or map group assignments. Existing event graph reachability, region
profile bounds, mover targets and actor conditions remain authoritative. The
native integration test exposed a pre-existing pause bug: custom updates run in
the POLL stage, which executes even while paused. `custom_tick` now explicitly
checks the pause bit before advancing delays, events, movers or encounters.
Schema, package and protocol formats stay unchanged; no new event vocabulary,
scripting, sound zones or enemy behaviors are introduced.

Private `SSAEVED2` requests cap at 2 MiB, 32768-byte strings, a fixed two-column boss row and four tables of
at most 64 rows each (11 event, 6 group, 9 actor and 3 assignment columns). The
larger string bound accommodates JSON dependency lists containing escaped IDs.
Requests bind the full logical source digest. Validate is read-only; Apply
rechecks source bytes and publishes only selected map JSON through the existing
folder journal or atomic GRO replacement. Unchanged sparse/default rows retain
their representation. Maps with replacement overrides require a resolved local
project first. Full campaign/link compilation and native admission still check
aggregate resources.

Validation is recorded in
[encounter-editor-validation.json](encounter-editor-validation.json), with source
tests in `test_encounter_editor.py` and real editor/native integration in
`scripts/test-encounter-editor.py`. Coverage includes read-only data, dependency
cycles and missing targets, region bounds, sparse no-ops, stable sector identities,
unused groups, audio-consumer protection, bounded malformed IPC, stale snapshots
and failed folder/GRO publication. All 17 Python tests pass (10 inspector tests
and 7 existing switch/event-music tests). Real folder/GRO editor saves feed native
checks for region entry, dependency and actor delays, pause freezing, one-shot
reentry and Original/Software drawing. Native door/lift/teleport checks and event
XM admission/playback regressions pass; the threaded graphics/audio frontend
passes 3389 checks. SLADE, the game and native check executables build, and all
43 backend files match both packaged copies. No full manual playthrough is
claimed. Entry 7 remains partial and the delivered total remains twelve of
eighteen. Installed packs, ROM, saves and Asterion are preserved.

## Dedicated asset editors: original graphics bindings

**SSA > Original Graphics Bindings** edits the existing root `graphics` mapping
in saved folders/GRO. Its target/image grid supports adding, assigning and
removing mappings and previews original/replacement artwork side by side. The
read-only original ROM must match the existing pinned 8 MiB hash. Import Original
Assets remains the way to obtain editing references; painting stays in SLADE's
indexed image editor.

The inspector shares `base_graphics.replacement` with the existing compiler.
Every binding must satisfy the original target palette, dimensions, binary mask,
sprite piece coverage/shared tiles, fixed font cell/ink limits or semantic decal
inks. Wall/actor mip images remain independent original targets. It does not
introduce mixed texture families, independent material palettes, configurable
surface effects, custom sprite layouts, fonts or glyph metrics. Existing legacy
decal normalization and canonical/floor/ceiling alias priorities stay unchanged;
the selected alias preview reports when a higher-priority spelling shadows it.

Deleting a binding retains its PNG and permits lower mod layers/ROM fallback;
deleting the last binding removes `graphics` from the manifest. An unchanged
reference is valid to edit, but standalone graphics compilation still rejects
an export with no effective changed targets. Validation checks all bindings,
including shadowed aliases, and leaves unrelated draft definitions alone. Full
mod/campaign/link compilation and native admission remain required. Legacy
texture overrides need conversion and unresolved linked dependencies need a
resolved local project before editing these bindings.

Private `SSAGED01` requests bind the full logical source digest and cap at 8 MiB,
4096 two-column rows and 1024-byte strings. Dropdown catalogs are shared by
columns rather than duplicated for every row. Validate/Preview are read-only;
snapshot/preview paths cannot overwrite the source mod or ROM. Apply
rechecks source bytes and atomically publishes only `mod.json` through the
existing folder journal/GRO replacement. Artwork, palette resources, definitions,
geometry, gameplay, original audio mappings and other manifest fields remain
unchanged. Runtime formats and native consumers are unchanged.

Validation is recorded in
[graphics-editor-validation.json](graphics-editor-validation.json); tests live
in `test_graphics_editor.py` and `scripts/test-graphics-editor.py`. Ten inspector
tests cover source preservation, palette/dimension/mask/layout rejection, legacy
decal priority/normalization, empty/unchanged bindings, ROM/output protection,
bounded IPC, stale snapshots and failed publication. Fourteen existing unified
graphics/import tests also pass, including byte-identical legacy conversion,
explicit mips, campaign preservation, source collisions and rollback: 24 distinct
Python tests in total. Real folder/GRO grids also
exercise the 4096-row bound, before/after previews, invalid bindings and reopen.
Preview RGB matches source indices exactly; both saved forms compile identically.
Each passes 553,059 existing native graphics checks, covering original world
textures, actors/aliases, sprites, skies, menu/font/NETRICSA/story art, decals and
Original/Software rendering. SLADE builds and all 44 backend files match both
packaged distributions. No manual editor session or full playthrough is claimed.
Entry 7 remains partial and the delivered total stays twelve of eighteen.
Installed packs, ROM, saves and Asterion are preserved.

## Dedicated asset editors: map exit binding

**SSA > Map Exit Binding** edits one selected map's named exit, stable sector
reference, destination and existing `sector`/`ankh` completion mode in saved
folders/GRO. It creates/renames/moves the sector marker and destination together,
so campaign authoring no longer requires coordinating those two files manually.
The existing single-exit rule remains: a 1..64-character lowercase ASCII name,
one non-start sector and another local map or `end`. Stable merge aliases resolve
to their current owner; reopening displays the owner's canonical source ID.

Every registered campaign containing the map must agree with its next-map/final
destination. Conflicting routes and disabling an in-use exit are rejected; route
reordering remains in Campaign and Story Panels. Source-marker changes reject
geometry sources shared by another map definition, while target-only edits leave
the source intact. Maps outside campaigns may disable the binding. The original
Ankh rule still requires exactly one original Ankh pickup and retains the named
sector for campaign admission. No branching, new objectives, scripting or new
pickup behaviors are introduced.

Private `SSAXED01` requests cap at 64 KiB, five two-column property rows and
1024-byte strings. Validate compiles the complete selected map and checks current
campaign route consumers read-only. Apply binds/rechecks the full logical source
digest and publishes the definition plus source through the existing folder
journal or atomic GRO replacement. Only exit-marker value tokens are replaced;
new markers are inserted and disabled markers retain an empty string. Parsing
before/after also verifies every non-marker property is identical. Comments,
whitespace, line endings, geometry, placements, identities/aliases and unrelated
metadata remain intact. Existing source-map ZIP envelopes retain their map name.
No-op edits preserve bytes, including sparse default completion-mode omission.

Full campaign compilation still checks other maps, aggregate resources and native
admission. Linked dependencies/overrides require a resolved local project first.
Runtime and package formats remain unchanged. Tests and native integration are
recorded in [exit-editor-validation.json](exit-editor-validation.json), with
`test_exit_editor.py`, `tests/test_exit_editor.c` and `scripts/test-exit-editor.py`.
Sixteen distinct Python tests pass (11 inspector tests and 5 existing campaign
compiler tests), including route conflicts, aliases, shared sources, legacy ZIPs,
comment/CRLF preservation, sparse no-ops, bounded IPC and rollback after the
definition was written but the source write failed. Native tests exercise edited
sector exits and movement into the original Ankh pickup, entry/death guards,
next-map handoff, score carry, final completion and Original/Software drawing.
The editor and native helper build; all 45 backend files match both packages.
No full manual playthrough is claimed.
Entry 7 remains partial; the delivered total stays twelve of eighteen. Installed
packs, ROM, saves and Asterion are preserved.

## Scenery timeline and pivot editor

SLADE's **SSA > Scenery Timeline and Pivots** opens the selected registered
`ssa.object` definition in a saved folder or GRO archive. Its sprite must belong
to passive scenery. The editor provides named frame/crop/pivot rows, adding or
removing a pose across all direction banks, conversion between 1 and 8 full
directions, timeline step insertion/removal/reordering, 60 Hz durations, loop or
hold-final playback, direction preview, pause/reset and click-to-place pivots.
Artwork remains editable in SLADE's existing indexed image editor.

The runtime still requires a common bottom-centred canvas at two world units per
pixel. Apply pads/repackages frame crops into a masked indexed atlas; it does not
add runtime pivot fields. Horizontal origins must fit a symmetric canvas, and
visible pixels below a pivot are rejected. Transparent rows below a pivot may be
removed. Every retained texel preserves its palette index and its position
relative to the authored pivot. The common canvas is at least 8 pixels, even in
width, and at most 512x512; the generated atlas is at most 4096x4096/6 MiB.
Ordinary maps still limit canvases to 128x128; larger canvases require the existing
wide profile. Padding may require additional map headroom. Collision and map
placements remain unchanged and are checked by normal map compilation.

There are 1..32 temporal frames per direction and 1..64 timeline steps, each
lasting 1..3600 ticks. Names are unique printable UTF-8, at most 128 bytes.
Timeline entries reference first-direction poses; other banks use matching order.
Pivot/crop-only changes to a single static frame retain the original static/BSP
profile. Animation and directional scenery continue to require a convex gameplay
map. The editor does not migrate map geometry or introduce original actor
schedules, replacement layouts, events or scrapped object behavior.

The original atlas remains available. Generated `images/scenery/<sprite>.png`
canvases carry `editor.sceneryCanvas` ownership and `editor.scenerySourceImage`
provenance. Existing unrelated/case-conflicting paths are rejected. A newly
animated shared scenery sprite updates its passive object bindings together;
sprites or animations shared with gameplay actors, different sprites or different
animations are rejected with instructions to separate the assets first.

The editor exchanges a private bounded `SSASPR01` state (64 KiB maximum), not a
new mod format. It binds the logical source digest, selected object path, frame
records and timeline. Save rechecks source bytes before publication. GRO writes
remain atomic; folders use the existing recoverable transaction journal. Opening
or cancelling does not change the source. Save existing map/text/image edits
before opening this editor. Runtime admission and native limits remain authoritative.

Validation: [sprite editor report](sprite-editor-validation.json),
`test_sprite_editor.py`, existing static-object regressions and
`scripts/test-sprite-editor.py`. Tests exercise the actual wxWidgets controls,
1/8 bank conversion, step reorder, pivot click/preview, paused preview timing,
folder/GRO save/reopen, stale/colliding/invalid inputs and rollback after an
injected write failure. The resulting padded sprites pass native direction,
loop/finish, tick/pause, Original/Software drawing and shared-bank ownership
checks. Existing malformed decoration regressions also pass. No manual editing
session or new Vulkan-specific visual check is claimed.

## Automatic cache cleanup

Automatic cleanup retains the owned artifact policy: 512 MiB,
1024 entries, and 30 days since last use. Only exact named hash artifacts are
eligible; the current artifact, unrelated files, source mods, installed packs and
saves are preserved. Links/reparse points are rejected. Directory enumeration
uses cached filesystem metadata to avoid repeated probes of every artifact after
every decoded image; ownership and deletion-bound checks remain intact.

New reader-aware preparations use `.prepared-v2/<mod-id>/<source-key>` under the
cache root. Its exact ownership marker and generation markers identify disposable
output. The native browser and direct source launcher pass their process ID;
Play Mod uses the wrapper process that waits for game exit. The compiler records
both that reader and itself before accessing a generation. Each lease binds PID
and process creation identity (Windows creation FILETIME; Linux boot ID/start
ticks), so PID reuse cannot prolong an expired lease. Leases persist across menu
returns, retries, level advances and catalogue reloads until the process exits.
No native receipt, runtime package, progress identity or gameplay format changes.

After preparation, eligible generations are retired oldest-first to meet 2 GiB,
128 generations and 30 days since last use, with a 60-second fresh-generation
grace. Live or unverifiable processes, foreign-platform leases, the current
generation and unrecognized contents are retained even above these targets.
Verified-dead lease records are also removed during registration, avoiding
exhaustion of the 128-reader table over repeated launches. There is no background
watcher: retirement occurs on subsequent managed preparation.

A root OS lock serializes registration and retirement; the existing per-key lock
still serializes compilation. Retirement requires a bounded no-follow inventory
of exact regular filenames, validated ownership/lease metadata, no links/reparse
points and an unchanged second inventory. It unlinks only those files, with the
owner marker last, then removes the empty generation directory. Interrupted
deletions are recoverable. The scan stops without deletion above 4096 directory
entries. Unknown data, legacy cache directories, sources, installed packs and
saves are never recursively deleted or adopted.

Callers without `lease_pid` retain the old unmanaged layout and warm no-write
behavior. They cannot safely participate in automatic retirement. Managed paths
are private lifetime-bound handles, not reusable distribution paths: launch the
source `.gro` through the game or Play Mod instead of retaining a `content.bin`
path beyond its reader lease. Warm managed loads update lease/use metadata only;
unchanged compiled bytes still pass hash and native validation.

Validation: [prepared-cache report](prepared-cache-validation.json), Python cache,
source/browser/Play Mod and artifact regressions, and the real hidden Windows
browser including standalone source launch. Native reader birth records are
checked after compiler exit, and both generated packages are retired after the
native process exits. Actual Windows junction targets remain intact; ordinary
symlink creation is unavailable on the test host and that case is skipped.

## Dedicated asset editors: package metadata and creation menu

**SSA > Package Settings** edits the saved folder/GRO's root title and release.
The package ID is read-only in both the native grid and backend. Title admission
is the existing 1..127 printable ASCII limit; releases are exact three-component
versions with values 0..999999 and no leading zeros. The editor and runtime export
call the same metadata validator. No asset IDs, campaign titles, dependencies,
capabilities, original replacement bindings or payloads are rewritten. Local
invalid title/release drafts within the private text bounds can be repaired.
Valid linked manifests are preserved without resolving their external packages.

Private `SSAPED01` carries the full logical source digest and three fixed
two-column rows, capped at 64 KiB with 1024-byte UTF-8 strings. Validate performs
no writes. Apply rechecks the source and changes only `mod.json`, using the
existing recoverable folder journal or atomic GRO replacement. Semantic no-ops
retain exact original bytes. Content compilation remains a separate requirement.
The dialog explains the existing exported identity behavior: metadata changes
produce a different runtime identity and do not migrate previous checkpoints.
Installed packages, ROM and saves are never modified by this inspector.

**New Definition** now uses a separate `supported-catalog`: animation, campaign,
cutscene, emitter, enemy, family, material, music, object, pickup, sky, sound and
sprite. These are templates that need admitted settings and references before
compilation. Map creation and shared palette editing retain their existing
dedicated actions. All historical templates, schemas, `catalog`/`add` commands
and existing draft text editing remain intact. The menu no longer offers
unsupported/scrapped systems as current authoring features. **Choose Map Texture
Resources** is the actual menu label, matching the map-entry instructions.

At the end of the declaration continuation, the last dedicated-editor gap was:

- Integrated creation-to-export verification covering these workflows together.

The integrated completion continuation below closes this gap. It does not revive
unsupported gameplay, NETRICSA, replacement layouts or other scrapped systems.

Validation: [package-editor-validation.json](package-editor-validation.json),
`test_package_editor.py`, existing runtime-package regressions and
`scripts/test-package-editor.py`. The integration checks actual folder/GRO
dialogs, menu labels, read-only ID, invalid metadata, save/reopen and stale
rejection; compares every compiled campaign byte; and checks native metadata,
identity/checkpoint behavior, drawing and exit movement. No manual editing
session or full campaign playthrough is claimed.

Eight inspector tests and six runtime-package regressions pass, together with
both native folder/GRO runs and both builds. All 46 backend files match both
distributions. Two test-only issues were corrected: an audio-mapping fixture
omitted its music registry entry, and the first native checker attempted to
restore into an active session. The final checker verifies that rejection and
restores into a freshly loaded matching package instead. Product checkpoint
semantics and runtime formats are unchanged.

## Dedicated asset editors: scenery atlas source

**SSA > Scenery Atlas Source** edits the image binding of a registered local
`ssa.sprite`, including an empty new sprite draft. It preserves all frame names,
rectangles, pivots, directions, idle schedules, object collision and placements.
World size is derived from the existing first-frame dimensions at two world units
per texel. This repairs the new sprite template's initial world size without
changing its default frame. Invalid frame layouts must be repaired in the timeline
workflow; they are not normalized implicitly by selecting different artwork.

The selected image must be masked indexed PNG, within 4096x4096 and 6 MiB decoded
pixels. Referencing maps determine the fixed palette and must agree exactly.
Unplaced sprites retain the valid current image palette, or use the shared palette
for empty/invalid drafts. No palette remapping, RGB art or partial alpha is added.
Every passive-object and event-free idle-animation consumer is validated through
the existing sprite compilers, including unplaced consumers. Every referencing
local map is fully compiled for its own geometry, clearance, sizes and profile.
Synthetic unplaced probes use wide maxima; later placement still needs admission.
Gameplay actors sharing the sprite or an associated animation are rejected.
Linked packages and replacement overrides require resolution first.

Authored source bindings update only the selected sprite JSON. A timeline-owned
`images/scenery/...png` keeps its binding and ownership: Apply copies replacement
bytes into that owned canvas and records `editor.scenerySourceImage`, preserving
the selected source image. Definition references including nested image layers
and original graphic mappings protect shared canvases from overwrites. Foreign
owned canvases, inconsistent ownership, missing canvases and case collisions are
rejected. No images are deleted. Reopening shows the actual canvas binding, and
subsequent timeline editing continues to use the normal ownership checks.

Private `SSATED01` uses one two-column image row, a full logical source digest,
64 KiB maximum state and 1024-byte strings. Validate/first-frame Preview are
read-only. Apply rechecks the complete source before atomic GRO publication or
the recoverable folder journal. No-op saves preserve bytes; an injected failure
after canvas replacement verifies rollback of both canvas and definition.

Validation is recorded in [atlas-editor-validation.json](atlas-editor-validation.json),
`test_atlas_editor.py`, sprite/actor regressions and `scripts/test-atlas-editor.py`.
The integration covers actual folder/GRO/owned-canvas selectors, previews,
save/reopen and stale rejection, exact native sprite indices, unchanged geometry,
solid-cylinder/projectile behavior and Original/Software drawing. No manual
playthrough or new runtime format is claimed. Entry 7 remains partial pending
integrated creation-to-export verification (profile selection and package
declaration controls are delivered in the continuations below).

All 33 distinct Python tests pass: eleven atlas tests and twenty-two existing
sprite/actor regressions. Both builds and the real folder/GRO/owned-canvas/native
runs pass; all 47 backend files match both packages. The first Python run exposed
an incorrect `suffix` access on the immutable source-path adapter; the corrected
backend passes the full atlas suite. The first UI integration hit a Windows sharing
error replacing a just-read test snapshot. The checker now creates a fresh reopen
snapshot, matching the real dialog, and the final integration passes.

## Dedicated asset editors: build-profile selection and winners

**New Build Profile / Edit Build Profile** now expose the existing
`ssa.build-profile` v1 JSON contract without requiring raw JSON edits. They work
without an open archive. The package grid accepts 1..16 saved source folders or
GRO paths (typed legacy paths remain readable), the campaign picker lists
registered campaigns, and the winner grid selects declared replacements for
custom asset targets. Relative paths resolve against the profile directory.
The profile must stay outside every selected source package.

Scan reports exact dependency declarations and available override choices.
It does not resolve conflicts or compile maps. Validate invokes the existing
linker over immutable snapshots, checking exact releases, dependency reachability,
cycles, override ownership/type/ambiguity and full campaign/map admission.
Dependency order remains linker-derived; package row order does not silently
choose conflicting winners. The report includes resolved order and winners.
Source packages, artwork, palettes, geometry and gameplay remain unchanged.

Private `SSAPRF01` carries the original profile digest, validated input digest,
campaign field, package paths and winner pairs. It caps 1 MiB, 1024-byte printable
strings, 16 package rows and 4096 winner rows. Scanning caps each registry and
declaration table at 4096 entries, aggregate declarations and campaign choices
at 4096, and report text at 4 MiB. Existing package snapshot bounds remain:
4096 files/package, 32 MiB/file and 256 MiB aggregate source bytes. Link/reparse
paths and duplicate resolved package paths are rejected.

Validate binds the candidate values, profile location and full logical package
bytes, including unused authoring files. Save requires that review, recompiles
the same snapshot, then rechecks all sources and the profile before publication.
Changes require revalidation; an external profile edit requires reopening.
Scan/Validate output cannot overwrite the profile or old/new source inputs.
Existing profiles use atomic file replacement; new profiles use an atomic
create-only hard link so a newly occupied destination is preserved. No-op saves
retain exact original bytes. This is a private editor protocol, not a runtime
package or map format change.

Package dependency/override declarations remain **read-only** in this editor.
Their dedicated editing controls are delivered in the next continuation;
integrated creation-to-export coverage across all editors remains outstanding.
Existing linker restrictions also remain: original replacement
banks and animated scenery definitions are not admitted in linked packages;
their standalone support is unchanged. The editor does not silently broaden
linking, palettes, gameplay or any of the 33 exclusions. Entry 7 remains partial
and the delivered count stays twelve of eighteen.

Validation: [profile-editor-validation.json](profile-editor-validation.json),
`test_profile_editor.py`, `test_package_resolver.py` and
`scripts/test-profile-editor.py`. The native integration checks real new/existing
profile controls, folder/GRO inputs, explicit conflict resolution, full linked
campaign output, exact selected wall indices, unchanged WOD geometry and source
bytes, plus two-map progression/checkpoint admission. No manual editor session
or full playthrough is claimed. Asterion, installed packs, ROM and saves remain
untouched.

All 28 distinct Python tests pass: 13 profile-editor cases and 15 existing linker
regressions. The full initial profile suite had two test-setup errors (using the
standalone pack command for unresolved dependency inputs, and an incomplete
mocked reparse stat); both fixtures were corrected and passed. The final
profile/source recheck and scan bounds have additional focused coverage. The
SLADE build, actual UI integration and native campaign checks pass; all 48 backend
files match both packaged locations, and the frontend overlay matches its working
copy.

## Dedicated asset editors: package declarations and source archive workflow

**Package Dependencies and Overrides** adds three grids for the current saved
folder/GRO: exact dependency releases, required capabilities and declared custom
asset overrides. Capability and owned-replacement choices come from the existing
linker and registry. Package ID/title/release, asset registry, editor metadata,
payloads, geometry, original mappings and unrelated resources are preserved.
Apply changes only the three declaration fields in `mod.json`; no-op keeps its
exact bytes. Declarations with invalid versions, unknown capabilities or missing
replacement IDs can be repaired without discarding the asset registry.

Local validation rejects invalid/reserved IDs, self/duplicate dependencies,
non-exact versions, unsupported/duplicate capabilities, duplicate targets,
foreign/missing/unsupported replacement assets, local target type mismatches,
and override chains/cycles. Replacement definitions retain schema validation.
It deliberately does not claim external package availability, transitive
reachability, external types or full campaign correctness: the dialog and backend
direct authors to **Validate profile**, which retains all those checks. Removing
a declaration can therefore leave an unresolved draft until the full profile is
validated. Nothing is downloaded and no dependency is selected implicitly.

Original graphics/XM/SFX banks retain the existing incompatibility with linked
graph declarations. Empty declarations leave these standalone mappings intact.
Original `base:` wall overrides stay with their existing asset editors; this
inspector never converts or deletes them. Existing animated-scenery linker
restrictions, fixed palettes and all 33 scrapped exclusions stay unchanged.

Private `SSAGRD01` caps 1 MiB, 1024-byte printable strings, 16 dependencies,
21 current capabilities and 4096 overrides/registered assets. The full logical
source digest binds the request; Validate and Apply recheck the source. Apply
uses the existing recoverable folder journal or atomic GRO replacement. Tests
inject stale source changes and publication failures and check byte preservation.

**Save Mod Archive** now handles flat dependency folders as editable GRO drafts.
The bounded snapshot is checked for local declarations and definition shapes,
then rechecked before publication. All source bytes are retained. Nested archives
must be flattened before adding declarations; this path never rewrites textures
or map payloads. GRO and legacy source import can reopen graph-bearing authoring
drafts without requiring their dependencies locally. Their validation scope is
`dependency-authoring-draft` with `runtimeReady: false`. Ordinary standalone
validation/export and full build-profile compilation retain their own checks.

Validation is recorded in [declaration-editor-validation.json](declaration-editor-validation.json),
`test_declaration_editor.py` and `scripts/test-declaration-editor.py`. The real
SLADE test edits folder/GRO grids, rejects malformed rows, saves/reopens and
rejects stale requests. The resulting folder is exported and restored, and both
sources link to identical campaigns with the expected exact wall indices and
unchanged WOD geometry. Native checks exercise both maps, progression,
checkpoint restoration and completion. No manual session or full playthrough
is claimed. At that stage, broad creation-to-export verification across all
dedicated editors remained pending; the completion continuation below closes it.
Asterion, installed packs, ROM and saves remain untouched.

All 54 distinct Python tests pass: fourteen declaration/editor/archive cases and
forty existing package metadata, flat archive, source cache and linker regressions.
The SLADE build and real UI/native integration pass; all 49 backend files match
both packaged locations and the frontend overlay matches its working copy.
Legacy graph-source import and malformed-import non-publication are also covered.

## Dedicated asset editors: integrated completion

Entry 7 is now delivered for the supported asset contracts. The
[workflow matrix](editor-workflow-validation.json) passes all **16 stages** on
the rebuilt editor: fifteen real SLADE inspector integrations and one composed
creation/export workflow. [Coverage and boundaries](editor-workflow-coverage.md)
map the existing definition types and broader map/package tools to their checks.
All 49 backend files match the editor and native packages; the SSA frontend
overlay matches the working source.

The composed workflow performs **41 inspector edits**, including **18 from
blank New Definition templates**. The creation branch supplies required settings
through inspector operations, with the timeline creating the scenery animation;
it performs no raw definition edits. Generated UDMF supplies a separate exit
room, retaining the stable-ID and start-clearance requirements. Existing indexed
image controls are exercised by the common native SLADE integration; tracker and
sample composition continue to use the established external tool workflow.

The combined campaign crosses folder/GRO save and restore, material and scenery
animation, original actor bindings, controls/events, XM/PCM/emitter bindings,
sky/loadout, story/exit/campaign settings and original replacements. Each edit's
write set is checked. Authored artwork, palettes, geometry and placements are
preserved apart from the intended exit marker; selected spatial profiles and
gameplay controls remain explicit edits. A stale request from another inspector
is rejected without overwriting newer work. Further GRO round-trip and runtime
export produce byte-identical packages. Native combined-package admission and
cancellation cleanup pass, and a separate linked declaration/profile branch
passes native progression, entry restore and completion. Material checks cover
Original, Software and Vulkan rendering.

The [initial matrix](editor-workflow-initial-validation.json) exposed five older
test routines reusing ZIP snapshot destinations after reading them. Their native
integration routines now create fresh files for each open/reopen, matching the
real dialogs; the rebuilt checks pass. One later material fixture failed during
creation with Windows error 5 on transaction retirement, before SLADE ran.
Its temporary workspace was moved out of the build tree, and the same editor
and backend passed on rerun. The failure log is retained; source validation,
transaction semantics and compiler admission were not weakened. Creation fixture
rejections also confirmed that exits require stable IDs and a room separate
from the player start.

This completes the dedicated-editor entry, bringing the retained roadmap to
**13/18**. Unsupported custom NETRICSA drafts and the existing linked-package
restrictions remain explicit. All 33 scrapped exclusions, Asterion, installed
packs, ROM and saves are preserved. No manual editing session, full playthrough,
new runtime format or completion of the remaining five entries is claimed.

## Outstanding retained work

Custom multiplayer arenas, co-op campaigns and
multiplayer content agreement are still outstanding. Existing campaign XM and scenery animation remain supported.
Neither new multiplayer support nor a replacement showcase mod is claimed here.

## Validation summary

The sound continuation's [validation record](modding-sounds-implementation-validation.json)
records native playback and threaded lifecycle tests, all preview versions 9..16,
39 malformed package rejections, cancellation at every admission checkpoint, and
maximum original/custom/event/emitter counts. The unchanged-original-audio suite
passes 716,288 checks. Windows and SLADE builds pass and both packaged backends
and schemas match source. The broad Python run passed 197 of 198 tests; its one
failure was a stale assertion that maps had no optional schema fields. That
assertion was corrected, and all 36 focused authoring/sound/regression tests pass
afterward. The entire broad suite was not repeated. Eight retained entries are
implemented; no manual playthrough or completion of the remaining scope is claimed.

The audio continuation's [validation record](modding-audio-implementation-validation.json)
records 50 passing Python tests across music, source/cache, package and campaign
modules, successful full Windows and SLADE builds, and matching packaged backend
and schema files. New native tests admit all 24 original song replacements and
64 event tracks/bindings, reject 28 malformed new packages, and exercise real
threaded playback. Existing campaign XM, browser lifecycle and combined-graphics
integration regressions pass. The original XM test's stale settings-v23 assertion
was updated to the already-existing v24 encoding. These checks do not constitute
a manual playthrough or completion of the outstanding roadmap.

[Implementation validation](modding-implementation-validation.json) records 61
passing focused Python tests, successful complete Windows native and SLADE builds,
and the native feature reports. Existing masked-portal and decorative-sprite
integration checks also pass. SLADE's native indexed-image self-test and full
editor integration check pass; the integration check needed one retry after
Windows denied a staging-directory rename during GRO reopening.

The initial broad run executed 179 tests and exposed six failures: stale sky and
wide-map expectations, plus the template test's assumption that every schema
property is mandatory. Those tests were corrected to the supported contracts and
their modules passed in the focused follow-up. The entire broad suite was not
repeated. No manual campaign playthrough was performed.
