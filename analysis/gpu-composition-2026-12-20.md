# Vulkan device composition — 20 December 2026

Follow-up: [GPU water and godrays](gpu-effects-2026-12-20.md) extends this path
to those effects while retaining the CPU capture and legacy renderer contracts.
The measurements and exclusions below describe this earlier composition step.

Vulkan can now keep eligible gameplay frames on the GPU through postprocessing,
fixed-screen effects, weapon/HUD composition and swapchain presentation. This
removes the full-frame scene RGB readback and final RGB upload on those frames.
The GBA/Original and Software renderers remain available with their existing
CPU composition. Their output is checked against the saved pre-change executable,
including a separate build with Vulkan disabled.

This implements the GPU HUD/final-composition step proposed after the
[rendering continuation](render-continuation-2026-12-19.md). It does not implement
GPU-only godrays or reflection composition. When either feature is enabled,
the existing capture/composition path remains in use. Gameplay clocks, weapons,
the cannon fuse, physics, audio and network state are unchanged.

## Device path and fallback

The renderer's `device_present` flag explicitly opts into device output; it is
zero by default. The frontend enables it for eligible Vulkan gameplay when
swapchain presentation is available. Original, Software, CPU capture callers,
arena overlays and startup diagnostics keep the normal path. Missing backend
callbacks or unsupported surface/size conditions fall back before consuming the
active pass. Vulkan failure retains the existing Software fallback.

The CPU still decodes native HUD artwork and chooses its exact pixel-center
coverage. It emits rectangles in the same painter order instead of expanding
those rectangles over the full-resolution CPU framebuffer. An integer compute
shader performs opaque writes, classic 45% darkening and alpha blending with
the original rounding. Rectangle lists are binned into 32-pixel tiles, preserving
order and bounding allocation sizes. Fixed-screen effects retain their existing
inverse sampler, mirrored artwork and fractional-origin behavior.

A device frame records world rendering, shadow resolution, SSAO/FXAA/motion
passes, screen effects and HUD composition in one submission. Surface metadata
and intermediate RGB buffers stay in device memory. The completed image is
blitted to the existing swapchain without uploading CPU pixels. Artwork, palette,
axis tables and HUD command data still upload as needed; this is not a claim of
zero host/device traffic.

Opted-in CPU pixels are explicitly stale until `ssa_pc_renderer_readback`
materializes the completed frame. Screenshots, pause/completion captures,
NETRICSA captures and GDI fallback request that copy before reading pixels.
The device owner, framebuffer address and dimensions are checked; a frame
overwritten by another scene cannot be silently read back as the old frame.
After a CPU copy is exposed, presentation uploads the CPU buffer normally, so
later CPU overlays are not bypassed. Ordinary captures still receive their
normal depth/statistics; device-only views do not promise fresh CPU depth.

The main thread still waits for completion before presenting, and presentation
remains a separate submission. Multiple frames in flight and removal of the
remaining device-local copies are future work. Existing VSync selection,
letterboxing, resize handling and GDI fallback remain.

## Performance measurements

The final paired measurements and all commands are in
[gpu-composition-validation.json](gpu-composition-validation.json). They use the
saved pre-change executable and the final executable, the same RTX 4060 Laptop
GPU, default graphics options, muted audio, explicit VSync off, 600 simulation
ticks requested, scripted movement/look and hidden windows. The pre-existing
loop stops after its bounded catch-up batch, so a slow run can end at 601–607
ticks; actual ticks and elapsed time are recorded. Each resolution has two runs
per build, with reversed order in the second pair. The framebuffer renders at
the stated resolution; these are not physical-monitor scanout measurements.

| Render resolution | Before, draws/s | After, draws/s | Increase |
| --- | ---: | ---: | ---: |
| 1920 × 1080 | 154.10 | 222.27 | 44.2% |
| 2560 × 1440 | 95.75 | 211.29 | 120.7% |
| 3840 × 2160 | 61.95 | 159.81 | 158.0% |

