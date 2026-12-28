# Game technical audit — 19 December 2026

Follow-up: [Vulkan rendering continuation](render-continuation-2026-12-19.md)
removes the 60 Hz presentation ceiling, adds interpolation and Vulkan window
presentation, and reduces transfers. It supersedes the rendering disposition
below; the original measurements and gameplay findings remain historical evidence.

The four requested areas exposed three gameplay defects and a frame-pacing defect.
Those are repaired in the source build. **Sustained native-resolution 120+ FPS is
not achieved by this change.** The remaining blockers are the presentation
scheduler and synchronous GPU/CPU transfers, not triangle count alone.

This review covers the game loop, three renderer paths, weapon/controller and
projectile composition, collision/combat integration, co-op ownership and
lifecycle, audio output, persistence, package admission, and test infrastructure.
It combines source review, original-ROM execution, native integration tests,
sanitizers on the portable weapon/projectile runtimes, and multi-process campaign
tests. It is not an exhaustive review of every source line, every authored pack,
every driver, or every original campaign route.

## Findings and disposition

| Priority | Finding | Disposition |
| --- | --- | --- |
| P1 | Gameplay presentation is gated by 60 Hz simulation; co-op draws are separately scheduled at 16 ms | Confirmed, open: prevents genuine 120+ FPS presentation |
| P1 | Vulkan synchronously downloads full-frame scene information and presents through GDI | Confirmed and measured, open: requires a rendering/presentation refactor |
| P2 | An unconditional 8 ms wait followed rendering and DWM synchronization | Fixed: sleep only for time remaining before the next simulation deadline |
| P2 | Discrete weapons retain ROM animation durations but lose original controller-frame delays | Fixed using ROM durations, the existing seven-refresh timing model, and fractional clock conversion |
| P2 | Rocket, Prion, and cannon launch origins and no-target headings differ | Fixed in the PC composition with a shared muzzle policy |
| P2 | Unlimited player projectile range disables the cannon fuse | Fixed: cannon uses the original finite motion path |
| P2 | Original-ROM test bindings no longer match the native C structures | Fixed: native player-array capacity and the appended arena-mode field are represented |
| P2 | Ordinary Windows audio close discards device cleanup errors | Source-confirmed, open; driver-failure consequences not fault-injected |
| P3 | Classic HUD test expects settings version 23 although production writes 24 | Fixed test expectation; production settings format unchanged |

No ROM instructions, save format, package format, network wire version, installed
packs, user artwork, or exclusions were changed. The launcher `App` remains
static, outside the thread stack.

## Rendering and the 120 FPS target

`platform/win32/game.c::run` advances gameplay at 60 Hz and renders only after a
simulation or screen-state change. `game_coop.inc::coop_service` uses a separate
`next_draw = now + 16` schedule. Removing a renderer bottleneck cannot by itself
turn either path into genuine 120+ FPS gameplay presentation. Rendering the same
snapshot repeatedly would not solve the motion smoothness requirement.

The previous loop also called an unconditional eight-millisecond message wait
after `present`, which can already have waited in `DwmFlush`. Rendering plus a
second wait can miss the next display refresh. The replacement subtracts actual
render/presentation time from the simulation deadline. Simulation remains 60 Hz;
weapon, physics, audio, and co-op clocks are not accelerated. The hidden-window
checks validate completed frames and resize behavior, not physical monitor
refresh timing or a measured reduction of the user's exact 30 FPS workload.

Vulkan draws actual geometry, but `vulkan_renderer.c::submit` then copies the
color and surface data to host memory and waits on a fence. The normal compact
1080p path transfers approximately **7.91 MiB up and 23.73 MiB down per draw**.
At 120 draws/s that alone is roughly 3.71 GiB/s of aggregate transfers, before
extra passes, CPU processing, HUD composition, GDI copies, or synchronization.
At 4K those image sizes quadruple. Reflections add scene passes; enabled post
effects can add another upload, compute submission, fence wait, and download.
Fence-wait timings include GPU execution and transfers, not just removable idle
time. Low geometric complexity does not eliminate these pixel and transfer costs.

