# Campaign recovery and reflection audit — 2026-12-26

Retain the input-only recovery driver: 76 completed levels and 3 complete campaigns across twelve bounded attempts, with no loss of earlier coverage. The optional Vulkan reflection-pipeline experiment is rejected.
Every production source and the installed game executable match this turn's
baseline. This turn does not deliver a new gameplay or FPS change.

## Test-driver decisions

The candidate selects its owned melee weapon when the pistol is absent, and
uses melee approach distance when the selected attack is melee. Owning an empty
gun no longer implies an available ranged attack. After ten seconds without a
score/pickup change, the first boss arena can request the existing local
64-unit recovery jump. It still checks the copied collision body, blocking
line, floor rise and ceiling. The walking graph and other maps' jump policy
stay unchanged; the prior exit-time recovery remains available. Team-following
calls do not enable this extra recovery.

These are ordinary input decisions in tests only. No grants, relocations,
script injection, enemy-stat edits, relaxed tick limits, retries or peer
assertions. Each attempt keeps 30,000 ticks and three wipe retries, earned
inventory, pickups, combat, respawns, exits and level carry. Two-player sessions
compare step results every tick and digests every 60 ticks. Friendly fire is
off; these are local checked sessions, not physical LAN playthroughs.

The initial availability-only candidate completed 12 Tourist, 8 Easy and 5
Serious levels with two players. Serious regressed from six, so that candidate
was rejected. Adding the narrowly triggered step recovery completed seven
Serious levels, then exhausted retries on level eight. That frozen executable
is used for the final gate; its Serious probe is reused verbatim and every
other attempted case is fresh. The gate stops immediately on any regression.

|Players|Difficulty|Accepted baseline|Candidate completed|Outcome|
|---:|---|---:|---:|---|
|1|Tourist|12|12|Complete|
|1|Easy|12|12|Complete|
|1|Normal|8|8|Wipe after three retries on level 9|
|1|Hard|1|1|Wipe after three retries on level 2|
|1|Serious|3|3|Wipe after three retries on level 4|
|1|Mental|1|1|Wipe after three retries on level 2|
|2|Tourist|12|12|Complete|
|2|Easy|1|8|30,000-tick stall on level 9|
|2|Normal|1|6|30,000-tick stall on level 7|
|2|Hard|2|3|30,000-tick stall on level 4|
|2|Serious|6|7|Wipe after three retries on level 8|
|2|Mental|2|3|30,000-tick stall on level 4|

Selection: Retain the input-only recovery driver: 76 completed levels and 3 complete campaigns across twelve bounded attempts, with no loss of earlier coverage. Regression details: `[]`.
Stalls and wipes remain evidence of the driver's limits, not proof that human
players cannot complete a map or that difficulty values should be weakened.

## Rejected reflection optimization

Three optional graphics pipelines suppressed full surface-metadata attachment
writes only for device water-reflection views without godrays. Those views read
retained main-view samples and reflected RGB; godrays and all main/capture paths
kept their original sample writes. All original nine pipelines, shaders, draw
order, clears, copies, image ownership and synchronization were preserved.
Missing optional pipelines fell back to the existing resident variants.

The initial candidate passed 96 exact images at 321x217, 640x359 and 1920x1080
with masks 0/1/4/7, four post-image capability modes (3,072 draws), 768 composition
draws, 337 effect draws and 96 presentation-pipeline draws with synchronization
validation. After adding fallback handling, the effect/composition/pipeline
checks passed again. Eighty further image comparisons exercised all optional
pipelines, each missing independently, and all three missing. Diagnostic draw
assertions restricted the new pipelines to reflection-only views without
godrays. All nine shader payloads are unchanged. The first diagnostic binary's
sprite counter assumed nine pipelines; its replacement counts all actor
variants correctly. Initial evidence is preserved, not used as final counters.

Twenty-four ordinary, uninstrumented timing runs use three alternating pairs
per resolution/mask, 120 frames and eight scenes, from one executable path.
No campaign tests or builds run during these measurements. Image/depth/water
hashes and pass counters match. Mask 0 disables AA/AF/AO; mask 7 enables them.
Each scene retains its own water, reflection, shadow and godray configuration.

