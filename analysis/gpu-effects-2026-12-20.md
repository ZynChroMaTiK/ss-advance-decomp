# Vulkan water and godrays — 20 December 2026

Follow-up: [deferred Vulkan synchronization](gpu-pipeline-2026-12-20.md) overlaps
the next CPU preparation with queued device work. The measurements below retain
this earlier effects milestone's synchronous-submission scope.

Eligible Vulkan gameplay now keeps reflective water and godray composition on
the GPU through final HUD composition and presentation. The existing Extras
settings select the effects normally. Native resolution, artwork, reflection
resolution, fixed-point godray coverage and palette blending are retained.
GBA/Original, Software and ordinary CPU capture callers retain their prior paths.

This extends [GPU composition](gpu-composition-2026-12-20.md). It does not change
the fixed 60 Hz gameplay clock, interpolation policy, weapons, shared muzzle,
cannon fuse, audio lifecycle, network protocols, packages or saves. The launcher
`App` remains in static storage.

## Device effects

The backend enables this optional path only when shader Float64, Int64 and the
required storage-buffer limits are available. Unsupported devices use the
existing CPU composition path. Vulkan remains optional at build and runtime;
`SSA_VULKAN=OFF` continues to build the legacy renderers.

For water, the main RGB image, full surface samples and reflection coverage
remain in device buffers. A compute pass derives coverage using the same depth,
height rounding, palette classification and distance fade as the old CPU pass.
Workgroups reduce plane bounds locally before updating the shared table. The
CPU receives a fixed 512 KiB table of first/last visible pixels for 65,536 possible
signed heights. Sorting by first pixel preserves the original plane order.
Only the matching reflected row interval is rendered for each plane.

Reflected shadows and godrays are resolved before the existing integer water
blend. Main-view shadow resolution follows all water blends, then main godrays,
SSAO/FXAA/motion processing, fixed-screen effects and HUD composition. Reflection
pixels, final RGB and depth no longer need a host round trip on this path.
The normal screenshot/readback API still materializes the completed RGB image.
Device-only views do not promise fresh CPU depth, water masks or statistics;
ordinary captures still provide them.

Godray geometry uses the existing fixed-point CPU projector. Ordered spans and
the existing blend tables are packed in ordinary CPU memory and uploaded once
per view. The compute shader retains the signed integer dither calculations,
double wall-plane depth test, palette nearest-color tie policy and no-op color
preservation. Signed remainder is formed explicitly to match C for negative
world texture coordinates. The nearest-color table is regenerated on the GPU
when the palette changes. Reflected and main views use the same policy.

The stored main frame is scoped to its renderer and dimensions. Starting a new
main scene abandons a stored frame left by a caller-side failure. A regression
injects failure after main capture, changes the view, and verifies a fresh retry
against the normal CPU composition result.

Explicit synchronization validation also found an existing swapchain-acquire
hazard: presentation waited on acquisition at the transfer stage, but its first
image transition used top-of-pipe as the source stage. That transition now uses
the transfer stage, chaining it to the semaphore wait. Effects and swapchain
checks pass with synchronization validation enabled; the verification runner
now requires it for those checks and the final frontend resize test. The initial
failure is retained in `build/gpu-effects-2026-12-20/effects-synchronization-validation.log`.

Per-pass fence waits, CPU reflection geometry preparation, the metadata
readback and device-local copies remain. There are no multiple frames in flight.
This change does not establish 120 FPS in every heavy scene or at every resolution.

## Measurement and verification

Final verification is run with `python scripts/verify-gpu-effects.py` after the
normal Release build, isolated co-op acceptance build and the Vulkan-disabled
game in `build/gpu-effects-2026-12-20/no-vulkan`. Preserve both before executables
in that directory. The runner writes [gpu-effects-validation.json](gpu-effects-validation.json).

The runner invokes both required earlier verification gates with fresh evidence
directories, retaining their historical reports and baselines. It also compares
the saved pre-change renderer against device composition at 1080p, 1440p and 4K,
with post effects off and with AA/AF/AO enabled. Each workload has two 60-draw
runs per build, reversing order for the second pair. Final RGB hashes must match.
Explicit readback for the final hash occurs outside the device timing interval.
Depth/mask/statistic fields are unavailable in device-only benchmark output.
The saved diagnostic requests CPU pixels in every case. Performance gains for
this step are therefore reported for water/godray scenes, which previously
required that path during gameplay. Default scenes already used GPU composition.

