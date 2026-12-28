# Sparse HUD composition and campaign follow-up - 2026-12-25

Vulkan skips resident RGB reads/writes for empty HUD tiles when no global shadow
or fade operation is active. Checked images remain exact. Whole-frame gains are
scene/effect dependent; this does not establish universal 120 FPS. The melee-only bot candidate regressed two-player Serious (six to five completed levels) and is rejected; the verified driver is restored.

## Rendering change and synchronization

The original 32-pixel overlay bins and 8x8 dispatch stay. Each invocation first
reads its current bin range; an empty bin returns before touching RGB only when
shadows and fade are both disabled. Nonempty bins, shadow passes, fades, odd-size
bounds and the special shadow-only list sentinel keep their original behavior.
No palette, blending, rounding, sorting, postprocessing, HUD placement or quality
changes. The full resident image is populated from the current scene before this
pass; skipped pixels never retain an earlier frame's content.

The final barrier includes both compute shader writes and preceding transfer
writes before the buffer-to-image transfer/readback. Stage masks already covered
both producers. This directly covers pixels modified by the shader and pixels
left as transferred. Vulkan defines access scopes using both stage and access
masks; see the [Vulkan synchronization specification](https://docs.vulkan.org/spec/latest/chapters/synchronization.html).
No copy, dispatch, descriptor, allocation, ownership or scheduling change is added.
Only `ssa_compose_comp.h` changes; eight other embedded modules match the baseline,
including the accepted AO cache. Nine graphics pipelines remain unchanged.
The common Vulkan renderer serves solo, deathmatch and co-op; GBA/Software stay.

## Local measurements

Twenty-four ordinary uninstrumented runs use three rotating pairs for each
resolution/mask, 120 frames and eight scenes per run. Both binaries run from one
executable path; no builds or campaign tests overlap the timing pairs. Frozen
input hashes, telemetry, raw samples, pixel/depth/water hashes and scene counters
are retained. Mask 0 disables AA/AF/AO; mask 7 enables deterministic AA/AF/AO.
Scene-specific decals, water, reflections, godrays and shadows keep each scene's
original configuration in both masks.
Real-time motion blur is tested separately by the existing effect fixtures.

RTX 4060 Laptop GPU local median frame times, including regressions:

|Resolution|Mask|Scene|Before ms|After ms|Change|
|---|---:|---:|---:|---:|---:|
|1920x1080|0|0|0.931|0.914|-1.8%|
|1920x1080|0|1|0.982|0.945|-3.8%|
|1920x1080|0|2|0.980|0.974|-0.6%|
|1920x1080|0|3|3.188|3.239|+1.6%|
|1920x1080|0|4|3.341|3.282|-1.8%|
|1920x1080|0|5|1.309|1.421|+8.6%|
|1920x1080|0|6|2.084|2.059|-1.2%|
|1920x1080|0|7|2.048|2.047|-0.0%|
|1920x1080|7|0|1.688|1.667|-1.2%|
|1920x1080|7|1|1.777|1.737|-2.3%|
|1920x1080|7|2|1.925|1.913|-0.6%|
|1920x1080|7|3|3.862|3.954|+2.4%|
|1920x1080|7|4|3.975|4.016|+1.0%|
|1920x1080|7|5|2.341|2.350|+0.4%|
|1920x1080|7|6|2.597|2.579|-0.7%|
|1920x1080|7|7|3.011|2.710|-10.0%|
|3840x2160|0|0|4.071|3.089|-24.1%|
|3840x2160|0|1|5.516|3.446|-37.5%|
|3840x2160|0|2|5.369|4.395|-18.1%|
|3840x2160|0|3|19.279|20.443|+6.0%|
|3840x2160|0|4|19.760|18.014|-8.8%|
|3840x2160|0|5|10.002|8.942|-10.6%|
|3840x2160|0|6|11.661|11.885|+1.9%|
|3840x2160|0|7|11.434|11.825|+3.4%|
|3840x2160|7|0|8.931|8.861|-0.8%|
|3840x2160|7|1|9.592|9.431|-1.7%|
|3840x2160|7|2|10.191|10.417|+2.2%|
|3840x2160|7|3|23.268|22.738|-2.3%|
|3840x2160|7|4|22.897|23.251|+1.5%|
|3840x2160|7|5|12.932|12.362|-4.4%|
|3840x2160|7|6|14.986|14.537|-3.0%|
|3840x2160|7|7|14.939|15.001|+0.4%|

Scenes: 0 initial view, 1 decals, 2 pool, 3 reflections, 4 reflections/shadows,
5 godrays, 6 crowded sprites, 7 crowded sprites/shadows. Read the small changes
and outliers with all raw samples; the mask-0 simple-view gains do not imply
the same benefit with every effect enabled or in every crowded/reflection scene.

Native presentation uses two alternating 600-tick pairs per resolution. These
are scene draws per elapsed second, not a universal physical display FPS:

|Resolution|Before samples|After samples|
|---|---|---|
|1920x1080|208.90, 178.85|209.71, 198.14|
|3840x2160|59.19, 57.62|59.53, 58.14|

Native checks retain health 82, 20 entities, pitch -5440, resident scene draws,
fixed metadata readback, deferred submissions/presentation and overlapping
preparation. They add no materialization or presentation upload. Decision:
Retain sparse composition: exact images and both native frontends pass, with no observed native presentation regression in the paired samples. Three simpler 4K scenes with AA/AF/AO disabled reduce median frame time by 18.1-37.5%; other scenes/settings remain mixed. Native 4K remains about 58-60 draws/sec. Reject the melee-only driver because two-player Serious regressed from six to five completed levels; restore the verified driver without relaxing the selection assertion.

## Campaign driver

The isolated candidate removed only two early-level gates: selecting an
owned melee weapon when the pistol is absent, and approaching to melee range
when melee is the only weapon owned. The prior routing and exit-only jump stayed
unchanged. Its two-player Easy probe improved from one to ten completed levels,
and Tourist still completed all twelve. The full comparison then exposed a
two-player Serious regression from six completed levels to five.

The candidate is rejected. `select-final.py` retains its no-regression assertion;
the failed selection log is preserved. The input helper is restored byte-for-byte
and both main and isolated campaign checkers are rebuilt. No candidate driver
change remains in the working source, and no game balance was altered.

The following table records the REJECTED candidate, not accepted new coverage.
Ten attempts ran fresh and the two exact initial probes were reused, with the
same executable/commands. All 30,000-tick bounds, three retries, real inventory,
combat, respawns, exits, carry and per-tick/60-tick peer assertions remained.

|Players|SE1 difficulty|Previous driver|Rejected candidate|Candidate outcome|
|---:|---|---:|---:|---|
|1|Tourist|12|12|Complete|
|1|Easy|12|12|Complete|
|1|Normal|8|8|Wipe after retries on level 9|
|1|Hard|1|1|Wipe after retries on level 2|
|1|Serious|3|3|Wipe after retries on level 4|
|1|Mental|1|1|Wipe after retries on level 2|
|2|Tourist|12|12|Complete|
|2|Easy|1|10|30,000-tick stall on level 11|
|2|Normal|1|4|30,000-tick stall on level 5|
|2|Hard|2|7|Wipe after retries on level 8|
|2|Serious|6|5|30,000-tick stall on level 6|
|2|Mental|2|7|Wipe after retries on level 8|

Serious's level-six stall ends with the boss still alive (19 health), no exit
pickup, and both players alive. The driver changed the route of the encounter;
this does not prove the map is unwinnable. The complete diagnostic remains in
`campaign-matrix/p2-d4.err`. The previous accepted driver retains its historical
61 level completions and three full runs; those are not claimed as fresh
playthroughs after restoration. Further driver/navigation work remains pending.

## Validation and preservation

Main/all, fresh no-Vulkan and isolated builds pass; all 45 CTests and both full
co-op frontends pass. GPU comparison covers 96 exact images at 321x217, 640x359
and 1920x1080, masks 0/1/4/7 and eight scenes. Four capability modes exercise
3,072 resident draws. Existing composition tests include empty OAM and changing
overlays; effects, borrowed frame ownership, resize, repeated presentation,
menu return, pause/fades and effect clocks pass with validation/synchronization
checks. Six GBA/Software captures match before/current/no-Vulkan exactly.

All 524 protected inputs, 1186 before snapshots and
18179 historical files match their preserved hashes. The initial inline
runner-generation quoting failure is recorded; it made no file changes. Every
probe, failed outcome and before artifact stays in the dated evidence directory.
Source/binary/evidence hashes are sealed; `seal.py --check` verifies read-only.

Keep 60 Hz simulation, original weapon/projectile repairs, local audio, static
App and asset/save/wire formats. No physical display/LAN/listening or full-engine
sanitizer claim. Full higher-difficulty input-only acceptance, subjective balance
assessment and further heavy-scene GPU optimization remain pending.
