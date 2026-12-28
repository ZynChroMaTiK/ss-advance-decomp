# Achievement popup preference ? 2026-12-27

Extras now has an Achievement popups checkbox below Achievements. It starts enabled, including for older settings files, and saves through the existing local settings path. All translations retain the bottom eight-pixel margin and existing keyboard, mouse and controller menu input. Returning from the achievement list still selects Achievements.

Disabling immediately dismisses the active popup and pending queue. Event, observer and merge notifications share one preference check; seen bits remain intact. Progress, unlocks and storage continue, including personal co-op kills and deathmatch awards. Re-enabling shows future awards without replaying those earned while disabled. Normal menu and gameplay presentation share the same gate. Rendering backends, gameplay, audio, achievement storage formats and multiplayer wires are unchanged.

Settings version26 keeps the16-byte record and all prior field meanings. Byte11 bit7 records disabled popups; versions1?25 retain the enabled default. Validation, equality and persistence use the existing field catalogue. CRC checks and old reserved-bit validation remain strict.

Both Release game executables were rebuilt. Each build passes423 settings,1,351 native settings,17,810 achievement tracker,62 storage and5,043,994 menu checks. Frontend checks pass11,959,509 with Vulkan and6,600,997 without Vulkan. New coverage exercises toggle input, legacy default, On/Off disk round trips using a temporary file, immediate queue dismissal, retained unlocks/storage in all three game modes, suppression over existing overlays, and no replay on re-enable.

All138 prior main frontend captures match exactly. Of79 prior menu captures,78 match exactly; Extras differs only at x32?150/y144?151, the new row. Both builds match all83 menu captures and86 shared frontend captures. The new row was inspected in its native240?160 capture.

An extra broader Classic HUD check fails at tests/test_classic_hud.c:964, an ammo-panel background assertion. The untouched main checker dated2026-12-26 reproduces the identical failure, confirming it predates this change. Preserve hud-control.exe, hud-control.json/log and the new no-Vulkan failure log. This feature does not repair that pre-existing issue. Audio/XM checkers were rebuilt with the current settings-version expectation; their full music fixture suites were not run.

The first new menu fixture incorrectly assumed wraparound; its failed log remains. After correcting the test, its extra input initially shifted later background animation captures. Snapshotting/restoring that fixture retains the earlier timeline; final comparisons above pass. Earlier diagnostics/captures were not overwritten.

Evidence, before/after sources and game executables, scoped patch and hashes are in build/achievement-popup-option-2026-12-27. Settings, controls, multiplayer preferences, ROM and icon PNGs retain their initial hashes. Achievements/save/scores changed during the user's open game session and were retained. No physical-display/input, full CTest gate, full-engine sanitizer or FPS claim.
