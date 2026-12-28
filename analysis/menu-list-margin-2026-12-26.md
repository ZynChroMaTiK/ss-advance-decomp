# Scrolling menu bottom margin ? 2026-12-26

The shared list origin moves from y40 to y32. Its 112px viewport and row heights
remain unchanged; the footer now derives from the viewport end (y144). This leaves
y152?159 as background only. Rows, scrollbar tracks/thumbs, highlights, icons,
checkboxes, range bars, status/footer hints and their hitboxes move together.
Base Select Level now uses the shared origin instead of a duplicate SELECT_TOP.
Empty-list messages move up one tile. Titles and attached header context retain
their positions so subtitle text cannot overlap the 16px title. Short lists use the
same layout even when their scrollbar is hidden. Non-list menus and mod loading
remain unchanged.

Main and no-Vulkan Release games rebuilt; six focused suites pass per build:
general menu (77,018), Controls menu (1,024), injected-input frontend (95),
multiplayer/list, arena selector and settings (46,217). Tests use the shifted
pointer coordinates and verify the bottom tile contains background only.
The 333-image capture matrix passes bounds/navigation/palette and bottom-tile
checks; all 108 list headers and all 225 non-list captures match the previous
version exactly. Preview inspected. The prior 1,023 sealed artifacts are unchanged.

Evidence: build/menu-list-margin-2026-12-26, including before/after sources and
executables, capture harness/images, preview and build/test logs. seal.py --check
is read-only. No gameplay, renderer, assets/save/wire or input behavior change;
no new FPS, full-suite, hardware or sanitizer claim.