Fresh measurements use `ssa_vulkan_bench`, RTX 4060 Laptop GPU, 60 warmed draws
per case, moving cameras, and native resolution. They are isolated renderer
throughput, excluding normal game-loop pacing and physical display presentation.
The complete timings, bytes, buffer hashes, and feature combinations are in
`game-audit-validation.json`. There is no claimed before/after GPU speedup: an
experimental auxiliary-attachment optimization did not establish a reliable gain
and was removed. The retained rendering change is the deadline-aware wait.

Selected mean draw times (milliseconds, with equivalent isolated throughput):

| Native resolution / post effects | Start, no decals | Pool with reflections | Crowded sprites |
| --- | --- | --- | --- |
| 1920 x 1080 / off | 6.27 ms / 160 FPS | 15.17 ms / 66 FPS | 8.86 ms / 113 FPS |
| 2560 x 1440 / off | 13.17 ms / 76 FPS | 26.91 ms / 37 FPS | 14.89 ms / 67 FPS |
| 3840 x 2160 / off | 31.74 ms / 32 FPS | 75.68 ms / 13 FPS | 33.29 ms / 30 FPS |
| 1920 x 1080 / AA, AF, AO, motion blur | 10.43 ms / 96 FPS | 20.77 ms / 48 FPS | 12.76 ms / 78 FPS |

These are short sequential samples on this laptop, not percentile frame-time
measurements, a controlled cross-machine comparison, or guaranteed player FPS.
They demonstrate resolution/effect cost and the remaining gap to 8.33 ms.

The appropriate implementation order for 120+ FPS is:

1. Separate presentation from the fixed simulation clock, with presentation-only
   interpolation for camera and moving actors. Keep input/physics and checked
   co-op commands at their established rates. Reset interpolation on respawn,
   teleport, map change, pause, camera-mode change, and network discontinuity.
2. Add a Vulkan swapchain and keep scene color, depth, reflections, post effects,
   and HUD composition on the GPU until presentation. Keep readback for captures
   and correctness tests, rather than every interactive frame. Preserve Software
   and Original fallbacks.
3. Use GPU timestamps and frame-time distributions to separate geometry,
   reflections, post effects, queue waits, simulation, and presentation. Validate
   at 1080p/1440p/4K with effects both enabled and disabled, targeting a total
   frame budget below 8.33 ms, not only a fast standalone scene pass.

This audit does not silently reduce native resolution or disable effects to meet
a headline FPS number.

## All ten weapon intervals

The mGBA probe now accepts weapons 1–10. It runs the original ROM with only RAM
inventory/current-weapon setup, captures 600 hardware refreshes per weapon, and
records original game-frame ticks and shot counters. The ROM is unchanged.
The clock is 16,777,216 Hz / 280,896 cycles per hardware refresh, approximately
59.7275 Hz. The ROM's rendering-dependent game frames vary; an exact universal
wall-clock fire interval does not exist for every original scene.

The native port already corrected the per-call automatic guns. Discrete weapons
still ran a controller every 60 Hz tick: their animations completed in the right
nominal tick duration, but the extra original-frame observation/restart delays
were compressed. The repair keeps smooth 60 Hz animation and gates the next
attack using the ROM animation table, rounded to the existing seven-refresh
controller model plus its next-frame boundary. Fractional conversion avoids
repeated integer-rounding drift. Standalone recovered controllers remain intact.

