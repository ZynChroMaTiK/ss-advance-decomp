# Shared session controls and co-op launch (2026-12-25)

Implementation and focused validation complete. Evidence: `build/coop-launch-controls-2026-12-25`; machine-readable results: `analysis/coop-launch-controls-validation.json`.

The frontend host explicitly starts a ten-second co-op countdown after content and roster agreement, including solo and partial-capacity teams. The lobby keeps polling, rejects new arrivals, and fails a launch if a selected participant leaves. Guests receive the host countdown through an appended reliable `T` status; existing C/R/L/P/F/G layouts and checked game commands remain unchanged. Updated co-op peers are required for countdown sessions. Headless callers retain the existing zero-delay API unless they opt in.

The last countdown second fades the lobby to black over 500 ms. The checked owner retains the same socket; an incoming 500 ms fade uses presentation time after gameplay becomes ready. Pause completes the incoming fade immediately. Native PC presentation keeps its independent deadlines; GBA retains its existing reference cadence. Local audio timing, fixed 60 Hz simulation and network poll deadlines are unchanged.

`weapon_selection.h` now owns available-weapon cycling, PC number order, Colt direct selection, previous-weapon decisions and fractional wheel accumulation. The read-only native snapshot feeds both ordinary native input (solo/deathmatch) and the checked co-op scheduler. Co-op queues selections outside the world and transmits the existing weapon/variant fields. Previous-weapon history follows actual committed weapon/variant changes and is observer-local, never added to shared digests. Focus, overlays, death and generation changes clear pending inputs as appropriate.

Rendering review: all three scene modes now obtain transition gains through one policy, used by synchronous scene requests and the CPU window fallback. The existing GPU completed-fade flag prevents double application. Integer channel gain is shared in the CPU helper; Vulkan retains the existing shader and its 255-scale limit. No rasterizer, geometry cache, HUD cache key, frame owner or borrowed-world lifetime changes. Deathmatch and co-op also share countdown rounding and menu cue/status updates. The incoming deathmatch input guard now permits pause.

Further opportunities are deliberately bounded: pause rendering already shares recovered intermission/layout code, while its per-mode world lifetime and network behavior differ. Combining those owners or geometry caches would require separate evidence; this change does not replace them with generic session swaps. No universal FPS improvement is claimed.

The follow-up gameplay review found duplicated ordinary switch-commit logic. `weapon_switch.h` now supplies the existing lower/raise flags and cancellation of a queued switch back to the currently firing weapon for all modes. Enhanced Colt hand animation still uses the existing shared alternate controller. A shared completed-switch predicate also prevents respawn loadouts from being recorded as Q history; the checked owner stores that history outside agreed state.

Other gameplay paths were inspected, rather than conflated: co-op uses the existing weapon runtime, alternate controller, weapon inventory fallback, death wait, respawn and animation helpers. Batch validation and level carry remain mode-owned because every peer must validate the full roster before mutations. Their ordering, projectile bounds/fuse, cadence, damage and wire formats are unchanged. The reviewed areas are identified here; this is not a claim that every game subsystem was exhaustively audited.

The input routing pass also moved F11 ahead of mode-specific interception so co-op uses the common display toggle, and both pause paths use one reveal-completion helper. Countdown status/cue updates no longer retain a duplicate deathmatch formatter.

## Sharing audit boundaries

