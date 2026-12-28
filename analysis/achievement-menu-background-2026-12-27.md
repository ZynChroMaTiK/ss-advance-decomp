# Animated menu background in achievement notifications

The gameplay notification now fills its existing 224x32 frame with the menu's
scrolling green texture and stationary grid. Its NETRICSA border, achievement
icon, title and name remain fixed and pixel-identical. This supersedes the local
translucent notification tint; scoreboards retain their NETRICSA green tint.

`menu_background_pixel` shares the original atlas addressing between full menus
and notifications. The static foreground is built once when an achievement is
dequeued. `ssa_menu_achievement_animate` fills its transparent pixels from the
menu's loaded tiles/palette without allocating or modifying menu state. The
frontend retains that opaque result until the scroll phase changes.

Animation matches the menu's 64-pixel scroll every eight 60-Hz ticks, using elapsed
wall time rather than gameplay ticks or draw counts. It starts from the current
menu scroll position. The existing 3.5-second notification duration and queue
remain. Opening menus/other modal screens retains the prior suppression behavior.
There are no animation sleeps, render deadlines, extra GPU passes or readbacks.
One extra overlay is owned by the static App; no per-frame allocation is added.

The foreground and animated result feed the existing shared CPU/device overlay
composition. Combining a notification with a scoreboard preserves the latter's
global tint and all pixels outside the notification. No renderer, shader, audio,
asset, gameplay, save or network format changes. Five production files change:
`src/menu.c`, `src/menu_achievements.inc`, `include/ssa/menu.h`,
`platform/win32/game.c` and `platform/win32/game_achievements.inc`.

## Validation

Both usual Release games are rebuilt. Each build passes4,517,089 menu assertions
and20,944 NETRICSA assertions. Main/no-Vulkan frontend checks pass10,341,990 and
5,521,217 assertions respectively. These compare exact pixels for two animation
phases across standalone notifications, base overlays and real deathmatch/co-op/
results scoreboards, with and without notifications. GBA uses240x160; Software
and Vulkan also use639x359. Vulkan remains device-resident until explicit test
readback, with no added materialization/readback bytes or validation errors.

Separate tests compare all eight phases against the original atlas formula,
preserve every opaque foreground pixel, reject invalid inputs, and verify no
menu mutation. Time-boundary checks cover133/134ms,266/267ms, loop wrap, irregular
presentation intervals and expiration. Linux ASan/UBSan/leak checks pass1,713,743
menu assertions and22,397,839 overlay/bin assertions.

All127 shared cross-build captures match. All65 previous menu/foreground captures
and15 scoreboard captures remain byte-identical. The other30 prior gameplay
captures differ only inside the notification. All45 pairs of renderer captures
change with animation only where a notification is present, and only inside it.
All six root profile files remain unchanged.

Before/after sources and both executables, logs, captures and previews are retained
in `build/achievement-menu-background-2026-12-27`. This is focused UI/renderer and
component validation, not a physical-display, network-session, full-engine
sanitizer or measured-FPS claim. Prior reports and evidence remain historical.
