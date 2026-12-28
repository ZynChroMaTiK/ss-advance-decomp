# Host menu centering and co-op lobby spacing — 2026-12-25

The co-op lobby no longer draws the campaign name at y24. The player count remains
at y32, preserving the gap below the menu title; the map name remains at y40.
Campaign selection and content agreement still retain their campaign names.

The Host game mode selector centers its title, Deathmatch and Co-op using the
existing exact text-width helper around x120 on the240-pixel canvas. It no longer
rounds those positions to eight-pixel columns. Row heights, pointer hit regions,
navigation and the other menu pages retain their existing layout.

Only src/menu_multiplayer.inc and src/menu_multiplayer_rows.inc change in
production. The main Release executable and existing multiplayer menu checker
were rebuilt; the checker passes navigation, text entry, pointer controls,
host-only settings and all seven scrolling indexes. No new tests were added for
this cosmetic edit. There is no new full-frontend/no-Vulkan/full-CTest/sanitizer,
physical display/input/LAN/listening or performance claim. Prior reports remain
sealed snapshots. All protected inputs and prior historical evidence match the
fresh baseline; exact counts and commands are in the JSON report.

Evidence and before files: build/coop-lobby-title-2026-12-25.