| Area | Result |
| --- | --- |
| Number keys, wheel, Colt variants, Q | One selection policy; native and checked owners retain their own submission boundary. |
| Ordinary weapon switch flags | One validated commit helper; existing enhanced-hand controller remains shared. |
| Previous-weapon history | One completed-switch predicate; history remains local to the observer. |
| Countdown | Shared rounding, duration and cue/status formatting; host authority and transport remain session-specific. |
| Scene entry fades | Shared gain/pixel policy and pause completion; existing synchronous scene requests and completed-frame ownership remain authoritative. |
| Graphics, HUD and renderer selection | Existing shared native view settings and scene renderer retained; all three backends remain available. |
| Movement, damage, respawn and inventory carry | Existing player/weapon/death/respawn primitives are already reused. Full-roster validation, original-map scripting and transition agreement remain separate. |
| Further small refactor candidate | Local-versus-remote player accessors recur in native_game.c, coop_motion.c, coop_lifecycle.c, coop_session.c and coop_weapons.c. A future typed accessor consolidation could remove that repetition while preserving slot checks and observer mapping. This patch does not claim to eliminate every duplicate helper. |

A clean rebuild also exposed an existing implicit declaration in runtime_mod.c, present in the preceding no-Vulkan build log. It now includes room_preview.h directly for ssa_arena_preview_content; admission behavior and identities are unchanged.

## Validation

Main Release and a fresh no-Vulkan Release game build pass. Both builds pass shared controls (1,390,960 checks each), lobby (390,439 checks), native wheel (31,086), ordinary switching (3,295), alternate weapons (2,328,067) and the focused checked scheduler (24 samples, 24 commits, 308 waits). The shared controls also pass 1,390,960 portable GCC ASan/UBSan/leak checks; this is component coverage, not full-engine sanitization.

The final full co-op frontend passes on both builds, including real window wheel messages, pending selections, number order, single/dual Colt, Q, F11, focus/overlay clearing and pause during reveal. Main records 84 renderer, 140 resident and 686 borrowed-world checks; no-Vulkan records 56 renderer and 266 borrowed-world checks. Each covers solo capacities 1/2 with both Friendly fire settings, fatal/veto/retry/two-level completion, and original-campaign starts 0/6/11 in 2-of-2, 2-of-4 and 2-of-2 teams. These fixtures use controlled hazard/position injection and complete 19 original-script exits per build; they are not new input-only campaign playthroughs.

Both deathmatch frontends pass 300 synchronized ticks, local pause/resize/quit/disconnect and 96,000 locally rendered audio frames during withheld peer commands. Main adds 96 resident checks. Vulkan validation and synchronization report no errors. The main focused CTest selection passes all five tests: co-op host lobby, arena session, network transport, network admission and shared session controls.

| Check | Main | No-Vulkan |
| --- | ---: | ---: |
| Effects image assertions | 32,114,160 | 15,116,985 |
| Effects pause assertions | 1,366 | 908 |
| Effects clock assertions | 19 | 22 |
| Menu presentation assertions | 1,288 | 784 |

The main Vulkan reveal sample presents 100 frames, including 39 presentations within an unchanged simulation tick; the complete sample uses 249 resident frames with zero scene readback, full-frame upload or materialization bytes. This verifies presentation independence in the fixture, not a universal frame-rate target. GBA and Software paths retain their tests and behavior.

## Preserved diagnostics and limits

Earlier failed attempts remain archived: include-order build failure, a test-local App stack overflow fixed by static storage, and a controls fixture that incorrectly edited admitted inventory. The final fixture grants inventory before admission and resumes hazard injection only after a committed step; original lifecycle assertions remain. Temporary focused diagnostic frontend code is archived and removed from the final test source.

One portable sanitizer attempt repeatedly emitted DEADLYSIGNAL; its cause is not established and its complete log is retained. A subsequent shell attempt failed due to CRLF line endings. The final LF, non-PIE sanitizer build passes without relaxed checks. Historical failed logs and before executables remain available.

The preservation check passes: all 524 protected assets/preferences and 7,351 applicable historical files match their saved hashes. The new seal includes current sources, binaries and dated evidence; `seal.py --check` verifies it read-only. No physical display, physical input, LAN, listening, full-engine sanitizer, full CTest gate or universal FPS claim is made. Repeated player accessors remain a documented future refactor; all mode-specific world ownership, fixed simulation clocks, projectile repairs and audio ownership are preserved.
