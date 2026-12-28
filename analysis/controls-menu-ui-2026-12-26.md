# Controls menu UI ? 2026-12-26

Mouse sensitivity appears only in Options > Controls. Settings closes the removed
row's gap and retains stable field IDs, language selection, renderer-dependent FOV,
music style/volume, sound volume and Clear Data. GBA skips disabled FOV in both directions.

Controls mouse sensitivity, controller look X/Y and dead zone use the shared
Settings range-bar renderer, numeric percentages and exact pointer endpoints.
Arrow input clamps at minimum/maximum; device and label choices still cycle.
Controller enabled, mouse/controller inversion and swapped sticks use the existing
checkbox renderer. Keyboard binding column headings, the Controls subtitle and
Controller bindings device subtitle are removed. Controller settings retains its
device status. Seven-row scrolling, capture and bindings are unchanged.

Main and no-Vulkan Release menu libraries and affected executable targets rebuilt,
including both game executables. Each variant passes 996 controls-menu checks,
76,990 general menu checks, 89 hidden-window injected-input checks, 46,217 settings
checks and 23,905 Windows settings checks. Existing settings fixtures now navigate
through Controls to exercise mouse sensitivity, persistence and live aiming gain.
Captured all changed pages and visually inspected the overview; slider tests also
cover scrolled coordinates, labels versus bars, endpoints, clamping, checkbox clicks
and read-only drawing. Output sentinels remain intact.

Evidence: build/controls-menu-ui-2026-12-26 (before/after files, build/test logs,
captures). The previous controls feature's 352 sealed artifacts passed its read-only
seal check. No gameplay, renderer backend, audio implementation, save/wire format or
input backend changed. Focused validation only; no new FPS, physical-controller,
physical-display, LAN, listening, full-suite or sanitizer claim.