| ID / weapon | Original capture: common steady gap, hardware refreshes | Native gap before, 60 Hz ticks | Corrected PC timing model |
| --- | --- | --- | --- |
| 1 / chainsaw | 6–7; 85 intervals over 584 refreshes | Existing fractional cadence | Unchanged measured mean, about 8.693 attacks/s |
| 2 / Colt | 35 | 25 | 35 refreshes, about 586 ms |
| 3 / shotgun | 76–77 | 69 | 77 refreshes, about 1,289 ms |
| 4 / Tommy gun | 7 | 7–8 | Unchanged, about 8.533 shots/s |
| 5 / minigun | 7 | 7–8 | Unchanged, about 8.533 shots/s |
| 6 / rocket launcher | 42–44 | 33 | 42 refreshes, about 703 ms |
| 7 / Prion | 21–22 | 11 | 21 refreshes, about 352 ms |
| 8 / bomb | 129–130 | 121 | 133 refreshes in the seven-refresh model, about 2,227 ms |
| 9 / Time Strike | 47–49 | ROM animation is 36 ticks plus controller boundary | 49 refreshes, about 820 ms; target requirement retained |
| 10 / cannon | Mostly 49, with scene-dependent variation | 37 | 49 refreshes, about 820 ms |

First-shot latency and the initial ROM transition differ from steady-state
cadence; the PC retains its responsive buffered first click. Consequently raw
ten-second shot totals need not equal the ROM capture exactly. For example the
rocket trace changes from 19 native shots to 15, against 14 original shots whose
first attack starts later and whose frame lengths fluctuate. This is an explicit
stable PC timing model, not a claim to replay original render-cost jitter.

The user-authored enhanced modes remain unchanged: Colt 450 ms per hand, its
1,070 ms reload / 1,400 ms dual reload, and the enhanced shotgun's 1,750 ms cycle.
Chainsaw's existing PC reach/damage policy is also retained. Time Strike still
requires a valid target in the game. Its new cadence fixture temporarily enables
the original empty-gesture counting policy to compare with the ROM; it does not
enable untargeted damage in production. Actual target, fall, and rejection cases
are covered by the special-weapons tests.

## Shared muzzle and cannon fuse

The common PC muzzle for weapons 6, 7, and 10 is centered laterally, normally
80 world units forward projected along pitch, and 32 units below the live eye
plus the aiming-slope term. All three use the actual player heading, so failed
original adjacent-target probes cannot skew only some projectile types by 512
angle units. Near-obstruction shortening is retained and applied to Prion too.
The below-eye origin places shots at the view weapon rather than at the camera.
Launch position and velocity remain independent of later mouse movement,
walking, jumping, and observer view. Enemy projectiles retain their own origins.
Bomb and Time Strike are area/targeted effects, not muzzle-fired projectiles.

Original `10A20` expires a projectile when the signed age is **greater than
480**, not equal to 480. The native PC enabled unlimited player range for the
shared movement path, accidentally suppressing that check for cannonballs too.
The adapter now routes type `0x67` through finite motion. At one tick per 60 Hz
update, the fuse expires on the 481st movement update (about 8.02 seconds).
Original hardware time is about 8.04 seconds to 480 refreshes, with expiry on
the next controller update. Expiry takes the ordinary cannon explosion,
damage/credit, particle, and removal path. Impact can still explode it earlier.
Airborne no-gravity flight, floor rolling, bouncing, penetration, self-damage,
and the Friendly fire choice remain intact.

The regression fires an actual player cannon, holds only its velocity stationary
to avoid collision, and advances its age naturally through every tick 1–480.
It then checks explosion/removal with increments of 1 and 7. Separate trajectory
tests exercise real motion. Only pool-capacity fixtures hold the cannon timer,
explicitly, to reach 100 concurrent projectiles; that is not a gameplay change
or natural-fuse test. The retired-enemy-slot reuse fixture retains an extra
volley when necessary, still comparing every step with the single-player path.

## Broader systems review