|Resolution|Mask|Scene|Before ms|Candidate ms|Change|
|---|---:|---:|---:|---:|---:|
|1920x1080|0|0|1.429|1.506|+5.4%|
|1920x1080|0|1|1.531|1.585|+3.5%|
|1920x1080|0|2|1.589|1.633|+2.8%|
|1920x1080|0|3|4.437|4.952|+11.6%|
|1920x1080|0|4|5.096|4.956|-2.7%|
|1920x1080|0|5|2.565|2.419|-5.7%|
|1920x1080|0|6|3.687|3.504|-5.0%|
|1920x1080|0|7|3.943|3.927|-0.4%|
|1920x1080|7|0|3.079|2.921|-5.1%|
|1920x1080|7|1|3.260|2.937|-9.9%|
|1920x1080|7|2|3.286|3.267|-0.6%|
|1920x1080|7|3|7.440|7.244|-2.6%|
|1920x1080|7|4|7.849|6.967|-11.2%|
|1920x1080|7|5|3.904|4.292|+9.9%|
|1920x1080|7|6|4.542|4.814|+6.0%|
|1920x1080|7|7|4.607|4.457|-3.3%|
|3840x2160|0|0|5.788|5.927|+2.4%|
|3840x2160|0|1|6.010|5.576|-7.2%|
|3840x2160|0|2|5.693|5.675|-0.3%|
|3840x2160|0|3|18.639|17.885|-4.0%|
|3840x2160|0|4|18.491|18.581|+0.5%|
|3840x2160|0|5|8.643|7.590|-12.2%|
|3840x2160|0|6|13.904|13.203|-5.0%|
|3840x2160|0|7|13.186|12.801|-2.9%|
|3840x2160|7|0|10.477|10.583|+1.0%|
|3840x2160|7|1|10.672|11.021|+3.3%|
|3840x2160|7|2|11.902|12.673|+6.5%|
|3840x2160|7|3|22.887|23.042|+0.7%|
|3840x2160|7|4|23.109|23.349|+1.0%|
|3840x2160|7|5|13.899|13.758|-1.0%|
|3840x2160|7|6|16.400|16.669|+1.6%|
|3840x2160|7|7|17.587|17.043|-3.1%|

Scenes 3 and 4 are the reflection cases. At 4K with mask 7 their median frame
times change by +0.7% and +1.0%, offering no convincing improvement. Other
results are mixed. The additional pipelines are therefore removed, along with
their diagnostic changes. This does not establish a new native presentation
rate or universal 120 FPS. The prior sparse composition, AO reuse and nine
graphics pipelines remain byte-identical. The inherited measurement script's
last console line incorrectly says one compose shader changed; the archived
shader manifest, payload checks and this report correctly record zero changes.
`measure-executed.py` preserves the executed runner; `measure.py` now uses the
correct wording for future runs. The original timing log is untouched.

The source audit identifies a larger remaining transfer: `water_commands()`
copies the complete main-view RGBA32F sample attachment into `main_samples`
before reflected views reuse the attachments. Water, resumed godrays and
postprocessing then consume those retained samples. A separate future candidate
is retaining a main-view image across reflection draws, with image consumers,
explicit ownership/barriers and the existing buffer fallback. That would require
its own capability, allocation, capture and timing checks; it is not implemented
or validated here. It is distinct from the previously rejected post-output-copy
reuse experiments, which remain rejected.

## Final validation and preservation

The selected campaign checker builds in the main and isolated trees. Existing
Release CTests pass. Production source and game-executable hash checks confirm
that GBA, Software, Vulkan, menus, 60 Hz gameplay, projectile/muzzle/fuse fixes,
local audio, static App and save/wire formats retain the pre-turn implementation.
No fresh no-Vulkan game build or physical display/LAN/listening/full-engine
sanitizer claim is made for this test-only change.

All 524 protected inputs, 1186 before snapshots and
19739 historical files match. Initial, rejected and final candidates,
failures, raw logs and timings remain in `build/campaign-recovery-2026-12-26`.
The new `seal.py --check` is read-only. Higher-difficulty full-campaign acceptance,
subjective boss/late-level balance playtesting and a convincing further native
4K rendering optimization remain pending.