Measured scene FPS below uses the reciprocal of the mean frame time over the
two equal-length runs. Each cell is before → device. These isolated scene draws
exclude frontend and display costs; small differences between the two pool
fixtures should not be interpreted as shadows making rendering faster.

| Resolution | AA/AF/AO | Pool reflections | Pool reflections + shadows | Godrays |
| --- | --- | ---: | ---: | ---: |
| 1920×1080 | Off | 71.2 → 183.5 | 69.6 → 189.0 | 96.5 → 229.3 |
| 1920×1080 | On | 53.9 → 128.0 | 51.1 → 137.6 | 67.0 → 172.4 |
| 2560×1440 | Off | 39.2 → 125.9 | 38.4 → 121.6 | 49.1 → 145.3 |
| 2560×1440 | On | 27.7 → 100.6 | 29.0 → 92.9 | 36.5 → 102.1 |
| 3840×2160 | Off | 16.6 → 63.0 | 15.6 → 59.6 | 23.2 → 81.3 |
| 3840×2160 | On | 12.3 → 49.2 | 11.8 → 40.9 | 16.0 → 50.8 |

Separate real-clock frontend pairs use 600 requested simulation ticks, hidden
windows, muted audio, VSync off and all four world effects enabled with AA/AF/AO.
The existing bounded catch-up loop can stop at 601–607 ticks; actual ticks and
elapsed time are retained. These are controlled renderer/frontend measurements
on the available RTX 4060 Laptop GPU, not physical-monitor scanout or a guarantee
for the user's exact map and display configuration. Performance runs remove
`SSA_VULKAN_VALIDATION`; correctness runs explicitly enable it.

Final full-window means, computed as total scene draws divided by total elapsed
time across the two paired runs, are:

| Native resolution | Before | After |
| --- | ---: | ---: |
| 1920×1080 | 51.7 FPS | 123.7 FPS |
| 2560×1440 | 31.3 FPS | 81.4 FPS |
| 3840×2160 | 15.2 FPS | 50.1 FPS |

This starting-map workload has visible godrays and no visible reflection planes;
the pool fixtures above measure actual reflections. All four world-effect
settings and AA/AF/AO are enabled. These final-build measurements supersede the
exploratory timings for this step; timing varies across runs. Postprocessed
1440p and heavy 4K still fall short of 120 FPS.

The final gate passed after the swapchain barrier correction. All eight scene
RGB hashes matched in every benchmark pair. Both prerequisite gates passed,
each with six fresh 2/4/16-player acceptance teams. Explicit synchronization
validation reported zero errors in the 337 effects draws, the 48-present
swapchain check and the final frontend resize run. All 448 source/binary/input
manifest entries, three prerequisite reports and 47 recorded run logs were
checked again after completion.

Coverage includes:

* 337 exact CPU/device RGB comparisons (137,715,712 pixels) across real pool, sun-shaft, authored lava,
  original lava-pit and controlled two-height water views; odd sizes, palette
  changes, decals, shadows, AA/AF/AO, main and reflected godrays.
* Native synchronization validation, hidden-window device presentation with resize/VSync changes and explicit
  readback, plus interrupted-frame retry and unsupported-capability fallback.
* The existing 768 HUD/device comparisons, native Vulkan tests and 30 focused
  CTests; canonical co-op observer/interpolation checks with different local
  godray/reflection settings and unchanged gameplay digests.
* Actual portable span packing under GCC ASan/UBSan/leak checks: 730,505
  assertions over 300 ordered random frames and invalid-input/capacity cases.
  The prior overlay-bin and interpolation sanitizer suites also run.
* Before/after GBA/Original and Software screenshot hashes, including enabled
  world effects and the Vulkan-disabled executable. Fresh full co-op acceptance
  runs retain the original gameplay/lifecycle assertions and mixed renderers.

The fresh acceptance runs do not refresh the older transitive audit chain.
GPU/Win32 validation is native integration coverage, not a full-engine sanitizer.
Physical-display, physical-LAN and listening tests remain unperformed. The
ordinary Windows audio failed-close issue remains open. No distribution or
installed pack was republished.
