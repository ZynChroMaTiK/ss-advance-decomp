# HUD rendering costs and CPU-frame cache — 2026-12-23

Profiling identified native HUD composition as the useful CPU target. Settled original HUD layers cost substantially more than map geometry signatures; the one-tick startup benchmark understated the HUD work because most HUD groups were not yet visible. Geometry byte signatures and display validation rules remain unchanged.

The settled original start-scene fixture has five nonempty HUD layers: ten native 240×160 compositions per PC draw, using a black/white pair for each opaque mask. A CPU-frame cache hit avoids those repeated compositions while retaining the same output runs. Resident Vulkan composition deliberately keeps its previous native HUD path.

For CPU-composed frames, the PC renderer now owns a bounded cache of native opaque HUD runs. Reuse requires exact display-register, 256-color palette, 32 KiB physical sprite-tile, health/armor and full OAM byte equality. Hidden OAM entries, affine words and metadata are included. Pointer identity, simulation tick and observer identity are not admission shortcuts. Changed common inputs invalidate every layer; an OAM change rebuilds its layer through both existing black/white native compositions. Only successful compositions are admitted. Allocation failure renders the original a/b output normally. The renderer frees the cache with its other owned storage. `SSA_PC_FRAME_COMPOSING` bypasses the cache, preserving the resident Vulkan path's existing CPU/GPU overlap.

There are at most seven layers, each bounded to 38,400 runs (six bytes per run on the tested builds), plus the common snapshots. Storage is independent of output resolution and remains below 1.6 MiB at maximum fragmentation. Placement, weapon bobbing and fractional pixel coverage are recomputed each draw. Explicitly empty OAM still suppresses all gameplay sprite layers. Classic backing/art blending and crosshair behavior remain unchanged. Software and Vulkan CPU-output/capture paths can reuse the cache; GBA/Original retains its native compositor.

Misses still perform native composition and build the run list, adding cache-maintenance work. The main benefit is avoiding repeated work between input changes, particularly when presentation runs faster than simulation. This does not reduce scene shader work or GPU transfers.

Controlled native original HUD, start scene (median of three uninstrumented pairs):

| Workload | Before | After |
|---|---:|---:|
| Vulkan 1920×1080 — repeated simulation state | 1.750 ms (571.4 FPS) | 1.929 ms (518.4 FPS) |
| Vulkan 2560×1440 — repeated simulation state | 3.391 ms (294.9 FPS) | 3.264 ms (306.4 FPS) |
| Vulkan 3840×2160 — repeated simulation state | 7.387 ms (135.4 FPS) | 6.645 ms (150.5 FPS) |
| Vulkan 1920×1080 — one gameplay tick per two draws | 2.302 ms (434.4 FPS) | 2.324 ms (430.3 FPS) |
| Software 641×359 — repeated simulation state | 4.871 ms (205.3 FPS) | 2.566 ms (389.7 FPS) |
| Software 641×359 — one gameplay tick per two draws | 4.048 ms (247.0 FPS) | 3.129 ms (319.6 FPS) |

In a separate instrumented 641×359 Software settled original-HUD sample, native HUD CPU work changed from 1.404 to 0.152 ms per draw. Geometry signatures were 0.038 ms before this cache and remain unchanged in production. These component timings are distinct from complete frame throughput.

Full scene/case/repetition data, both HUD styles, active-tick samples and AA/AF/AO pairs are retained in `performance-summary-final.json`.

The resident-cache prototype reduced original HUD CPU work from 1.431 to 0.090 ms in one settled 1080p sample, but complete-frame Vulkan results were mixed. A longer five-pair 4K water/shadow check still had a higher optimized median (21.794 to 22.406 ms). The final implementation therefore bypasses caching for resident Vulkan frames. The prototype source, executables, initial functional gate, timing pairs and longer confirmation remain in the dated evidence, including `resident-candidate`. Those candidate CPU savings are not claimed for the installed resident Vulkan path. The table reports the final narrowed implementation, with fresh verification.

The benchmark uses the local RTX 4060 Laptop GPU, three alternating uninstrumented before/after pairs per performance configuration, and no Vulkan validation or concurrent project builds/tests in the performance window. It advances 120 neutral simulation ticks before sampling. Frozen cases measure repeated-render reuse; the step2 cases advance gameplay every two draws only in the first two scenes. Scene batch means include the final GPU drain. CPU component percentiles are not GPU-completed frame percentiles. Timers are nested and must not be summed; the display-validation counter also includes native simulation-step composition in active-tick samples. These are offscreen renderer measurements, not frontend presentation or physical scanout results.

The preliminary mask-15 sweep exposed a measurement caveat: bit 8 enables motion blur, whose exposure depends on real elapsed time in `vulkan_post.inc`. Repeated unchanged executables differ in those final images. All original logs, the deliberately interrupted extended sweep and its incomplete run remain. Completed non-temporal baseline pairs are checked separately; fresh performance pairs use masks 0 and 7 and require exact pixel/depth/water hashes plus identical pass/transfer counts. No temporal-image mismatch was accepted as exact equivalence. The first isolated build wrapper also requested a target from the wrong project level after successfully building the probe suite; its error log and the corrected successful build remain.

Validation:

- Main Release, isolated profiling/reference/fallback builds, isolated co-op acceptance and a fresh `SSA_VULKAN=OFF` build pass.
- 41 current Release CTests pass. The new cache component passes 1,097,975 checks on Windows, without Vulkan, and under Linux ASan/UBSan/leak checking. It reconstructs exact masks/runs, exercises native palette ramps and affine/wrapped sprites, checks every shared-input/OAM byte, and covers maximum fragmentation, empty art and failed allocations/retry.
- Cache/reference/forced-fallback image matrices cover both HUD styles, Software, Vulkan CPU captures and resident-device output, fractional output sizes and intervening gameplay steps. AA/AF/AO checks also retain exact images and pass/transfer counts. Vulkan synchronization validation reports no errors.
- Before/main/no-Vulkan frontend captures match in all four renderer/resolution cases (11 files). Existing menu, co-op ownership, pause/fade input/image/clock, GPU composition/effects/pipeline, automap, classic HUD/NETRICSA and death/retry checks pass. Their predicates and historical evidence remain unchanged.
- Six fresh 2/4/16-player campaign teams, both friendly-fire settings and the original packet faults, complete in 3,208 ticks with matching peers. Combat, inventory, respawn, retry/advance/completion and time-limit assertions remain intact.

Only `src/pc_renderer.c`, `src/pc_scene.c` and `include/ssa/pc_renderer.h` changed among existing production sources; `src/pc_hud_cache.h` is new. CMake adds the portable regression. All 1267 unchanged baseline entries, 524 protected inputs and 758 prior archived evidence files verify.

The measured work does not change the 60 Hz simulation, presentation deadlines, projectile collision/muzzle/cadence/fuse repairs, static `App`, audio cleanup ownership, assets, saves or wire formats. Heavy GPU-bound scenes still need separate optimization. No universal 120 FPS, physical-display/LAN, listening or full-engine sanitizer claim is made. Broader transition-state grouping remains separate.

Evidence and rerun helpers are in `build/renderer-costs-2026-12-23`. Run `seal.py --check` to verify sealed files without rewriting. The normal CTest target includes `pc_hud_cache`; `sanitize.sh` exercises the portable component. Profiling is generated into isolated source copies by `generate-probe.py`, never into the installed game.
