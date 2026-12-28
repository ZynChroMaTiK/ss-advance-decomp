# Multiplayer arena selection

The native **Multiplayer > Arena selection** page lists enabled custom arenas and
an explicit **Original arenas** choice. Install an arena-only saved source folder,
editable GRO, or exported arena `.ssamod` in the normal mods directory. Source
projects compile through the existing managed cache. Enable or disable their
owners under **Options > Mods**. Existing campaign/replacement discovery retains
priority for mixed source projects; a runtime arena package contains one arena.

Select an arena, then use **Host** or **Join**. Both peers select matching content
locally; content is not downloaded. The selector shows the admitted player limit.
Host retains the existing minimum/maximum player, frag-limit, port and rules
controls. A custom map is fixed for that session, and an excessive maximum player
count is rejected before opening a lobby. Choose **Original arenas** to restore
the original Host map control and stock network sessions.

The list uses keyboard and pointer navigation, six rows per page, a selected
marker and enabled-owner filtering. Custom selection is process-local and is not
saved in multiplayer preferences. Without installed arenas the original menu
layout remains available; explicit CLI arena launches retain their fixed-map path.

## Admission and lifetime

Catalogue discovery does not activate gameplay. Host/Join reloads the selected
package through the native ROM, payload and arena validators, then compares its
full identity and player capacity with the catalogue before adopting bytes or
opening networking. Missing or changed content reports an error and requires a
mod rescan. Failed preparation never connects using an older arena or silently
falls back to an original map.

An admitted selection owns sealed arena bytes. Cancel, match exit and rejoin reuse
those bytes, even if the installed file subsequently changes or disappears. A
different selection is admitted before replacing the old bytes. Choosing Original
releases browser-owned bytes; starting an original or custom single-player
campaign retires the selection as well. Disabling the selected owner or rescanning
the catalogue invalidates the selection and requires explicit reselection.

Custom arenas retain mode-2 full package identity/capability agreement, authored
player capacity and the existing competitive simulation. Installed replacement
stacks do not enter these sessions. Arena play does not write campaign saves,
checkpoints or custom-selection multiplayer preferences. F5 does not reload arenas.
No gameplay, package or network format changed for these UI controls.

## Verification

Run `python scripts/test-arena-selection.py` after building
`ssa_arena_selection_menu_check`, `ssa_arena_selection_win32_check` and
`ssa_native_game`. The gate exercises real discovery, menu controls and local UDP
sessions with a GRO source host and matching runtime-package guest. It covers
capacity and changed-file rejection, cancellation, two synchronized 180-tick
matches, deleted files, retained selection ownership, explicit original return,
disabled owners, rescans and original/custom campaign entry. Keyboard, pointer,
paging, filtering, fixed-map controls and bounded menu drawing have a separate
native check. Captured menu images are inspected in `build/arena-selection`.

The gate checks Original and Vulkan rendering and preserves source, installed-host
package, profile and multiplayer-preference fixtures. The package regression adds
Software rendering, malformed-package rejection and separate two/four-process
matches. Existing campaign-browser and original replacement-pack multiplayer
regressions remain separate gates. See [selection evidence](arena-selection-validation.json),
[package evidence](arena-package-validation.json),
[discovery evidence](arena-discovery-validation.json),
[browser evidence](mod-browser-validation.json) and
[original multiplayer evidence](multiplayer-content-validation.json).

After running those regression scripts,
`python scripts/test-arena-selection.py --audit-only` checks that their recorded executable hashes match the current
binaries, reruns the stock multiplayer menu check and records the regression
report hashes in the selection evidence. Entry 16 is delivered; 17/18 retained
features are complete.

This is automated hidden-window/local UDP verification, not a manual LAN or
Internet playthrough. Co-op campaigns and the later replacement showcase remain
separate work. Asterion, installed user packs, the original ROM, user saves and all
33 scrapped exclusions are preserved.
