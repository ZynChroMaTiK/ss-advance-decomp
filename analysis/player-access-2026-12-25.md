# Shared native player access (2026-12-25)

Implementation and functional validation complete. Evidence: `build/player-access-2026-12-25`; machine-readable results: `analysis/player-access-validation.json`.

The remaining player-access refactor now uses `src/native_player_access.h` for five typed mappings: runtime, gameplay, weapon runtime, alternate weapons and animation. Each has mutable and const variants. The observer's canonical slot selects the existing dedicated local member; other slots index the existing remote array directly. Remote slots are never packed around the observer.

Fifteen existing production files change, plus the new private header. Twelve file-local wrappers and repeated inline selections are replaced in native gameplay/alternate weapons/audio, co-op world construction/movement/lifecycle/respawn/carry/weapons, damage and projectile validation, audio event observation, and arena/co-op state serialization. The latter only select the same existing fields; their algorithms, field order and output formats are untouched.

These are internal accessors for validated slots. They preserve existing caller checks and support partial initialization and teardown. They do not add loaded-world requirements, allocate, cache, select an observer, mutate gameplay, cast away const or return retained handles. Full-roster validation still precedes mutations. Observer-local audio/render ownership, borrowed co-op scenes, projectile repairs, 60 Hz simulation and all three renderers remain unchanged. No public API, data structure, save, asset or wire format changes.

Runtime binding tables retain their independent identities and validation against the selected storage. The final scan of `src`, `platform` and `include` finds references to the five remote-state arrays only in the private access header and their existing `SsaNativeGame` declarations. Test fixtures deliberately retain independent mapping code.

Existing tests retain their independent local/remote mapping and all assertions. Validation compares the saved before executable's canonical state output with the new builds, exercises all observer positions in 2/4/16-player movement and weapon fixtures, and uses native frontend checks for solo, partial-capacity and original-campaign lifecycle behavior. The portable sanitizer scope is the existing canonical-state component test, not full gameplay or networking.

## Native gameplay evidence

The main Release game and affected checks build cleanly. Canonical-state output is byte-identical to the saved before executable, including the golden bytes, 48 relocated-observer comparisons, 1,904 state mutations and 208 atomic rejection guards. Native arena tests cover all four arenas with 1/4/16 players, deaths/respawns, Colt PvP kills and frag-limit completion. Ordinary weapon switching passes 3,295 assertions and alternate weapons pass 2,328,067.

Fresh co-op fixtures cover every observer in 2/4/16-player teams, two maps per team size, and GBA/Software/Vulkan rendering. Each row below has 44 observer/map cases; the existing tests independently inspect player storage and compare behavior across observers and, where applicable, against singleplayer.

| Suite | Simulation steps | Additional coverage |
| --- | ---: | --- |
| Movement | 26,400 | Collision, peer pushing, jumping, pause and batch rejection |
| Weapon pickups | 32,560 | Nine weapons, pending pickup order, duplicate ammo, fatal/retry/restock |
| Weapon selection | 33,440 | Direct/reversed switches, priority, unavailable inputs, untouched teammates |
| Rockets | 31,680 | 660 shots, 440 guards, slot reuse, teammate/self hits, retries and full pools |
| Exploding enemy | 30,800 | 44 explosions/releases and three blast fatal/retry cases |
| Lifecycle | 28,688 | 44 respawns, 528 guards, 44 wipes/retries, 22 advances and six combat deaths |

The focused checked scheduler retains 24 samples, 24 commits and 308 waits.

A final storage-field scan also found two observer-parameter selections in `ssa_coop_preview_build_entry`. Both run only after successful native initialization, which has already assigned that observer to `g->local_player`; they now use the same shared accessors. Intermediate sources/binaries and their completed checks are preserved. The final entry-change gate rebuilds both games and reruns the six affected co-op gameplay suites and both co-op frontends. Unaffected serializer, deathmatch and native weapon checks retain their earlier evidence.

## Fixture diagnostics

The first movement run rejected an old package in the unchanged package loader, before native gameplay began. Its log and original runner remain archived. Fresh package generation reuses the original scripts' construction sections with the current compiler, redirects output into this task's evidence directory, and excludes their historical report writers. Native test source and assertions are unchanged. Old packages and reports are preserved. The fresh movement run passes, as do the other generated gameplay suites above.

The first portable link used an older standalone recipe that omitted the current serializer's original-campaign validator dependency. The final recipe links the real `coop_motion.c` and `level_script.c` objects, with no stub or removed assertion. The original recipe, objects and failed log remain archived. The final non-PIE GCC ASan/UBSan/leak run passes all 48 observer comparisons, 1,904 mutations and 208 guards with the same golden output as the before/main Windows executables. Existing misleading-indentation warnings in preview code remain visible; the build keeps other warnings as errors. This is canonical-state component coverage, not a full-engine sanitizer run.

The main full co-op frontend passes 84 renderer checks, 140 resident checks and 686 borrowed-world checks. It retains wheel/number/Colt/Q controls, host rules, solo capacities 1/2 with both Friendly fire settings, pause during reveal, fatal/veto/retry and two-level completion. Original-campaign starts 0/6/11 in full and partial teams complete 19 controlled script exits. These use existing fixture injection, not an input-only playthrough. The main deathmatch frontend passes 96 resident checks, 300 synchronized ticks, pause/resize/quit/disconnect and 96,000 local audio frames during withheld commands. Vulkan validation and synchronization report no errors. Recorded scoreboard timings are incidental to the existing fixture and do not establish a performance change from this refactor.

The final entry-change gate passes both rebuilt game executables, all six affected co-op gameplay suites and both full co-op frontends. Gameplay-suite output is byte-identical to the earlier successful run. No-Vulkan retains 56 renderer and 266 borrowed-world checks, all four solo/capacity/Friendly-fire cases and the same 19 controlled original-script exits. Its deathmatch frontend also passes 300 synchronized ticks and 96,000 local audio frames. The before, main, no-Vulkan and Linux component golden state outputs agree exactly. Fresh no-Vulkan builds retain pre-existing warnings in other modules; the refactor does not alter those modules.

No physical display/input, multi-machine LAN or audio-listening acceptance is claimed. This is focused native regression and component sanitizer evidence, not a new complete CTest gate, full-engine sanitizer run, input-only campaign playthrough or frame-rate improvement. The identified access-helper refactor is complete; further unrelated gameplay changes are outside this pass.

The final preservation check passes: all 524 protected assets/preferences and 8,266 historical files, including the prior seal manifest, match their saved hashes. The validation JSON records 36 successful build/check commands, both retained failure diagnostics, identical output from the six affected gameplay reruns, and matching canonical output across all four environments/baselines. Current sources, before/intermediate/final binaries and evidence are covered by the new seal; `build/player-access-2026-12-25/seal.py --check` performs read-only verification.