| System | Current evidence and conclusions |
| --- | --- |
| Physics/combat/enemies | Portable weapon and projectile integration covers 16 maps, actual collision/damage, enemy death, bounce, conversion, pool exhaustion/reuse, and failure guards. This does not prove all original campaign routes. |
| Presentation/HUD/settings | Vulkan correctness comparisons, all focused CTests after the HUD expectation repair, and a 600-frame hidden Vulkan frontend run with resize, pitch, jumping, and completed-frame pixel checks. Settings remain version 24 with existing migration behavior. |
| Co-op/network | New isolated acceptance run uses six 2/4/16-player teams, both FF choices, 44 Windows processes, real clocks, UDP loopback, normal combat/death/respawn/retry/advance/completion, and five dropped/duplicated packet classes per FF-on run. Existing protocol versions and vote semantics remain intact. |
| Co-op gameplay ownership | The changed cadence uses already-serialized cooldown/phase fields. No rendering state is added to gameplay digests. All participants need the same game build; wire compatibility alone does not make old and changed gameplay agree. |
| Audio | 46 continuous-weapon voice cases, boss-phase loop checks, and muted waveOut in co-op acceptance pass. Ordinary `ssa_win32_audio_close` still ignores reset/unprepare/close return values and clears ownership anyway; the checked co-op adapter already retains failed-close handles. Port that retryable ownership contract to the ordinary adapter and add driver-error injection before claiming equivalent failure safety. No physical listening test was performed. |
| Saves/profile | Source inspection confirms bounded records and temporary-file writes, checked byte counts/flush, and atomic replacement. Existing profile I/O and frontend tests pass. Installed saves were not rewritten by this audit. |
| Mod/package loading | Fresh malformed-archive probes isolate all three unsupported ZIP cases while preserving a valid neighboring campaign. Current source has bounded ZIP preflight and native ZIP write/close checks; older audit findings are not automatically current defects. Warm source preparation now uses a frozen logical snapshot and materializes on demand. No installed-pack reimport or rewrite was performed. |
| Network admission | Current source has a bounded challenge table and response budgets, unlike the old slot-exhaustion audit snapshot. Transport/admission tests pass. This is not an Internet/physical-LAN or hostile-peer security certification. |
| Runtime/storage | The static launcher allocation remains. No new per-thread copy of the large application/game state was introduced. |

## Validation and reproducibility

See [machine-readable evidence](game-audit-validation.json),
[additional regression evidence](game-audit-additional-validation.json), and
`build/game-audit-2026-12-19/` for commands' output. The new runner is
`python scripts/test-game-audit.py --coop --benchmark`, after building the
Release checkers and isolated `tests/coop_acceptance` target. It writes fresh
co-op packages/logs under `build/coop-acceptance/game-audit-2026-12-19`.

Fresh checks include 16,384 whole projectile-motion ROM comparisons, 25,600
projectile-controller ROM comparisons, 11,652 weapon-controller/switch/cooldown
ROM comparisons, 164,997 weapon-runtime and 37,132 projectile-runtime assertions
under GCC ASan/UBSan with leak checking, all ten cadence traces with four view
preparations per tick and pause guards, enhanced/special weapons, Gunrilla,
Vulkan validation, and multi-process co-op acceptance. Native high-level PC
integration is tested on MSVC; the sanitizer scope is the portable component
runtime, not the entire engine/frontend.

The final Windows CTest run passes all 29 focused tests. The dedicated cannon
co-op run passes 44 observer/map cases and 32,802 single-player baseline steps,
including bounce, rolling, penetration, slot reuse, Friendly fire, fatal retry,
and explicitly controlled pool-capacity cases. Each fresh campaign acceptance
team completes 3,182 ticks; these are new logs, not the older 1,524-tick evidence.

The old transitive acceptance evidence is historical. Running the legacy
`scripts/test-coop-acceptance.py --audit-only` currently fails while checking its
old combat logs against current acceptance assertions; it does not reach the
full chained audit. That failure is retained in `legacy-chain-audit.log`.
The new audit report is independent current evidence; it must not be represented
as a successful refresh of every older chained gate. No portable distribution,
installed showcase pack, or editor distribution was republished.
