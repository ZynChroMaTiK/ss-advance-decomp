# AO reuse and campaign follow-up - 2026-12-25

The retained Vulkan change reuses ambient-occlusion calculations when neighboring
pixels select exactly the same source coordinate. Rendering quality is unchanged
in the checked comparisons. Whole-frame performance is mixed; this is a limited
AO-stage optimization, not a general 120 FPS result. Input-only campaign coverage
reaches 61 completed levels and 3 full campaigns across twelve attempts.

## Retained rendering change

`platform/vulkan/post.comp` adds an 8x8 workgroup-local table: 64 coordinates,
64 owner indices and 64 float results (1 KiB logical shared data). Each active
lane computes the original `texelSample` coordinate. An atomic minimum chooses
one owner per bucket; full coordinate equality is required before reuse. Hash
collisions compute the original occlusion independently. Barriers separate
initialization, owner selection and result publication. Rounded-up lanes remain
in every barrier before returning, including odd dimensions. The pass selector
is uniform across the workgroup. Shared data never persists across workgroups
or frames, and all source samples remain immutable during this pass.

The texel selection and occlusion formulas, RGB packing, AA, motion blur,
capability checks and 8x8 dispatch sizes are unchanged. Both buffer and image
postprocessing modules compile from the same source. Those two shader payloads
change; the other seven match the preserved game. All Windows renderer C/includes
are byte-identical to the pre-task baseline. Buffer copies, device ownership,
inter-pass barriers, nine graphics pipelines and scheduling are unchanged.
The common Vulkan renderer serves solo, deathmatch and co-op. GBA/Software,
60 Hz simulation, audio and asset/save/wire formats are preserved.

## Experiments and measured limits

Every candidate source, executable, failed command and paired measurement remains
under `build/campaign-render-round2-2026-12-25`.

- Compact attachment clear/store suppression passed images but produced mixed
  heavy-scene results in 32 ordinary runs; discarded.
- Direct postprocessing output reuse passed image/capability checks but severely
  slowed the 4K godray case with both global and scoped dependencies. Even its
  ray-gated form regressed. All three variants are discarded; the cause of that
  regression is not established. No frame-copy removal is shipped here.
- The larger 128-lane AO cache and invalid-depth filtering passed 96 images but
  increased several 1080p frame times, including AA-only cases. It is discarded
  in favor of the narrower 64-lane change.

The retained cache uses 24 ordinary benchmark runs: three alternating before/after
pairs for each resolution and mask, 120 frames across eight scenes. All variants
run from one executable path; no builds or campaign checks overlap these pairs.
Final pixel/depth/water hashes and scene counters match. Frozen input hashes
are verified against archived executables, since the working path was rebuilt
between experiments. Native presentation pairs are separate measurements.

Local median frame times on the RTX 4060 Laptop GPU follow. Mask 1 is AA-only;
mask 7 is deterministic AA/AF/AO. Both improvements and regressions are included.

|Resolution|Mask|Scene|Before ms|After ms|Change|
|---|---:|---:|---:|---:|---:|
|1920x1080|1|0|1.197|1.250|+4.4%|
|1920x1080|1|1|1.283|1.333|+3.9%|
|1920x1080|1|2|1.807|1.469|-18.7%|
|1920x1080|1|3|4.205|3.960|-5.8%|
|1920x1080|1|4|4.356|4.265|-2.1%|
|1920x1080|1|5|2.056|1.881|-8.5%|
|1920x1080|1|6|3.501|3.059|-12.6%|
|1920x1080|1|7|3.556|3.294|-7.4%|
|1920x1080|7|0|2.533|2.640|+4.2%|
|1920x1080|7|1|2.959|2.774|-6.3%|
|1920x1080|7|2|3.212|3.379|+5.2%|
|1920x1080|7|3|7.164|6.863|-4.2%|
|1920x1080|7|4|7.547|7.616|+0.9%|
|1920x1080|7|5|3.906|4.189|+7.2%|
|1920x1080|7|6|4.769|4.993|+4.7%|
|1920x1080|7|7|5.598|4.818|-13.9%|
|3840x2160|1|0|6.272|6.027|-3.9%|
|3840x2160|1|1|7.172|7.130|-0.6%|
|3840x2160|1|2|7.266|7.065|-2.8%|
|3840x2160|1|3|19.212|17.929|-6.7%|
|3840x2160|1|4|18.695|18.304|-2.1%|
|3840x2160|1|5|8.921|9.397|+5.3%|
|3840x2160|1|6|14.432|14.153|-1.9%|
|3840x2160|1|7|14.966|15.088|+0.8%|
|3840x2160|7|0|9.983|9.836|-1.5%|
|3840x2160|7|1|9.928|10.655|+7.3%|
|3840x2160|7|2|13.094|10.940|-16.5%|
|3840x2160|7|3|23.608|22.447|-4.9%|
|3840x2160|7|4|22.791|22.800|+0.0%|
|3840x2160|7|5|12.906|13.292|+3.0%|
|3840x2160|7|6|15.519|15.082|-2.8%|
|3840x2160|7|7|16.857|16.569|-1.7%|

