# Vulkan rendering continuation — 19 December 2026

Follow-up: [GPU composition](gpu-composition-2026-12-20.md) adds device-resident
final composition while preserving Original and Software rendering. It also
corrects the benchmark harness: `SSA_VULKAN_VALIDATION=0` still enabled validation
in the historical runs below. Their recorded results remain valid for that
configuration; use the new paired measurements for the next change's speedup.

This continues the [game audit](game-audit-2026-12-19.md). Ordinary PC gameplay
now renders between simulation ticks, with detached camera/body interpolation,
and ordinary Vulkan gameplay presents through a Win32 swapchain. The previous
60 Hz presentation ceiling is removed. Gameplay, weapon, physics and network
clocks remain at 60 Hz. Original weapon timing, the shared projectile muzzle and
the cannon's original age >480 fuse fixes remain in place.

The 120 FPS target is reached in the controlled, unlocked 1080p/1440p frontend
workload described below. It is **not** reached in every scene or feature
combination. Reflections, godrays, postprocessing and 4K remain substantially
more expensive. These are hidden-window measurements on the available RTX 4060
Laptop GPU, not a physical-monitor test or a reproduction of the user's exact
map, graphics settings and display configuration.

## What changed

* Presentation uses a separate 240 Hz maximum scheduling deadline during active
  PC gameplay. Solo uses a high-resolution waitable timer with a normal-timer
  fallback; co-op continues polling its checked owner while servicing local draw
  deadlines. Focus loss, menus, fades, death and transitions retain their
  established behavior. VSync remains the user's choice; `--vsync off` provides
  a per-launch override without rewriting settings.
* The renderer owns two detached snapshots. Camera position, pitch, wrapped yaw
  and live actor positions interpolate between consecutive simulation states.
  Sector selection uses the displayed position. HUD, artwork and fixed-screen
  effects use the current state. Epoch, observer, mode, FOV, map, pause, missing
  ticks and large teleports cut history. Actor identity/type, enemy lifetime IDs
  and projectile age protect against slot reuse. A fresh shot appears at its own
  muzzle. This interpolation introduces approximately one tick of presentation
  latency; it does not predict or modify gameplay positions.
* The exact existing CPU-selected sky column/row tables feed a GPU fullscreen
  background triangle. Cached indexed artwork replaces the old full-frame CPU
  background fill and RGB upload. The fallback retains the original CPU path.
* Interactive views without CPU depth consumers can download RGB only: four
  bytes per pixel instead of the compact path's twelve. GPU depth/surface data
  remains available for GPU postprocessing. Reflections, godrays and unsupported
  surface shading retain the required richer path. Capture/debug callers still
  receive full depth/statistics unless they explicitly opt into `color_only`.
* Reflection composition consumes compact depth/code samples, eight bytes per
  pixel instead of sixteen; unused UV sample transfers were removed.
* Optional Vulkan window presentation uploads the finished RGB/HUD buffer and
  blits it into a letterboxed swapchain. It preserves VSync, handles resize,
  window changes and out-of-date images, and owns one completion semaphore per
  swapchain image. Menus/overlays and unavailable WSI use GDI. The Original and
  Software renderer paths remain available.

This is not yet a wholly GPU-resident renderer. Scene readback, CPU HUD/effect
composition and final RGB upload remain. Removing those transfers requires
moving the remaining composition onto the GPU; merely adding more triangles or
lowering geometry detail does not address the measured cost.

## Measurements

The real-clock frontend workload runs 600 simulation ticks, scripted movement
and look, default graphics options, muted audio, native rendering resolution,
and VSync explicitly off. It counts scene draws and successful swapchain
presents; changing interpolated subframes are separately observed. The two
resolution runs end at the same health, entity count and pitch, confirming that
the script is sampled per simulation tick rather than per rendered frame.

Exact final frontend results are in
[additional validation](render-continuation-additional-validation.json), under
`frontend-unlocked-1920x1080` and `frontend-unlocked-2560x1440`.

| Native resolution | Scene draws | Elapsed time | Mean draws/second |
| --- | ---: | ---: | ---: |
| 1920 × 1080 | 1,700 | 10.171 s | 167.1 |
| 2560 × 1440 | 1,218 | 10.121 s | 120.3 |

The 1440p result has little margin above 120; workload, thermal state and enabled
effects can move it below that target. These are means, not minimum-FPS or
frame-time-percentile guarantees.

