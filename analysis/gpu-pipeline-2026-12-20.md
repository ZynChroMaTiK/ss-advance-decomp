# Deferred Vulkan synchronization — 20 December 2026

Vulkan device rendering now lets the next CPU scene preparation overlap the
previous queued render and presentation. This extends the resident
[water/godray path](gpu-effects-2026-12-20.md). GBA/Original and Software retain
their renderers. Gameplay remains fixed at 60 Hz with the existing detached
interpolation; no weapon, muzzle, fuse, audio, wire, pack or save changes.

## Ownership and synchronization

The renderer retains one set of large GPU render targets and upload buffers.
Device-only final frames and reflected passes return after submission, without
immediately waiting on the render fence. Geometry, texture-cache content,
surface metadata, godray spans and HUD rectangles for the next view are prepared
in detached CPU arrays. Surface metadata previously wrote directly into a mapped
GPU upload buffer; it now uses ordinary CPU storage until submission.

Before uploading, changing descriptors, resetting the render command pool,
resizing attachments or reusing shared buffers, the renderer joins all pending
render and presentation submissions. A final water composition similarly waits
before reusing its effect resources. Water-plane metadata remains a synchronous
512 KiB readback, because the CPU needs it to prepare the reflected views.

Presentation has a separate command pool, command buffer and fence. It can
enqueue the blit after the render on the same queue without resetting the
executing render command buffer. Repeated presentation waits before reusing its
command buffer and acquire semaphore. Per-swapchain-image completion semaphores,
the transfer-stage acquisition dependency, resize, VSync selection and GDI
fallback retain their existing policy. CPU-upload presentation remains
synchronous. Swapchain reset and teardown drain their GPU users.

This is a bounded CPU/GPU pipeline, not multiple independently buffered GPU
frames. The next upload still waits for the previous frame, preventing unbounded
queue growth and avoiding duplicate full-resolution reflection/postprocess
targets. CPU preparation counters indicate that work began before an explicit
join; they do not independently measure actual concurrent GPU execution.

CPU capture and explicit renderer readback still return completed pixels.
`ssa_vulkan_flush` explicitly joins outstanding rendering and presentation, for
completion-sensitive callers and diagnostics. It does not establish physical
display scanout. Benchmarks drain warmup work before starting the clock and the
final queued frame before stopping it; final RGB materialization remains outside
the measured interval. The frontend smoke diagnostic also drains before reporting
elapsed time. The older saved benchmark already waited after every submission.

## Verification

Run `python scripts/verify-gpu-effects.py --pipeline` after building the main
Release project, isolated co-op acceptance executable and the Vulkan-disabled
game in `build/gpu-pipeline-2026-12-20/no-vulkan`. Keep that directory's two
`*_before.exe` baselines. The runner uses device mode for both sides of the scene
benchmark, includes both prior verification gates in fresh directories and writes
[gpu-pipeline-validation.json](gpu-pipeline-validation.json). Historical validation
JSON reports and benchmark baselines remain unchanged.

After an interruption, `--pipeline --resume` reuses successful composition-gate
logs only when its complete source/binary checkpoint and each log checksum still
match. Incomplete checks and the campaign teams run again. The final outer report
also requires all measured sources, binaries and prerequisite reports to match.

The new native pipeline fixture covers 96 consecutive device draws and 12 exact
capture checkpoints against a separate synchronous renderer. It changes palette,
camera, resolution, map, effects, windows and VSync; repeats presentation without
a new draw; skips some presentations; exercises CPU upload fallback and readback;
and releases caller allocations before closing with pending work and an abandoned
CPU scene. It checks deferred submission/preparation counters and unchanged
gameplay checksums. Vulkan synchronization validation covers this fixture, the
337 effects comparisons, the 768 composition comparisons, swapchain presentation
and the final frontend resize run.

The full gate also retains the 30 focused CTests, component ASan/UBSan/leak
suites, canonical co-op interpolation, legacy before/after/no-Vulkan captures
and fresh 2/4/16-player campaign teams. These are native integration and component
checks, not a full-engine sanitizer or physical-LAN/display/listening test.

## Measurements and remaining work

Paired measurements use hidden windows, muted audio and VSync off on the
available RTX 4060 Laptop GPU. Both builds retain native resolution and the same
effect settings. Frontend means use total scene draws divided by total elapsed
time across two paired runs, with build order reversed in the second pair.

Default-settings frontend results from the composition gate:

| Native resolution | Before | After |
| --- | ---: | ---: |
| 1920×1080 | 178.7 FPS | 229.3 FPS |
| 2560×1440 | 192.5 FPS | 230.6 FPS |
| 3840×2160 | 156.2 FPS | 229.4 FPS |

Isolated scene FPS (before → after), with both executables using
the GPU device path. These timings exclude frontend and display costs.

| Resolution | AA/AF/AO | Pool reflections | Pool + shadows | Godrays |
| --- | --- | ---: | ---: | ---: |
| 1920×1080 | Off | 154.2 → 199.6 | 148.5 → 191.9 | 197.1 → 349.4 |
| 1920×1080 | On | 125.9 → 164.5 | 124.7 → 160.3 | 138.9 → 208.0 |
| 2560×1440 | Off | 108.1 → 126.7 | 100.3 → 131.3 | 133.3 → 214.3 |
| 2560×1440 | On | 84.2 → 105.8 | 80.2 → 104.3 | 87.1 → 132.1 |
| 3840×2160 | Off | 58.9 → 67.6 | 58.6 → 64.3 | 67.1 → 108.2 |
| 3840×2160 | On | 41.0 → 53.4 | 42.0 → 39.9 | 43.4 → 64.0 |

All-effects frontend results (decals, water, godrays, shadows and AA/AF/AO):

| Native resolution | Before | After |
| --- | ---: | ---: |
| 1920×1080 | 83.9 FPS | 107.4 FPS |
| 2560×1440 | 61.7 FPS | 90.1 FPS |
| 3840×2160 | 41.3 FPS | 52.9 FPS |

This starting-map frontend workload has visible godrays and no visible water
reflection planes; the pool fixtures measure actual reflections. Absolute rates
varied between sessions, including for the unchanged baseline. Compare each
within-run before/after pair rather than treating the previous milestone's
absolute rates as the baseline for this run. The measured all-effects gains are
28–46%, but this full-window workload still misses 120 FPS at these settings.
No universal 120 FPS or physical-display rate follows from these fixtures.

The final gate passed. The new fixture recorded 646 checks, 96 draws, 12 exact
capture comparisons, 128 deferred submissions, 96 deferred presents and 84
preparations begun before an explicit join. Both prerequisite gates passed,
including six fresh campaign teams each. Synchronization validation reported
zero errors. All 450 source/binary/input manifest entries, three prerequisite
reports and 49 run logs were checked again after completion. Historical reports
and baseline executables were preserved.

CPU preparation, metadata readback, GPU shader cost and joins before shared
resource reuse remain. Multiple buffered GPU frames would require additional
resource/descriptor ownership and a separate latency/memory tradeoff. Ordinary
Windows audio failed-close ownership and the older transitive audit refresh
remain separate open tasks. Installed assets and distributions are untouched;
the launcher `App` stays in static storage.