Scenes: 0 initial view, 1 decals, 2 pool, 3 reflections, 4 reflections/shadows,
5 godrays, 6 crowded sprites, 7 crowded sprites/shadows. Read these medians with
the raw paired samples; small changes and outliers are not universal gains.
Instrumented four-frame AO samples also show reduced AO-stage time, but are
diagnostic measurements from different times, not paired whole-game FPS evidence;
see `ao-stage-diagnostic.json`. Real-time motion blur
is checked by effect fixtures rather than cross-run deterministic image hashes.

Native game presentation uses two alternating 600-tick pairs per resolution.
Values below are scene draws per elapsed second, not a universal display FPS:

|Resolution|Before samples|After samples|
|---|---|---|
|1920x1080|177.52, 138.97|149.19, 146.22|
|3840x2160|50.19, 50.28|50.25, 50.12|

The checked native frames retain health 82, 20 entities and pitch -5440;
resident draws, fixed metadata readback, deferred submissions/presentation and
overlapping preparation assertions pass. No extra image materialization or
presentation upload is introduced. Retention decision: Retain the narrower exact-coordinate AO cache for reduced repeated AO calculations and lower measured AO-stage time. Whole-frame results are mixed: native 4K is unchanged near 50 draws/sec; native 1080p before samples (177.52, 138.97) span the after samples (149.19, 146.22), so these pairs do not establish an overall gain. Keep all samples and make no universal FPS claim.

## Input-only campaign coverage

Only the test driver's inputs change. A local 64-unit jump request can leave a
recess in the first boss arena, but only after the real boss exit has appeared.
Ordinary combat inputs, weapon selection, early-map navigation, the walking
graph and periodic jump policy are preserved. There are no health grants,
relocations, gameplay changes or relaxed assertions.

The frozen driver retains 30,000 ticks per attempt, three wipe retries, real
earned inventory/pickups/combat/respawns/exits and level carry. Two-player observers
compare step results each tick and digests every 60 ticks. Friendly fire is off.
These are checked local sessions, not physical LAN playthroughs. All twelve
final attempts run fresh. The three previously complete cases run first and
must remain complete before proceeding with the remaining cases.

|Players|SE1 difficulty|Previously completed|Now completed|Outcome|
|---:|---|---:|---:|---|
|1|Tourist|12|12|Complete|
|1|Easy|12|12|Complete|
|1|Normal|5|8|Wipe after retries on level 9|
|1|Hard|1|1|Wipe after retries on level 2|
|1|Serious|3|3|Wipe after retries on level 4|
|1|Mental|1|1|Wipe after retries on level 2|
|2|Tourist|12|12|Complete|
|2|Easy|1|1|30,000-tick stall on level 2|
|2|Normal|1|1|30,000-tick stall on level 2|
|2|Hard|2|2|30,000-tick stall on level 3|
|2|Serious|6|6|30,000-tick stall on level 7|
|2|Mental|2|2|30,000-tick stall on level 3|

The rejected melee/corner-only probe completed ten two-player Easy levels before
stalling on level eleven. Its broader jump variant completed eight solo Normal
levels, but the complete matrix exposed a regression in two-player Tourist:
only one completed level instead of twelve. Two-player Easy completed five levels
instead of the intermediate probe's ten. Those sources, executables and all
twelve bounded results remain archived; those broader changes are not shipped.
The narrower final candidate restores the previous weapon/early-map decisions
and permits the boss recovery jump only after the exit appears. The final table
above is authoritative. Bot stalls/deaths do not establish that a map is
unwinnable or that subjective balance is acceptable. Historical controlled
Serious/Mental unlock tests remain separate.

The retained exit-only change preserves the three earlier full completions and
takes solo Normal from five to eight completed levels. Its level-nine wipe after
all retries is preserved; this is not full higher-difficulty acceptance.

## Validation and preservation

Main/all, fresh no-Vulkan and isolated GPU builds pass, along with all 45 CTests
and both full co-op frontend suites. The retained shader passes 96 exact image
comparisons across 321x217, 640x359 and 1920x1080, masks 0/1/4/7 and eight scenes.
Four post-image capability modes exercise 3,072 resident draws. Effects,
composition, pipeline, resize, menu return, pause/fades and effect clocks pass
with Vulkan validation/synchronization checks. Six GBA/Software captures match
before/current/no-Vulkan exactly. These checks are not physical-display or
listening tests, and no full-engine sanitizer claim is made.

All 524 protected inputs, 1186 before snapshots and
15855 historical files match preserved hashes. Restored shader
timestamps were refreshed before rebuilding, and embedded payloads are verified
against both final binaries and archived candidates. The initial AO compile used
the reserved GLSL word `active`; its failure and source remain archived. The
AO64 timing runner inherited the console phrase "identical embedded shaders";
that wording is inaccurate: two post modules intentionally change and seven
match. `ao-shaders.json` and this validation record establish the actual scope.
Other build/link/launcher diagnostics and all rejected candidates remain intact.

The new seal records sources, binaries and evidence; `seal.py --check` is read-only.
Full higher-difficulty input-only acceptance, subjective balance assessment and
further heavy-scene rendering work remain pending.
