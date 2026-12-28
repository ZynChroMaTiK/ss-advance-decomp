# Co-op, campaign and rendering follow-up - 2026-12-25

The reproducible slow-admission lobby failure is repaired. Vulkan water bounds
now reuse an exact per-row projection calculation. Difficulty/progress integration
passes across all six policies, but full input-only campaign acceptance remains
incomplete: all twelve automated attempts eventually died or stalled.

## Co-op admission

A deterministic guest admission lasting 11 seconds previously let the host drop
the guest under the existing 10-second lobby timeout. The same test now passes
with Vulkan available and with Vulkan disabled. Synchronous validation polls its
own lobby at bounded callback points, including chunked file reads, runtime mod
admission, generated/original campaign preparation, preview validation and guest
candidate matching. It never reenters menus or gameplay or changes socket ownership.

The stack-owned control captures the lobby pointer and configuration. Changed
ownership/configuration cancels unpublished work; adoption still checks the current
identity and state. The roster action refreshes real time after blocking admission,
avoiding a stale timestamp being passed to the monotonic lobby clock. Timeouts,
formats, content identities, simulation clocks and checked gameplay remain intact.
Ordinary mod-worker cancellation/deadline behavior is preserved.

The initial reproducer, intermediate stale-clock failure and successful reruns
remain in the evidence directory. This establishes a plausible, reproduced failure
mechanism; it does not prove the cause of the earlier intermittent no-Vulkan failure.
Tests also reject stale configuration controls and controls after ownership handoff.

## Difficulty and campaign coverage

The input-only checker now accepts an explicit six-policy difficulty argument while
preserving its old invocation. It keeps real inventory, combat, movement, exits,
respawns, 30,000 ticks per attempt and three retries. Step results match each tick
and team digests are compared every 60 ticks. The navigation/input helpers are
byte-identical to the pre-task baseline. Unsuccessful navigation/combat candidates
were archived and discarded; no health grants, altered encounters or relaxed
assertions were used to force a pass.

All attempts started at level 1 and requested all 12 levels, Friendly fire off:

|Players|Difficulty|Completed levels|Stopping level (1-based)|Final outcome|
|---:|---|---:|---:|---|
|1|Tourist|9|10|30,000-tick navigation/combat stall|
|1|Easy|9|10|30,000-tick navigation/combat stall|
|1|Normal|5|6|30,000-tick navigation/combat stall|
|1|Hard|5|6|Team wipe|
|1|Serious|0|1|Team wipe|
|1|Mental|5|6|Team wipe|
|2|Tourist|0|1|30,000-tick navigation/combat stall|
|2|Easy|0|1|30,000-tick navigation/combat stall|
|2|Normal|10|11|30,000-tick navigation/combat stall|
|2|Hard|0|1|30,000-tick navigation/combat stall|
|2|Serious|0|1|Team wipe|
|2|Mental|0|1|30,000-tick navigation/combat stall|

There are 43 completed levels in aggregate and zero complete campaigns. No peer
step/digest divergence was observed. Tourist/Easy solo stalled at a remaining
enemy near a closed route on level 10. Several harder solo runs stalled or died
around the first boss level. Two-player Normal reached level 11. Several other
team runs stalled on an unreachable optional first-level enemy; Serious suffered
team wipes. These results describe this automated driver, not a proof that those
levels are unwinnable or that the balance is fair. Full campaign completion and
subjective boss balancing remain unaccepted.

Separately, native frontend tests traverse all 12 levels at each SE1 difficulty,
plus Original Serious, with two checked peers. They enqueue the real ROM exit
script after 120 controlled ticks per map, retaining checked voting, inventory
carry and normal progress recording. Both builds pass 85 exits per observer:
partial last-level completion cannot unlock Mental; full Original/Alternate Serious
does; an unlocked host can admit a guest without local Mental progress. These are
controlled transition/unlock checks, explicitly not input-only playthroughs.

## Rendering change and measurements

Profiling identified repeated double-precision projection work in water bounds.
A small GPU prepass computes the original `precise double` expression once per
screen row when the previous bounds result found visible water. Otherwise the
bounds pass computes the original expression per eligible pixel. This is only a
workload hint: both branches recalculate current-frame projection, so newly visible
water, camera movement and resolution changes cannot reuse stale projection data.
The prepass branch reads the exact stored bits. Plane rounding, coverage,
reflection ordering, quality and the other rendering paths are unchanged.
The table adds eight GPU-local bytes per row after the existing 512 KiB metadata;
only the original metadata is read back. At 2160 rows this is 17,280 extra bytes,
not a full-frame allocation. Descriptor admission includes the complete size.
Existing compute barriers order the prepass writes before bounds reads.

