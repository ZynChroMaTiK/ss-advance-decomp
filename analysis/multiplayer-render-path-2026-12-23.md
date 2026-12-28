# Multiplayer optimized rendering — 2026-12-23

Deathmatch now uses the same eligible GPU-resident composition and presentation
path as singleplayer. Its explicit arena exclusions had forced normal frames
through CPU readback and window upload. Co-op already used the shared path;
this change verifies that behavior and improves its presentation clock.

## Implementation

- `platform/win32/game.c` removes the arena exclusion from device composition
  and permits direct Vulkan presentation during running matches. Shared GPU
  postprocessing, effects, HUD, presentation and capability fallbacks apply.
- Deathmatch's incoming level fade uses the existing integer GPU fade, after
  the HUD, with gain `min(ticks, 30) / 30`. CPU presentation recognizes an
  already faded image and does not darken it again.
- Live pause, scoreboard and match-result drawing explicitly materialize the
  current GPU image before modifying CPU pixels. Waiting messages and outgoing
  menu fades retain complete CPU window composition. Co-op status/leave/death
  overlays retain their existing materialize-and-upload path.
- Deathmatch interpolation measures time since the last completed network
  simulation tick. Local polling without a new tick no longer restarts the
  movement blend. Co-op replaces the millisecond `GetTickCount64` presentation
  anchor with `QueryPerformanceCounter`; generation changes reset that anchor.
  Both blends stop at the latest state rather than extrapolating.

Only three production frontend files changed: `game.c`, `game_arena.inc`, and
`game_coop.inc`. Two existing frontend fixtures gained regression coverage and
`scripts/verify-multiplayer-render-path.py` provides the fresh verification gate.
There are no renderer backend, shader, simulation, protocol, weapon, asset,
save-format or host-rule changes. GBA and Software retain their rasterizers;
the native application remains in static storage. Optional completion-song
skipping from the preceding change is retained.

## Verification scope and replay

The new deathmatch fixture checks 64 resident draws across both peers, odd and
larger dimensions (321×217 and 640×359), plain and AA/AF/AO settings, and four
fade gains. Repeated draws do not advance or change the world's checksum.
Normal frames have no RGB readback, materialization or presentation upload;
the metadata-only allowance for existing water effects is retained. Explicit
readback matches the reference rendering exactly, including scoreboard pixels.
Existing live pause, resize, resume, quit and match-result checks remain.

The co-op fixture checks 16 resident draws across host/guest and lobby flows,
exact reference pixels, unchanged world checksums, and necessary CPU fallback
for waiting, death, silent-audio and leave messages. The gate requires these
counts on the Vulkan build and zero on the Vulkan-disabled build, so an
unavailable Vulkan device cannot silently skip the new coverage.

Build the main Release project, the isolated `tests/coop_acceptance` project,
and a separate `SSA_VULKAN=OFF` project. The latter needs `ssa_native_game`,
`ssa_native_menu_check`, `ssa_multiplayer_win32_check`, `ssa_coop_frontend_check`,
`ssa_menu_presentation_win32_check` and `ssa_screen_effects_win32_check`.
Then run:

```powershell
python scripts/verify-multiplayer-render-path.py --evidence-dir build/multiplayer-render-path-2026-12-23/fresh-run
```

The evidence directory must be new. Override `--no-vulkan` or `--before` when
using different build locations. The defaults use this milestone's preserved
before executable and Vulkan-disabled build. The script serializes CTest,
multiplayer fixtures and campaign teams; the legacy arena fixture shares UDP
port 24791 with CTest. It does not modify historical reports or relax their
source guards.

This is frontend correctness and transfer-path evidence using hidden Windows
windows and UDP loopback. It is not a new FPS benchmark, a universal 120 FPS
claim, physical-display/LAN/listening validation, or a full-engine sanitizer
run. CPU overlays and hardware capability fallbacks still require CPU work.
Earlier broad renderer gates remain evidence for their sealed snapshots.

## Final result

Main Release, fresh Vulkan-disabled Release, and isolated campaign acceptance
builds pass. The fresh gate (`final-checks-01/validation.json`) passes 24 runner
checks, including all eight multiplayer cases and all 38 CTests. Vulkan
synchronization reports zero errors for pipeline, composition, effects and
swapchain checks. The menu suites pass 1,136/700 checks, pause suites 1,366/908,
and screen-image suites 32,114,160/15,116,985 (main/Vulkan-disabled). Real-clock
reveal and death suites pass in both builds. GBA and Software before/after and
Vulkan-disabled captures match byte-for-byte; Vulkan before/after captures
also match. The prior completion-song skip tests remain in the passing CTests.

Six fresh 2/4/16-player campaign teams, both Friendly fire settings and 44
Windows peers, complete in 3,208 ticks each with matching peers. Each Friendly
fire run drops and duplicates a hello, ACK, command, checksum and vote. Original
combat, ammunition, inventory respawn, wipe, retry, boss, exit and completion
assertions are retained; Vulkan peers use device composition.

All 524 current protected inputs match the snapshot taken before this work,
including the user's retained multiplayer preferences. The prior post-image
and completion-song milestones retain 437 and 98 archived artifacts respectively.
Before files/executables, initial checks, build logs, the fresh gate, and frozen
after executables are under `build/multiplayer-render-path-2026-12-23`.
See `analysis/multiplayer-render-path-validation.json` and the dated final
manifest for hashes. Historical reports and failed diagnostics remain untouched.
