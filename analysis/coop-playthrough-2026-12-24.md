# Original co-op playthrough expansion and lifecycle repairs (2026-12-24)

Expanded input-driven campaign testing found a real post-respawn rejection.
A shooter who died with held or pressed fire could respawn with those previous-life
controller flags still set, while `coop_weapon_attacks` had correctly been cleared.
The next canonical frame then failed passive weapon validation. Both render observers
reproduced the same state; the focused pre-fix executable fails the neutral-input
assertion immediately after respawn.

`src/coop_respawn.inc` now clears `controller.held` and `controller.pressed` when
restoring the carried weapon. It retains the neutral attack-admission state and all
existing validation. Cadence, cooldowns, ammunition, weapon ownership, respawn wait,
custom spawn selection and canonical ordering remain unchanged. There are no renderer,
wire, save or asset changes.

A second defect appeared after deaths in Slave Compound. Its original one-shot
script closes and locks the entrance door after the team leaves. Returning dead
players to the initial starts could strand them in that sealed room. The archived
live mover/collision diagnostics and read-only ROM sector graph confirm the cause;
no original scripts or geometry were modified.

Original campaign respawns now search at the death location, then near living
canonical teammates. Each anchor tries its center and eight directions on four
96-unit rings. Native collision walks require standing clearance and a safe floor;
void/lava, mover sectors, unvisited trigger crossings and ledge-straddling landings
are rejected. Existing world/entity/player clearance checks still apply, with
pickup callbacks disabled during queries. An unavailable safe destination waits;
there is no unsafe fallback to the sealed initial room. Allocation failure also
waits. Custom campaign respawns retain their authored positions. Initial starts,
301-tick respawn wait, canonical ordering and all wire/save/asset formats remain.
Updated peers must use this same deterministic policy.

Four-player input play exposed a third defect at the third exit. `capture_entry`
required passive weapon readiness even though an eligible exit can coincide with
a teammate firing. The small controlled exit/fire fixture reproduces the rejection
before it can reach the cancellation callback. Capture now validates the actual
canonical attack-admission mask; only inventory and requested selection are copied.
The new world's controllers and pending attacks remain neutral. Invalid fire bits
and active slots without admission still fail, cancellation preserves the old digest,
and both nonterminal and terminal transitions remain checked. This shared session
repair also applies to custom campaigns; their authored respawn policy is intact.

## Reproducer and campaign driver

The focused fixture fires ordinary held/pressed combinations, explicitly injects
death as a controlled test, waits the original 301 active ticks, respawns, checks
neutral flags and advances another 60 movement ticks. It covers both canonical
slots, both render observers and original maps 0/3. It is separate from input-only
campaign evidence. Its pre-fix failure and exact executable/source are archived. Additional controlled
fixtures cover the sealed entrance, occupied death locations, wholly unsafe anchors
and living-teammate fallback. Both observers must agree, the closed door stays
byte-identical and subsequent ordinary session ticks remain valid.

The campaign driver uses independent private PC input accumulators and read-only
navigation queries. Its host rule mask is 7; Friendly fire is selected per case. It calls the production co-op session step, explicit respawn,
advance and retry APIs. Two-player and larger runs compare independently owned
worlds with different observers. It never queues original scripts or changes
positions, health, equipment, map data, actor controllers or completion state.
Navigation modifies only copied planner maps/bodies. Consecutive maps use the
session's earned inventory carry. Each attempt has the unchanged 30,000-tick limit;
up to three explicit retries may follow actual total wipes. Every accepted exit
requires all canonical teammates alive and the real original VM exit. Failed
attempts and the original limits are retained; retries are reported, not hidden.

This driver is adapted from the existing solo campaign planners. The old solo and
original first-level fixtures and their assertions are unchanged. Failed bot
attempts exposed supply/target loops, narrow-passage contention and poor close-range
weapon choices. Test-input changes are archived separately from the production
respawn repair. They do not establish an engine defect by themselves.

## Scope

This is headless native campaign and component validation, supplemented by the
existing native frontend and custom multiplayer regressions. Local replica agreement
is not a physical LAN or Internet playthrough. No physical display/listening, new
FPS, universal gameplay acceptance or full-engine sanitizer claim is made.

## Reproduction

Run the Release `ssa_coop_respawn_input_check.exe` and
`ssa_coop_transition_input_check.exe` from the repository root. The input driver
accepts `PLAYERS LAST_LEVEL START_LEVEL FRIENDLY_FIRE`, with zero-based level
indices; omitted arguments default to 2 players, last level 11, start 0 and FF off.
Examples: `ssa_coop_campaign_play_check.exe 1 10` and
`ssa_coop_campaign_play_check.exe 2 6` reproduce the accepted bounded prefixes.
The full `1 11` and `2 11` attempts retain their failures in the dated evidence.
No frame limit or assertions are reduced for the full attempts.

The dated gate uses fresh evidence and serializes native/UDP checks. Its
`gate-01` destination is intentionally single-use; preserve it rather than
rerunning into that directory. `seal.py --check` is read-only.

## Accepted validation and remaining coverage

Main/no-Vulkan/isolated builds and **43 CTests** pass. Focused respawn coverage passes **11,868 assertions** per main/no-Vulkan/Linux run; existing all-map original integration passes **420,876** per run. Main/no-Vulkan input observations match exactly across eleven consecutive solo levels and seven consecutive two-player levels. The solo prefix includes one real wipe/retry on level eleven; the two-player prefix includes one wipe/retry on level four plus ordinary respawns. These are explicitly bounded prefixes, not a successful full-campaign gate. The failed full attempts remain archived.

Exit/attack capture passes **2,602 assertions** per build. Four-player levels one through three, sixteen-player level one and two-player Friendly-fire level one also match main/no-Vulkan. The earlier four-player transition failure is retained.

The first broad gate stopped at archived custom-fixture loading, before gameplay. Its failure is preserved. Fresh fixtures were exported with the existing authoring pipeline and passed the unchanged 44-case advancement suite. The old export script then failed its separate generated-SLADE-bundle equality check: eleven editor bundle files differ from source, while the main game mod-tools match. That failed script and diagnostic are preserved; the generated editor bundle was not changed. The fresh native checker was run independently with every original predicate intact; no complete legacy export/distribution gate is claimed. The remaining checks continued only after frozen source/executable hashes matched; no completed checks or original assertions were discarded.

Linux ASan/UBSan/leak checks cover focused respawns and transitions, all-map controlled original integration, solo level one and two-player levels one/two; their observations match Windows. Existing multiplayer renderer cases, both native presentation/effect matrices, Vulkan synchronization checks, three legacy weapon suites and six custom campaign teams pass. All 44 custom peers complete in 3,208 ticks with matching peers and unchanged packet-fault assertions.

The final-map solo bot still dies in dense combat; the two-player bot stops progressing on level eight after separation and encounter/navigation difficulty. All internal validators and observer comparisons remain intact at the latter failure. No new engine defect is inferred from those bot failures. Full twelve-level input-only original acceptance remains pending. Larger-roster and Friendly-fire attempts are listed in the validation JSON with their actual exit codes and per-level outcomes. No failed attempt, tick bound or historical report was rewritten.

Preservation: 524 protected inputs, 835 historical reports and 1479 archived prior-task artifacts match their baselines.
