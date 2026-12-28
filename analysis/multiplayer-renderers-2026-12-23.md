# Local multiplayer renderer selection

Multiplayer now has a Renderer row offering Software, GBA and, when available,
Vulkan. Left/right, Enter and pointer clicks cycle the local preference before
hosting or joining deathmatch or co-op. A caption identifies it as this player's
display choice. The existing optional Arena selection row keeps its position.
Renderer selection uses ordinary local settings persistence, not lobby rules or
network negotiation; players may choose different renderers in the same team.

The drawing backends already supported both modes. This change exposes the
selection in their shared entry menu and removes the command-line custom-arena
Software override. Non-arena preview defaults and explicit renderer flags retain
their behavior. Vulkan-unavailable/disabled builds offer Software and GBA with
the existing fallback. This does not add an in-match settings menu or change the
renderer implementations, presentation scheduling, host authority or wire formats.

## Validation

Main Release and Vulkan-disabled builds pass. Eight focused menu/session runs
pass in `build/multiplayer-renderers-2026-12-23/checks-03`. Menu coverage checks
all renderer choices, both directions, keyboard/pointer input, Vulkan availability,
optional arena rows and unchanged multiplayer/co-op rules. Deathmatch renders
both observers with every available backend and retains identical canonical
checksums, then exercises pause, scoreboards, results, resize and return. Co-op
performs 12 draw checks across both observers in the Vulkan-enabled build and
eight without Vulkan, continuing through leave/rejoin, respawn, veto, retry,
advance and completion. Renderer draws do not advance the world tick.

Vulkan synchronization validation reports no errors in those runs. A custom
replacement-pack command-line launch with no explicit renderer override also
completes 60 synchronized solo-arena ticks. All 37 focused CTests pass after the
full main Release rebuild. These are hidden-window/loopback checks, with muted
audio and controlled lifecycle fixtures, not physical LAN/display/listening or
new FPS claims. All 524 protected ROM, installed-mod and save files are unchanged.

Early diagnostic failures are retained. The deathmatch fixture stopped servicing
the first peer at tick 300 and stranded the other at tick 299 after the added GPU
work changed timing. It now polls the finished peer without advancing its game;
the original tick assertions and deadline remain. The later pause fixture also
retains its original GBA input configuration after the renderer matrix. An early
co-op attempt used stale historical package fixtures; the passing run uses the
sealed packages from `build/coop-lobby-2026-12-23/final-checks-04`. Admission checks
and historical files were not weakened or rewritten.

## Recheck

Build the main and Vulkan-disabled game, `ssa_native_menu_check`,
`ssa_multiplayer_win32_check` and `ssa_coop_frontend_check`; also build the main
`ssa_menu_multiplayer_check` and `ssa_arena_selection_menu_check`. Run:

```powershell
python scripts/verify-multiplayer-renderers.py --evidence-dir build/multiplayer-renderers-recheck
```

The directory must be new. Build/fixture paths are configurable. Run this gate
and CTest sequentially because the legacy deathmatch fixture uses UDP 24791.
See `analysis/multiplayer-renderers-validation.json`; preserve the dated before
sources/executable, failed diagnostics, captures and reports.