These averages use total draws divided by total elapsed time across each pair
of runs. They are not minimum-FPS or frame-time-percentile guarantees. Enabled
godrays/reflections use the prior path and are not represented by these gains.
There is run-to-run variation: the two 1440p baseline runs were 87.23 and 104.26
draws/s, versus 211.47 and 211.11 after the change. These short measurements
establish a gain in this workload, not a fixed speedup for arbitrary scenes.

The new runs assert that every scene draw uses device composition and that scene
readback, presentation upload and explicit materialization byte counters remain
zero throughout the measured run. Health, entity count and pitch must agree
across builds and resolutions. Framebuffer size and visual quality are retained.

**Benchmark correction:** the previous runner set `SSA_VULKAN_VALIDATION=0` when
it intended to disable validation. The backend treats the variable's presence
as enabling validation, so those historical measurements included validation
overhead. The runner now removes the variable for performance tests. Correctness
tests explicitly enable it. Use the new paired comparisons, not a direct ratio
against the old 167.1/120.3 figures, to assess this change.

## Validation

All checks below passed on the final Release builds. The supplementary
continuation gate also passed; source/binary hashes and GPU verification log
hashes were rechecked after both runs completed.

Run `python scripts/verify-gpu-composition.py` after building the normal Release
targets, the isolated co-op acceptance target, and the Vulkan-disabled game at
`build/gpu-composition-2026-12-20/no-vulkan`. The script requires the preserved
`ssa_native_game_before.exe` in the same dated directory. It rejects changes to
the measured source, ROM or binaries during verification and records log hashes.

The validation includes:

* All 30 existing focused CTests and the existing Vulkan renderer tests.
  Changed portable renderer sources also pass GCC `-Wall -Wextra -Werror`.
* 768 exact RGB comparisons against normal Vulkan CPU composition: original and
  classic HUDs, odd/aspect-ratio resolutions, HUD states, decals, shadows,
  anisotropic filtering, FXAA, SSAO and stationary motion-blur configurations.
  Additional checks exercise moving blur, mirrored screen art, fallback features,
  explicit readback and stale-owner rejection. Vulkan validation is enabled.
* Direct device-frame presentation with resize, VSync changes, repeated present,
  explicit readback and CPU-edited frame presentation; no frame upload or
  materialization occurs during direct presentation. The existing separate
  two-window swapchain checks also run.
* 13,298,389 assertions on the actual portable bin builder under GCC ASan/UBSan
  and leak checking, including 200 deterministic random frames, painter order,
  pixel coverage, capacity limits and invalid-input guards. The prior 1,010,012
  interpolation component assertions also run.
* Exact before/after BMP hashes for GBA/Original, Software at two resolutions,
  and ordinary Vulkan captures. Original and Software also match the executable
  built with `SSA_VULKAN=OFF`. That executable's requested-Vulkan fallback is
  exercised separately. Software is selected explicitly using disposable saved
  settings under the build directory; merely omitting `--vulkan` selects the
  application's default Vulkan renderer and would not test Software.
* Canonical co-op observer digest checks with device composition/interpolation,
  and fresh complete campaign runs for 2/4/16 players with both Friendly fire
  settings. The latter explicitly enable device presentation for Vulkan peers,
  assert device frames and swapchain presents, and retain the existing combat,
  death, requested respawn, wipe, voting, retry, advance and completion checks.
  This is real-clock UDP loopback with scripted hidden windows and muted audio.

The earlier continuation gate is also rerun with
`python scripts/verify-render-continuation.py --evidence-dir build/gpu-composition-2026-12-20/continuation`.
Its new evidence-directory option retains the historical reports and benchmark
executable. This covers the existing full-capture renderer benchmark, including
the heavy-effects case, and the earlier acceptance configuration. The fresh
results are recorded in that directory's `verification.json` and
`benchmark/validation.json`; the new GPU-path evidence remains in the report
linked above.

The legacy transitive audit remains historical; these are fresh independent
checks, not a claim to have refreshed every older gate. GPU/Win32 code is tested
through native integration and Vulkan validation, not a full-engine sanitizer.
There is no physical-display, physical-LAN or audio-listening claim. Installed
packs, ROM, saves, the palette, exclusions and wire protocols are preserved.
The launcher `App` remains in static storage; no distribution was republished.