The paired benchmark compares the preserved pre-continuation executable with
the new build, sequentially on the same device, using 60 warmed moving-camera
draws per case. It measures full captures, including depth/statistics, and
excludes window presentation. Interactive RGB-only gains are therefore additional
to these capture-path measurements. See
[paired benchmark and campaign evidence](render-continuation-validation.json).

Selected full-capture timings, in milliseconds per draw (lower is better):

| View | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| 1080p start | 6.713 | 4.904 | 26.9% |
| 1440p start | 12.515 | 7.895 | 36.9% |
| 4K start | 28.696 | 17.214 | 40.0% |
| 1080p pool with reflections | 16.513 | 13.741 | 16.8% |
| 1440p pool with reflections | 28.000 | 22.363 | 20.1% |
| 4K pool with reflections | 63.184 | 49.959 | 20.9% |
| 1440p godrays | 20.743 | 16.700 | 19.5% |
| 1440p crowded view | 15.654 | 12.441 | 20.5% |
| 1080p start, postprocessing mask 15 | 11.051 | 9.302 | 15.8% |

All effects-off pairs match full RGB, depth, water and coverage-statistic hashes
at 1080p, 1440p and 4K. The effects-on comparison matches depth, water and
coverage; its wall-clock-dependent motion effect is not required to produce the
same RGB hash across timed runs. These are exact comparisons to the preserved
Vulkan build; existing Vulkan/software rasterization differences are separately
reported by the renderer check.

VSync-on runs remain display-limited. Turning VSync off removes that limit when
the driver offers immediate presentation; otherwise the backend falls back to
FIFO. An unlocked frame count does not prove physical display scanout at that
rate. Heavy reflection scenes still exceed the 8.33 ms budget for 120 FPS, and
4K requires further work.

## Validation and reproduction

Build the normal Release targets and isolated `tests/coop_acceptance` project,
then run `python scripts/verify-render-continuation.py`. This runs checks and
timings sequentially, records commands/log hashes, and rejects source or binary
changes during verification. The paired benchmark requires the preserved
`build/render-continuation-2026-12-19/ssa_vulkan_bench_before.exe`; without it,
the benchmark runner can record current measurements but cannot reconstruct a
before/after comparison. Generated co-op packages and per-slot logs remain under
`build/coop-acceptance/render-continuation-2026-12-19`.

Coverage includes:

* The full 30-test focused CTest suite, including the prior gameplay fixes.
* Vulkan background/fallback and RGB-only parity, reflections, postprocessing,
  and the existing geometry/actor tests, with Vulkan validation enabled.
* Software/Vulkan interpolation pixel and depth references, immutable gameplay
  state, canonical two-observer co-op digests across both Friendly fire choices,
  and discontinuity guards. The co-op interpolation fixture performs 416 draws.
* 1,010,012 component assertions under GCC ASan/UBSan/leak checking: 1,000 ticks,
  100 reordered slots, five fractions, integer limits, invalid inputs, and
  same-type projectile/enemy slot reuse. Its sector lookup is a test double;
  native map and canonical digest integration are separate tests.
* Two hidden Win32 windows, 48 swapchain presents, resize, source-size changes,
  VSync changes and repeated GDI retirement, with zero validation errors.
* Real frontend Vulkan presentation/resize under validation, plus Original and
  Software resize smoke tests and unlocked native-resolution runs.
* Six complete checked co-op campaign teams, 44 separate Windows processes,
  2/4/16 players, both Friendly fire choices, 3,182 ticks per team, combat,
  natural death, inventory-preserving requested respawn, wipe, explicit voting,
  retry, advance and completion. FF-on runs inject dropped and duplicated hello,
  ACK, command, checksum and vote messages. This is UDP loopback, not physical
  LAN or Internet testing.

The Windows build retains an existing weapon-wheel ambiguous-entrypoint linker
warning. This is not full-engine sanitizer coverage or a physical audio
listening test. The older transitive acceptance audit remains historical and
unrefreshed, as explained in the initial audit; these are fresh independent
results. No installed pack, ROM, save, palette, exclusion, network wire format
or portable/editor distribution was rewritten. The large launcher `App` stays
in static storage.

## Remaining audit work

The next rendering work is GPU-resident final composition and reducing the
remaining reflection/godray/postprocessing synchronizations, measured against
the expensive scenes rather than only the start view. The ordinary Windows
audio adapter's retryable failed-close ownership issue from the original audit
also remains open. This continuation does not claim to resolve every finding
in the whole-game audit.
