# Legacy route acceptance repair

The stalled level-zero bot selected optional health/ammunition pickups using
distance alone. At the failing position, it selected the health item at
`(2112,-128)`. The nearest reachable grid node was `(2880,-960)`; the planner's
remaining Manhattan gap was 1,600 units. Adjacent moves toward the item met a
256-unit floor rise. Although the search explored 1,478 nodes, it could not
approach that pickup from the current region.

When the player was near the grid node, the partial route returned no further
waypoint and the input driver walked directly toward the pickup. On the next
replan, the driver steered back to the grid node. The trace repeats this cycle
every eight ticks. Both preserved before executables fail to complete within
10,000 ticks, with identical score 24,000, health 68 and five pickups. The audio
run has zero audio errors. Reproduction and temporary diagnostic traces are
retained under `build/route-acceptance-2026-12-20`; diagnostic code was removed.

The fixture now asks its existing planner whether it can approach each optional
pickup before selecting it. Inaccessible candidates are skipped. This changes
only the test driver's input decisions. The shared route planner, combat choices,
gameplay, weapons, physics and simulation are unchanged. The bot still uses normal
PC input and detached planning data; it never grants health/ammunition or edits
live bodies, controllers, scripts or damage.

All original completion assertions remain. The fixture additionally requires at
least one unreachable-pickup rejection, ensuring this regression is exercised.
Its 4,757 recorded rejections are repeated candidate checks, not unique items.
The 10,000-tick limit is unchanged.

## Fresh validation

Windows Release runs all finish with the same gameplay result:

| Route | Result |
| --- | --- |
| Quiet native | Completion at tick 5,310; score 24,000; health 100; six pickups; all 19 spawned enemies resolved; no open groups |
| Native audio | Identical completion; 4,248,000 mixed frames; one completion-music transition; no audio errors, clipped samples or recycled voices |
| Software PC rendering | Identical completion; 88 normal and 88 pitched 1280×720 frames; no render failures |
| Windows profile hook | Identical completion; 37 disk checks; actual completion saved and next level unlocked in the supplied test profile |

The quiet, audio and software-PC routes also pass on Linux with ASan, UBSan and
leak checking. All JSON outcomes, including audio counters, match MSVC exactly.
The sanitizer build uses the same compiler-only portability adjustments as the
earlier native co-op music replay: forced `limits.h`, selected existing warning
downgrades, and the missing room-preview prototype for `runtime_mod.c`. No
sanitizer finding is suppressed and no production source is patched. This covers
the executed level-zero route and sampled software rendering, not every engine
path, Windows device or Vulkan operation.

The four routes are now registered in the normal focused CTest suite. All 36
focused tests pass. `verify-audio-cleanup.py` now requires successful route
completion; it no longer accepts matching quiet/audio failures as a known issue.
Historical failure reports remain intact.

The final report verifies 442 source/binary/input entries, all 424 production
source/header/shader files from the before manifest, and an unchanged main game
executable. All 467 pre-existing validation reports retain their original hashes.
No new performance measurement or game build is claimed. GBA/Original, Software,
Vulkan, the fixed 60 Hz clock, detached interpolation, weapon/muzzle/fuse repairs,
static App, ROM, packs, saves, palette, exclusions and wire formats are unchanged.

To reproduce, build these main Windows Release targets:
`ssa_native_playability_check`, `ssa_native_audio_playability_check`,
`ssa_native_pc_playability_check`, and `ssa_native_profile_disk_check`.
Run `python3 tests/test_route_acceptance.py` on Linux/WSL, then
`python scripts/verify-route-acceptance.py` on Windows. The latter verifies both
preserved before executables fail, compares all fresh Windows/Linux results,
runs CTest and writes `analysis/route-acceptance-validation.json`. Keep the dated
directory, before manifest, executables, traces and historical reports.

## Separate older co-op audit

A read-only replay of the old co-op log validator still fails. Its first team
records `KILLS` ammunition counts of 98 and 97, whereas the current validator
requires a positive count below 25. This is the pre-existing combat-evidence
mismatch, separate from the route bot repaired here. The validator and old logs
were not changed, and the full transitive audit was not claimed to pass.

Refreshing the older co-op evidence chain and further heavy-scene rendering
optimization remain open. The fresh co-op and rendering runs from the preceding
audio-cleanup milestone are historical evidence, not new runs in this change.
