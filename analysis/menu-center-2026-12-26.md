# Menu horizontal centering - 2026-12-26

Centered text now uses its measured pixel width directly, with no rounding to an eight-pixel horizontal boundary. The shared menu helper covers titles, buttons, status messages and list context. Join Game editable values use the same origin calculation; their cursor follows that origin. Existing vertical positions, row margins, list geometry, column alignment and pointer hitboxes remain unchanged. Original menu paths already using pixel centering remain unchanged.

Only menu_widgets.inc and menu_multiplayer.inc change in production. Main and no-Vulkan Release games rebuilt. General menu, Controls menu and multiplayer menu checks pass in each build. The existing 333-capture matrix passes bounds, navigation, palette ownership and bottom-margin checks; 183 captures change horizontally and 150 match exactly. Original screens match the previous captures. The before/after preview was inspected. The previous shotgun and menu-margin archives remain intact.

Evidence is in build/menu-center-2026-12-26. seal.py --check is read-only. No gameplay, renderer backend, asset, save, wire or input behavior changes; no full-suite, hardware or performance claim.
