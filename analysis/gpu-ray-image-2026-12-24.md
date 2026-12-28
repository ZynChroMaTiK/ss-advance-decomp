# Direct godray attachment reads, 2026-12-24

The accepted Vulkan change removes a full-resolution surface-sample copy before
eligible godray passes. It preserves rendering output and the existing shading
calculations. GBA and Software retain their rasterizers, and gameplay remains at
60 Hz. Heavy water and sprite scenes still need further work; this is not a
universal 120 FPS result. Evidence collection began on December 23.

## Implementation

Five production/build files change: CMakeLists.txt, rays.comp, vulkan_renderer.c,
vulkan_effects.inc and vulkan_compose.inc. The shared godray shader builds an
additional rgba32f storage-image variant. Binding 1 reads the current attachment's
depth directly. The original buffer shader remains byte-identical. Palette
lookup, integer dithering, double-precision depth comparisons, shadows, pass
ordering and buffer size limits remain unchanged.

Plain views and current reflected views can use the image path. A main view
resumed after water must continue using its retained main_samples buffer because
the attachment now belongs to the latest reflection. Postprocessing after plain
godrays can also use the existing image pipeline, avoiding allocation or copying
of ray_samples solely for AO/motion inputs. CPU captures retain their prior path.

Eligibility uses the existing format, combined image-usage and requested-extent
checks. Unsupported capabilities retain the original copied-buffer path. The
new pipeline is lazy and freed on close. The attachment transitions from
TRANSFER_SRC to GENERAL before compute reads, then returns to TRANSFER_SRC;
color writes and subsequent consumers retain explicit visibility dependencies.
These requirements follow the [Vulkan storage-image guide](https://docs.vulkan.org/guide/latest/storage_image_and_texel_buffers.html)
and [image barrier specification](https://docs.vulkan.org/refpages/latest/refpages/source/VkImageMemoryBarrier.html).

No gameplay, network, save, mod, ROM, audio ownership, frame scheduling, weapon,
projectile collision/muzzle/fuse or static App allocation changes are included.
Resident HUD composition still bypasses the CPU-frame HUD cache.

## Measurements

GPU timestamps identified transfers as a large part of heavy water/godray cost.
The profiler deliberately serializes measured ranges, so its milliseconds are
diagnostic attribution rather than ordinary throughput. Sixty-four before/after
diagnostic case comparisons match final images: each plain godray case has
exactly one fewer transfer, while all other benchmark cases retain their counts.
The eliminated copy is 16 bytes per pixel, or 126.56 MiB at 3840x2160; this is
logical copy payload, not measured memory-bus traffic.

Final independent current-baseline godray scene means:

| Resolution | Postprocessing | Before | After | Lower frame time |
|---|---|---:|---:|---:|
| 1920x1080 | Off | 2.218 ms | 1.766 ms | 20.4% |
| 1920x1080 | AA/AF/AO | 4.228 ms | 3.337 ms | 21.1% |
| 2560x1440 | Off | 6.056 ms | 4.169 ms | 31.2% |
| 2560x1440 | AA/AF/AO | 10.100 ms | 6.414 ms | 36.5% |
| 3840x2160 | Off | 13.520 ms | 8.339 ms | 38.3% |
| 3840x2160 | AA/AF/AO | 20.434 ms | 14.858 ms | 27.3% |

The initial independent matrix reduced this case by 28–35%. Water/crowded cases
are retained as controls; no general speedup is inferred from their fluctuations.
The all-effects frontend includes retained water main views and is reported separately:

| Resolution | Before FPS | After FPS |
|---|---:|---:|
| 1920x1080 | 119.1 | 118.3 |
| 2560x1440 | 81.6 | 81.8 |
| 3840x2160 | 44.1 | 43.5 |

This all-effects frontend remains broadly unchanged because the main water view retains its samples. These heavy cases still fall below 120 FPS; the godray benchmark improvement is not a general frame-rate fix.

The uninstrumented benchmark uses 60 timed frames per scene, final GPU completion
inside timing, and two pairs in reversed order. All eight final image hashes
match in every pair. Masks 0 and 7 provide deterministic comparisons; wall-clock
motion blur is not used as a cross-run exact-image oracle. The initial matrix
includes NVIDIA clock/power telemetry. A final independent matrix repeats the
paired measurements. Local RTX 4060 Laptop GPU results do not establish other
hardware performance or physical scanout. Controls and all raw repetitions remain
in the JSON/evidence, including ordinary clock/power variation.

## Verification

Main Release, a fresh Vulkan-disabled build and isolated co-op acceptance build pass. The current 33-check matrix and the complete composition prerequisite gate pass, including all 41 CTests, exact before/after legacy and Vulkan captures, menu/host/frontend checks, pause/fade clocks and images, pending-work/swapchain synchronization, 768 composition draws and 337 effects comparisons. Existing Linux overlay/ray-bin/interpolation components pass ASan/UBSan/leak checks. Six fresh 2/4/16-player campaign teams (44 peers), both Friendly Fire settings and packet faults, finish in 3,208 ticks with matching peers and unchanged assertions. Additional automap, classic-HUD/NETRICSA and run-exit checks pass.

The full historical menu/effects chain was run but remains **failed** at the continuation benchmark comparison against its December 19 executable. The preserved executable from before this optimization reproduces the same four pixel-hash mismatches (cases 1, 3, 4 and 5); all eight cases match the candidate in pixel/depth/water hashes and actor/wall counts. This establishes a pre-existing baseline mismatch, not a new image regression. The old baseline, assertion, failure and reports are unchanged. No full chained historical acceptance pass or second set of campaign teams is claimed. The continuation native/presentation/sanitizer/resize checks passed before the failure. Its unreached all-effects frontend, legacy-effect captures and resize checks were completed separately by effects-tail.py using the same predicates. The independent final performance matrix also uses the preserved current-before executable. Historical baseline reconciliation remains separate work.

The isolated tests/vulkan_ray_image fixture preserves every existing effects
assertion across native support, missing storage-image format support, rejected
combined usage and insufficient extent. It covers odd dimensions, reflected
godrays, multiple water planes, shadows, postprocessing, palette changes,
presentation/resize and interrupted main-view capture. Each mode compares 337
images (137,715,712 pixels), for 1,348 comparisons in total. Native mode exercises
plain and reflected image reads while retaining 120 main-water buffer pipeline
binds; its 144 full-sample copies disappear. All three fallback modes exercise
those copies. Zero Vulkan validation errors are reported.

The existing post-image capability matrix passes all 3,072 resident draws;
its native mode now uses 403 image bindings and 399 sample copies versus 802
sample copies in each fallback. The original composition, pending-work and
screen-effect assertions remain intact. Capability failures are injected on
supported local hardware; they are not physical tests of every unsupported GPU.

All 2050 unchanged baseline entries, 524 protected inputs and 1473 prior archived evidence files verify. Before files, shader headers, tested executables, diagnostic/benchmark matrices and all logs are retained in build/gpu-pass-2026-12-23. Historical reports and failed diagnostics are unchanged.

No physical display/LAN/listening or full-engine sanitizer claim. The GPU shader
is checked by exact native images and Vulkan validation; component sanitizers
cover their own CPU components, not GPU execution.

## Reproduction and remaining work

Build tests/vulkan_profile and target ssa_vulkan_profile_suite. Run the isolated
ray and post-image matrices with validation and synchronization enabled. Run
scripts/profile-vulkan.py at odd dimensions for correctness and separately without
validation for diagnostic attribution. Rebuild main Release, isolated co-op and
Vulkan-disabled targets. Prepare fresh evidence with matching before executables
and run scripts/verify-gpu-effects.py --menu --evidence-dir. The dated
run-validation.py additionally runs the current menu/host/frontend and transition
matrices. The historical continuation assertion currently stops that chain as
described above; check-historical-baseline.py preserves the pre-change control,
and finish-validation.py completes the unreached current-baseline checks.
Use fresh output directories. Keep heavy validation serial and preserve
assertions and deadlines.

seal.py --check verifies the sealed source, binaries and evidence without
rewriting the report. Historical reports retain their original snapshots.
Further targets are water/reflection transfers and sprite-heavy raster work.
Historical continuation-baseline reconciliation is also pending.
Broader menu transition grouping and the unfinished base Advance co-op adapter
are separate tasks; this change does not complete them.
