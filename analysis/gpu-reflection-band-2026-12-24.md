# Reflection row copies, 2026-12-24

Vulkan device reflections without godrays now copy only the rows consumed by
reflection blending and shadow resolution. This removes unnecessary transfer
work while preserving exact output. It is a small optimization, not a general
120 FPS fix. GBA, Software, CPU captures, gameplay and rendering quality remain
unchanged.

## Implementation

Only platform/win32/vulkan_effects.inc changes in production. The color copy for
a reflection without godrays uses first_row/end_row, preserving the absolute
buffer offset first_row * width * 4. Width, row pitch and shader indexing remain
unchanged. begin already rejects empty or out-of-range bands. Buffer allocation,
shaders, masks, retained main samples, postprocessing and barriers are untouched.

The offset keeps the existing shader's absolute pixel indices valid; setting the
buffer offset to zero would incorrectly rebase the rows. The [Vulkan copy-region specification](https://docs.vulkan.org/refpages/latest/refpages/source/VkBufferImageCopy.html)
defines the byte offset, source image offset and tightly packed region layout.

Reflections containing godrays retain the full color copy because that pass
dispatches over the complete image. Main-view copies remain full. No new GPU
feature requirement or runtime setting is introduced. Existing capability
fallbacks, the previous direct godray image path, resident HUD cache bypass,
60 Hz simulation, projectile fixes, audio ownership, static App and file/wire
formats remain unchanged.

## Measurements

The fixture's 72 eligible reflection copies transfer 14,222,712 pixels instead of 29,313,024: 51.48% less logical color-copy payload. Its 24 reflected-godray copies remain full. These are copied pixel counts, not measured bus traffic or a claim that every reflection covers the same fraction of the screen.

The first check alternates full and partial copies per frame on one backend,
with completion inside timing and exact readback outside it. Four 4K runs cover
both shadow settings and postprocessing masks 0/7, comparing 960 frame pairs.
This removes process-order variation but serializes each frame, so it does not
represent normal rendering overlap.

The ordinary before/after benchmark preserves normal overlap and reverses run
order. All 96 case comparisons match final images. Reflection results are mixed:
the 4K shadow-plus-postprocessing case regressed in both separate-process pairs.
That result is retained rather than discarded or averaged into a broad FPS claim.

To investigate, a second same-process test retains normal overlap across
60-frame batches, drains completion inside timing, and alternates six full/band
batch pairs per shadow/postprocessing combination. All 24 final images match.
The suspected slowdown does not reproduce consistently there: most pairs favor
the smaller copy, and each configuration's aggregate mean and median improve.
This supports retaining the reduced transfer work, while whole-frame performance
remains variable. The same-process hooks are private diagnostics, never game code.

Same-process 4K overlapping batches (six alternating pairs, 60 frames per batch):

| Postprocessing | Shadows | Full mean | Band mean | Full median | Band median |
|---|---|---:|---:|---:|---:|
| Off | Off | 24.101 ms | 22.251 ms | 23.849 ms | 21.593 ms |
| Off | On | 25.793 ms | 24.433 ms | 26.238 ms | 24.651 ms |
| AA/AF/AO | Off | 27.592 ms | 25.576 ms | 26.865 ms | 25.721 ms |
| AA/AF/AO | On | 26.585 ms | 26.056 ms | 26.729 ms | 26.419 ms |

Ordinary 4K benchmark, means of two reversed-order pairs (different processes):

| Postprocessing | Shadows | Before | After |
|---|---|---:|---:|
| Off | Off | 20.944 ms | 20.136 ms |
| Off | On | 20.934 ms | 20.959 ms |
| AA/AF/AO | Off | 25.154 ms | 24.264 ms |
| AA/AF/AO | On | 25.742 ms | 27.751 ms |

The postprocessed shadow case above is slower and remains part of the evidence. No consistent whole-frontend FPS improvement is claimed. The all-effects frontend measurements are:

| Resolution | Before FPS | After FPS |
|---|---:|---:|
| 1920x1080 | 138.7 | 137.7 |
| 2560x1440 | 96.8 | 96.9 |
| 3840x2160 | 50.0 | 51.1 |

Both batch order and raw runs are retained, with NVIDIA telemetry for the normal
benchmark and same-process batch tests. Local RTX 4060 Laptop GPU throughput does
not establish physical scanout or other hardware performance. Do not infer
improvements in unrelated scenes from their fluctuations. Heavy water/postprocessed
scenes remain below 120 FPS. No shading, precision, texture or resolution reduction
was used to obtain these results.

## Validation and preservation

Main Release, fresh no-Vulkan and isolated co-op builds pass. All 33 current checks and 41 CTests pass, including host/menu/frontend, pause/reveal/death clocks and images, composition/effects/pending-work synchronization and exact before/after captures. The composition prerequisite gate passes its Linux overlay/ray-bin/interpolation component ASan/UBSan/leak checks and six fresh 2/4/16-player campaign teams, both Friendly Fire settings and packet faults. All 44 peers finish in matched teams at 3,208 ticks with original assertions and deadlines. Automap, classic HUD/NETRICSA and death/retry/exit checks also pass.

The new isolated matrix keeps all existing effects assertions. Each of its three
modes compares 337 images covering seven scenes, odd sizes, water, multiple planes,
shadows, reflected godrays, postprocessing, palette changes, resize/presentation and
interrupted main captures. Modes are normal partial copies, a private full-copy
reference, and partial copies after poisoning the whole scratch buffer. Exact
images in the last mode detect unintended consumption of uncopied rows. The hooks
also require full color copies when rays exist and check absolute offsets/bounds.
All 1,011 comparisons pass with zero Vulkan validation errors. The existing
godray capability matrix passes 1,348 comparisons and the post-image matrix passes
3,072 resident draws, including all capability fallbacks.

The full historical menu/effects chain still fails its December 19 continuation benchmark comparison. The saved pre-change executable reproduces the same four pixel-hash mismatches (cases 1, 3, 4 and 5) and matches the candidate in all compared fields. The baseline, guard and failure remain unchanged. No full chained historical pass is claimed. Continuation presentation/sanitizer/resize checks pass before that failure; remaining all-effects frontend/capture/resize checks were completed separately with the same predicates and current baseline. No second set of campaign teams is claimed.

All 2061 unchanged baseline entries, 524 protected inputs and 835 prior archived evidence files verify. Before files/executables, all raw timings (including slower pairs), tested binaries, source and logs are preserved in build/gpu-reflection-band-2026-12-24. Existing reports and prior failures are untouched.

No physical display/LAN/listening or full-engine sanitizer claim. GPU correctness
comes from native image comparisons and Vulkan validation. CPU component
sanitizers cover their own components, not GPU execution.

## Reproduction

Build tests/vulkan_reflection_band and target ssa_reflection_band_suite. Its README
documents matrix, per-frame and overlapping-batch diagnostics. Use fresh paths for
the dated build/check-candidate/run-paired/check-overlap helpers. Rebuild the main,
isolated co-op and no-Vulkan targets, then run the current checks and full historical
menu/effects gate serially. Its known continuation baseline mismatch is retained;
the dated control verifies the saved pre-change executable, and effects-tail.py
completes the otherwise unreached current-baseline checks. Do not weaken the
historical assertion or edit prior reports. seal.py --check is read-only.

Remaining work includes larger water/reflection and sprite raster costs,
historical baseline reconciliation, broader menu transition grouping and the
unfinished base Advance co-op adapter.
