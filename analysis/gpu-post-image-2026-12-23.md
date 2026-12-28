# Direct Vulkan postprocessing attachment reads, 2026-12-23

The accepted change removes the remaining surface-image copy before SSAO or camera motion blur in eligible plain Vulkan views. Final paired plain-scene frame times fall by about 31% with AA/AF/AO enabled; the all-effects frontend is broadly unchanged. GBA and Software rendering, fixed 60 Hz gameplay, weapons, muzzle/collider/fuse behavior, loading, audio ownership and multiplayer protocols are preserved. Heavy-scene 120 FPS remains unresolved.

## Implementation

Five production/build files changed: the Vulkan backend, both postprocessing includes, the shared post shader and its CMake shader-generation rules. The same shader source builds the original three-buffer pipeline and an image variant with an rgba32f storage-image descriptor at binding 2. The compiled original buffer shader is byte-identical to the accepted previous build. All shading calculations, clamping, pass order and conservative buffer-size limits remain unchanged.

The backend queries both format support and the exact combined attachment/transfer/storage usage at the requested extent. Unsupported formats, combined usage or dimensions retain the old attachment usage and buffer path. The image pipeline is created lazily and freed with the renderer. Plain device views needing surface samples transition the attachment from TRANSFER_SRC to GENERAL for compute reads, then restore TRANSFER_SRC. Color-write visibility, image layouts and the resident RGB read-before-copy barrier are retained. The format/layout requirements follow the [Vulkan storage-image documentation](https://docs.vulkan.org/guide/latest/storage_image_and_texel_buffers.html) and [resource descriptor specification](https://docs.vulkan.org/spec/latest/chapters/descriptors.html).

Water and godrays continue binding their retained main-view buffers, because reflected attachments cannot replace the main-view chart. Host/capture postprocessing retains its combined input buffer and sample-unit offset. AA alone requires no surface samples and keeps the buffer pipeline. No save, mod, ROM, public gameplay or wire format changes.

This removes one 16-byte-per-pixel copy for eligible frames: 126.56 MiB of logical copy payload at 4K. This is not a measured memory-bus bandwidth figure. The isolated timestamp diagnostic confirms exactly one fewer transfer call for AO-enabled plain scenes and unchanged counts for AA-only, disabled postprocessing, water and godrays, across 32 comparisons.

## Paired measurements

RTX 4060 Laptop GPU, uninstrumented renderer benchmark, 60 timed frames per scene, AA/AF/AO enabled, two reversed-order pairs in each independent matrix. The full gate repeats the initial matrix; all 96 image comparisons in each matrix match. Timings are local throughput measurements, not physical scanout. The full-gate values are:

| Resolution | Case | Scene | Before ms | After ms | Lower frame time |
|---|---:|---|---:|---:|---:|
| 1920x1080 | 0 | start | 4.066 | 2.779 | 31.7% |
| 1920x1080 | 1 | start | 4.116 | 2.811 | 31.7% |
| 1920x1080 | 2 | pool | 4.349 | 3.000 | 31.0% |
| 1920x1080 | 3 | pool | 7.040 | 7.159 | -1.7% |
| 1920x1080 | 4 | pool-shadows | 7.204 | 7.476 | -3.8% |
| 1920x1080 | 5 | godrays | 4.998 | 4.971 | 0.5% |
| 1920x1080 | 6 | crowded | 6.525 | 5.032 | 22.9% |
| 1920x1080 | 7 | crowded | 6.588 | 5.211 | 20.9% |
| 2560x1440 | 0 | start | 6.803 | 4.695 | 31.0% |
| 2560x1440 | 1 | start | 6.951 | 4.700 | 32.4% |
| 2560x1440 | 2 | pool | 7.303 | 5.091 | 30.3% |
| 2560x1440 | 3 | pool | 11.571 | 11.403 | 1.5% |
| 2560x1440 | 4 | pool-shadows | 11.873 | 11.712 | 1.4% |
| 2560x1440 | 5 | godrays | 8.423 | 8.319 | 1.2% |
| 2560x1440 | 6 | crowded | 12.810 | 8.652 | 32.5% |
| 2560x1440 | 7 | crowded | 11.290 | 10.312 | 8.7% |
| 3840x2160 | 0 | start | 15.319 | 10.468 | 31.7% |
| 3840x2160 | 1 | start | 15.306 | 10.573 | 30.9% |
| 3840x2160 | 2 | pool | 16.052 | 10.919 | 32.0% |
| 3840x2160 | 3 | pool | 27.478 | 23.691 | 13.8% |
| 3840x2160 | 4 | pool-shadows | 24.921 | 24.459 | 1.9% |
| 3840x2160 | 5 | godrays | 18.073 | 18.049 | 0.1% |
| 3840x2160 | 6 | crowded | 23.944 | 19.184 | 19.9% |
| 3840x2160 | 7 | crowded | 24.251 | 19.919 | 17.9% |

Cases 0, 1, 2, 6 and 7 can use direct attachment reads. Cases 3, 4 and 5 retain the previous buffers. The initial matrix, off-effect controls, both run orders and raw timings are retained in the JSON report. Clock/power telemetry accompanies the initial matrix. Unaffected scenes fluctuate; no additional water/godray speedup is claimed.

The all-effects frontend fixture uses retained water/godray buffers, so it is primarily a regression control for this change:

| Resolution | Before FPS | After FPS |
|---|---:|---:|
| 1920x1080 | 132.7 | 134.6 |
| 2560x1440 | 91.7 | 93.0 |
| 3840x2160 | 48.1 | 49.0 |

## Verification and preservation

Main Release, isolated co-op and a fresh Vulkan-disabled game/menu/effects build pass. The full menu/effects gate and both prerequisite gates pass: 38 CTests, exact legacy captures, menu/pause/quit, swapchain and pending-work synchronization checks, 768 composition draws, 337 effects comparisons covering 137,715,712 pixels, and existing Linux component ASan/UBSan/leak suites. Both prerequisite gates run six fresh 2/4/16-player campaign teams, both Friendly Fire settings and packet faults: 12 teams, 88 peers, all finishing in 3,208 ticks with original assertions.

The new isolated `tests/vulkan_post_image` fixture runs every existing composition assertion in four modes: native support, missing storage-image format support, rejected combined usage and insufficient image extent. All 3,072 resident draws pass, with zero validation errors. Native mode binds the image pipeline 402 times; each fallback uses 402 additional sample copies. Its capability injections are private to the test executable. The profiler is likewise isolated from the ordinary game. Fresh main/no-Vulkan screen-effect input, image, reveal-clock and death-clock checks also pass; transitions retain their presentation behavior and pause handoff.

All 524 protected inputs, 1006 historical artifacts and 11 accepted gameplay/admission source hashes match. The CMake change only adds the second shader generation command. Before executables, source snapshots, both paired matrices, tested candidate binaries and all logs remain in `build/gpu-post-image-2026-12-23`. Earlier evidence, including the previous milestone's unexplained initial campaign timeout, is preserved without relabeling.

No physical display/LAN/listening or full-engine sanitizer claim. Unsupported-device behavior is checked by capability injection on supported hardware. No texture-quality reduction, simulation-rate change or universal FPS guarantee.

## Reproduction

Build and run `tests/vulkan_post_image` as documented in its README, and the isolated profiler with synchronization validation at odd resolutions. Rebuild main Release, isolated co-op acceptance and the fresh evidence directory's no-Vulkan targets. Place the matching before executables in that evidence directory and run `scripts/verify-gpu-effects.py --menu --evidence-dir`. Keep heavy validation serial and preserve all diagnostics.

Remaining opportunities include sprite-heavy raster work and reflection/godray cost; separate duplicate Heritage validation/activation and broader compiler-cache identity work remain outside this rendering change.
