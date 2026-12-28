# Campaign and rendering follow-up — 2026-12-25

The retained Vulkan change removes redundant compact surface writes from
GPU-resident world, sprite and surface passes. With a verified fresh reference,
local 4K crowded fixtures reduce median frame time by 14.6–24.5% depending
on effects/shadows. Quality and GBA/Software rendering are unchanged. Three
input-only original campaigns now complete; higher-difficulty acceptance remains
partial. Heavy 4K scenes still do not establish the requested universal 120 FPS.

## Rendering implementation

The original six graphics pipelines remain for CPU captures and composition.
Three additional variants disable only the RG32 compact depth/code attachment
when the completed scene stays on the GPU. Full RGBA32F surface data, including
UV anchors needed by AO, remains available. World depth, actor sorting, shadows,
backgrounds, material rules, shader code and synchronization are unchanged.
All nine owned pipelines are destroyed normally. No new image format/capability,
geometry, quality or network change is introduced. The shared backend applies
to singleplayer, deathmatch and co-op. Only one production C file changes.

The shader-specialization candidate was not retained; no isolated benefit was
established. Unconditional/gated sprite experiments and the broad attachment
candidate were also compared. Final controlled data favor the broad attachment
version, so no per-batch threshold or shader specialization is shipped. Isolated
test-only profiling now reports sprite batch counts/minimum/maximum.

## Benchmark-reference finding

The initial offscreen reference was copied from the previous audit's benchmark.
Its embedded postprocessing shaders differed from both the pre-task game binary
and fresh builds. Initial offscreen timing comparisons therefore changed both
the renderer candidate and postprocessing code; they cannot isolate this change.
Their exact-image checks still passed, but their timing attributions are not
used for the final decision. All datasets and historical reports remain intact.
This finding does not retroactively establish which earlier paired reports used
matching shaders. The native before/current comparisons here used matching shaders.

The final reference compiles the preserved pre-task renderer C/includes with
fresh generated shaders and unchanged CPU/core code. All nine shader payloads
are verified inside the rebuilt reference, pre-task game and candidates. The
three frozen binaries are copied in rotating order to one executable path before
each ordinary run. Every final RGB/depth/water hash and checked scene counter
matches. Device-mode CPU depth/water hashes are unavailable (zero); RGB checks
and independent capture fixtures supply their respective evidence.

The corrected comparison has 36 uncontended runs, three rotating orders for each
resolution/mask, 120 frames across eight scenes per run. Mask 7 is deterministic
AA/AF/AO; real-time motion blur is excluded from cross-run image oracles. GPU
telemetry, individual samples and frozen binary hashes are retained. Values are
local median milliseconds on the RTX 4060 Laptop GPU, not universal rates:

|Resolution|Mask|Scene|Fresh baseline|Retained full writes optimization|Gated sprites|Retained frame-time change|
|---|---:|---:|---:|---:|---:|---:|
|1920x1080|0|0|1.141|1.097|1.156|-3.9%|
|1920x1080|0|1|1.152|1.118|1.200|-3.0%|
|1920x1080|0|2|1.155|1.117|1.206|-3.3%|
|1920x1080|0|3|4.137|3.997|4.271|-3.4%|
|1920x1080|0|4|4.346|4.293|4.215|-1.2%|
|1920x1080|0|5|1.655|1.687|1.582|+1.9%|
|1920x1080|0|6|2.728|2.249|2.280|-17.6%|
|1920x1080|0|7|2.731|2.215|2.276|-18.9%|
|1920x1080|7|0|2.314|1.949|2.031|-15.8%|
|1920x1080|7|1|2.888|2.530|2.722|-12.4%|
|1920x1080|7|2|3.041|3.022|3.026|-0.6%|
|1920x1080|7|3|6.535|6.078|6.503|-7.0%|
|1920x1080|7|4|6.750|5.768|6.844|-14.5%|
|1920x1080|7|5|3.562|3.219|3.598|-9.6%|
|1920x1080|7|6|5.393|3.976|4.452|-26.3%|
|1920x1080|7|7|5.779|4.221|4.556|-27.0%|
|3840x2160|0|0|5.210|4.690|5.471|-10.0%|
|3840x2160|0|1|6.396|5.589|5.989|-12.6%|
|3840x2160|0|2|5.598|5.317|5.659|-5.0%|
|3840x2160|0|3|18.660|18.154|18.724|-2.7%|
|3840x2160|0|4|18.430|18.114|18.963|-1.7%|
|3840x2160|0|5|8.060|7.605|7.843|-5.6%|
|3840x2160|0|6|15.841|11.961|12.563|-24.5%|
|3840x2160|0|7|15.822|12.765|12.771|-19.3%|
|3840x2160|7|0|10.382|9.504|10.501|-8.5%|
|3840x2160|7|1|10.862|10.255|10.439|-5.6%|
|3840x2160|7|2|13.790|13.133|13.945|-4.8%|
|3840x2160|7|3|24.237|23.784|24.412|-1.9%|
|3840x2160|7|4|23.205|22.722|23.039|-2.1%|
|3840x2160|7|5|13.486|13.028|13.468|-3.4%|
|3840x2160|7|6|18.890|15.027|16.146|-20.4%|
|3840x2160|7|7|19.934|17.025|17.107|-14.6%|