The initial unconditional prepass improved isolated water benchmarks but regressed
the dry 1080p native frontend (about 127 to 112 draws/s). That candidate, its binary,
and its complete timing pairs are preserved. The conditional version avoids its
extra dispatch when no water is visible. Its final native comparison is below.

AO quad sharing and workgroup-shared water projection were measured, archived and
rejected; the AO shader is unchanged from the baseline. Initial prepass diagnostic GPU timestamps
suggest water bounds falling from roughly 1.96/2.07 ms to 0.86/1.00 ms at 4K.
Those instrumented runs serialize ranges and overlapped other CPU work; they are
attribution evidence, not ordinary frame-rate measurements.

The uncontended ordinary benchmark then ran three alternating before/after pairs
for each resolution and effects mask, 120 frames across eight scenes per run:
36 runs total. Every final color/depth/water hash and compared scene counter matches.
The table shows median frame milliseconds on the local RTX 4060 Laptop GPU:

|Resolution|AA/AF/AO mask|Water shadows|Before ms|After ms|Change|
|---|---:|---|---:|---:|---:|
|1920x1080|0|Off|6.054|5.512|-9.0%|
|1920x1080|0|On|6.544|6.082|-7.1%|
|1920x1080|7|Off|7.290|7.294|+0.1%|
|1920x1080|7|On|7.555|7.226|-4.4%|
|2560x1440|0|Off|10.061|9.276|-7.8%|
|2560x1440|0|On|9.499|9.163|-3.5%|
|2560x1440|7|Off|11.467|10.675|-6.9%|
|2560x1440|7|On|13.781|12.134|-12.0%|
|3840x2160|0|Off|20.807|18.675|-10.2%|
|3840x2160|0|On|20.797|19.040|-8.4%|
|3840x2160|7|Off|25.765|22.706|-11.9%|
|3840x2160|7|On|24.844|23.602|-5.0%|

Mask 7 enables deterministic AA/AF/AO; mask 0 disables them. The 1080p mask-7
water case without shadows is essentially unchanged. Unaffected scenes also
fluctuate in the raw data, so these local medians are not universal gains or a
statistical confidence interval. The 4K water cases still take about 19-24 ms.
Crowded 4K scenes remain around 15-19 ms. Neither establishes a 120 FPS target.
Scene raster work, reflected passes and full-frame transfers remain substantial.

Two further alternating pairs per resolution run the actual native presentation
loop for 600 simulation ticks with effects enabled, VSync off and one presentation
per draw. These hidden-window results count scene draws per elapsed second:

|Resolution|Before draws/s|After draws/s|Change|
|---|---:|---:|---:|
|1920x1080|130.5|130.3|-0.2%|
|2560x1440|87.4|89.4|+2.3%|
|3840x2160|47.2|47.4|+0.4%|

All runs retain the expected health/entity/view state, resident composition,
fixed metadata readback and zero full-frame materialization/presentation upload.
These measurements are not physical-display scanout rates. Six GBA/Software
before/current/no-Vulkan captures match exactly. Resize, menu return, transitions,
effects and Vulkan synchronization checks pass.

## Validation and preservation

Main/all, fresh no-Vulkan and isolated GPU builds pass. All 45 CTests pass.
Both ordinary co-op frontend suites and both delayed-load cases pass; both new
difficulty progression suites pass. GPU effects, composition and pipeline fixtures
retain their existing assertions with zero validation errors. The isolated profile
also checks that a row-table range one byte too small is rejected and the exact
range is accepted. Final guard builds and checks precede the native timing window.

The first native frontend runner also omitted the screen-effects fixture's required
mode argument. Its failure is preserved; the fresh runner supplies each of images,
pause, clock and death-clock explicitly without weakening the fixture.

The validation JSON records commands, raw outcomes, timing tables and hashes.
All protected inputs, pre-task snapshots and prior historical evidence are verified.
Failed playthroughs, discarded shader/bot candidates and initial build diagnostics
are retained. `build/followup-audit-2026-12-25/seal.py --check` verifies without
rewriting. Gameplay balance, projectiles, assets, saves, audio ownership, static App,
60 Hz simulation and wire formats are unchanged. No new physical LAN/display,
listening, full-engine sanitizer or complete input-only campaign acceptance claim.