Scene 0 is the initial view; 1 adds decals; 2 is a pool without reflections;
3 adds reflections; 4 adds sprite shadows; 5 is godrays; 6/7 are crowded sprites
without/with shadows. Small differences should be read alongside all samples,
not treated as guarantees across devices, power states or every map.

## Native frontend

Two alternating 600-tick runs per build/resolution retain expected health,
entity/camera state, resident composition, metadata-only readback, no full-frame
materialization and no presentation upload. These are scene draws per second,
not physical display scanout measurements:

|Resolution|Before draws/s|After draws/s|Change|
|---|---:|---:|---:|
|1920x1080|158.8|143.0|-9.9%|
|1920x1080 (warmed)|143.1|144.3|+0.8%|
|2560x1440|92.9|94.4|+1.6%|
|3840x2160|47.5|49.6|+4.3%|

The initial 1080p reference samples ranged from about 134 to 184 draws/s. That
wide spread prompted a separate control: one warmup per binary followed by
three alternating measured pairs, with GPU clocks/power/temperature telemetry.
The warmed row is the three-run mean; the other rows are the initial two-run
means. The warmed samples still vary substantially (before approximately
172/130/128, after 149/149/134 draws/s), so no precise 1080p frontend gain is
claimed. Raw samples and medians are retained in the validation JSON. All
initial samples and warmups remain archived. Neither
the initial outlier nor a warmup is silently substituted into another dataset.

Six GBA/Software before/current/no-Vulkan captures match exactly. Resize, menu
return, pause/fades and screen-effect checks pass with Vulkan synchronization
validation. The co-op frontend also passes host rules, controls, solo/range
lobbies, renderer paths, borrowed-frame checks, loaded-content matching and
checked original level transitions.

## Input-only campaign coverage

The driver retains real movement, firing, earned inventory, pickups, exits,
respawns and level carry. No health grants, actor relocation, script injection,
relaxed deadlines or weakened assertions are used. Each attempt keeps 30,000
simulation ticks and three retries after a wipe. Checked observers compare step
results every tick and digests every 60 ticks. Friendly fire is off in this matrix.
These are local checked sessions, not physical LAN playthroughs.

Optional first-level cleanup now requires a complete route before replacing the
ordinary planned input. Opening combat reuses evasion, projectile dodging and
closing-door input helpers. Map index 9 uses a 32-unit grid and ordinary jump
requests like the later maps. Planning bodies/maps are private copies. Failure
diagnostics show the nearest reachable node, remaining gap and next waypoint.

|Players|SE1 difficulty|Completed levels|Outcome|
|---:|---|---:|---|
|1|Tourist|12|Complete|
|1|Easy|12|Complete|
|1|Normal|5|30,000-tick stall on level 6|
|1|Hard|1|Team wipe on level 2|
|1|Serious|3|Team wipe on level 4|
|1|Mental|1|Team wipe on level 2|
|2|Tourist|12|Complete|
|2|Easy|1|30,000-tick stall on level 2|
|2|Normal|1|30,000-tick stall on level 2|
|2|Hard|2|30,000-tick stall on level 3|
|2|Serious|6|30,000-tick stall on level 7|
|2|Mental|2|30,000-tick stall on level 3|

The matrix completes 58 levels in aggregate and three complete campaigns. No
peer step/digest divergence was observed. Remaining deaths/stalls limit automated
coverage; they do not establish that a campaign is unwinnable or the balance fair.
Two additional boss-navigation experiments still stalled and were discarded.
The previous controlled six-difficulty/Serious/Mental transition tests remain
historical; they are not relabeled as input-only completions here.

## Validation and preservation

Main/all, fresh no-Vulkan, isolated GPU and preserved-source reference builds pass.
All 45 CTests pass. Final GPU effects/composition/pipeline checks have zero Vulkan
validation errors; 48 final exact images cover odd, small and 1080p sizes. Both
co-op frontend builds and native presentation checks pass. Command results and
campaign failures are recorded separately, including every unsuccessful experiment.

Restoring a shader with its older timestamp initially left a stale generated
header. That intermediate binary and interrupted CTest log are preserved; forced
regeneration and embedded-byte verification replace timestamp assumptions. Extra
frontend runs for discarded candidates were stopped after completed timings;
the retained version receives a fresh full run. Harness diagnostics also retain
the accidentally renamed actor_pixels field, the initial nine-versus-ten shader
count assumption, and a manifest/status filename collision. Corrected checks keep
all original comparisons and use fresh output names.

All 524 protected inputs, 1,186 before snapshots and prior historical evidence
match their hashes. Verified shader headers, every candidate and final source/
binaries are archived. Earlier draft publishers were never used; publish.py is
the authoritative publisher for this report. The dated seal.py --check is
read-only. Gameplay balance, 60 Hz simulation, projectile repairs, local audio,
static App, assets/saves and wire formats are unchanged. No physical display/LAN,
listening or full-engine sanitizer claim. Full higher-difficulty input-only
acceptance and heavier GPU work toward 120 FPS remain incomplete.
