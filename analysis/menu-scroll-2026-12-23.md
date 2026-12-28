# Campaign grouping and scrolling indexes — 2026-12-23

The host co-op catalog now has one **Serious Sam Advance** entry containing all
12 original levels, Egypt followed by Rome. Names retain the ROM's localized
level order. Enabled loaded campaigns follow that one entry. Local catalog
indexes are not admission identifiers; package identity, roster and host rules
remain authoritative.

Campaign and map indexes now use a six-row vertical viewport with a proportional
bar at the right. Up/Down moves the selection and scrolls only when it reaches
the viewport edge. The mouse wheel scrolls the viewport; clicking the bar moves
it without confirming a selection. The thumb fills the track when every item
fits, and an empty list has an empty track. Existing Left/Right keyboard jumps
remain available. Horizontal page arrows and the host lists' fraction counter
are removed.

This applies to the original solo level selector, custom campaign and level
selectors, host co-op campaign and level selectors, host deathmatch maps, and
the optional arena selector. The mod load-order screen and loading progress
counters retain their separate meanings. Level locks, unavailable levels,
host-only choices, cancel behavior, renderer choices and saved/wire formats
are unchanged. Scroll position is transient menu state.

Captured native menus: [campaign list](../build/menu-scroll-2026-12-23/focused-main-final/frontend/campaigns.png),
[first levels](../build/menu-scroll-2026-12-23/focused-main-final/frontend/advance-top.png),
[Egypt/Rome boundary](../build/menu-scroll-2026-12-23/focused-main-final/frontend/advance-middle.png),
[last levels](../build/menu-scroll-2026-12-23/focused-main-final/frontend/advance-bottom.png).

**Existing limitation:** the base Advance co-op gameplay adapter is still
unfinished. Browsing this combined entry does not make it launchable. The
existing explicit unavailable result remains, and cannot replace a previously
prepared valid campaign. Loaded supported campaigns continue to host and join.

## Validation

Main and no-Vulkan focused runs pass seven-page scrolling coverage, empty/short/long
catalogs, live catalog shrink, scrollbar pixel positions, track clicks, extreme wheel values,
locked-level rejection and unchanged committed host choices. The original
menu fixture passes 76,648 checks; the profile/level fixture passes 590,241
checks and all 108 language/difficulty/level starts. Its expected viewport
assertions now describe continuous scrolling, with exact text and scrollbar
pixels checked separately; unlock and save assertions remain intact.

The native co-op fixture verifies the exact new title and all 12 names, scrolls
through the Egypt/Rome boundary with keys and real Win32 wheel messages, then
checks host settings, guest matching, disabled content, renderer paths and
campaign lifecycle. Authored acceptance fixture catalog indexes move from 2
to 1; gameplay, completion, ammunition and fault assertions are unchanged.

The first two focused attempts are retained: one used a pointer coordinate
outside the centered solo label; the other exposed a return-from-difficulty
viewport initialization issue, fixed before the passing run. The initial
link failure is retained too: the running user's game held the executable
open; rebuilding succeeded after they closed it.

Main Release, fresh no-Vulkan Release and isolated acceptance builds pass. The
broader gate passes all 38 CTests, eight multiplayer renderer cases, both menu
presentation and screen-effect matrices, Vulkan synchronization checks, and
exact before/after gameplay captures for GBA, Software and Vulkan. Six fresh
2/4/16-player teams (both Friendly Fire settings, 44 peers) complete in 3,208
ticks with matching peers; faulted teams retain the five lost/duplicated packet
cases. All completion, ammunition, respawn, vote and lifecycle predicates remain.

All 524 protected inputs match the pre-gate baseline. The one earlier change to
`multiplayer.dat`, observed after the user closed the running game, is recorded
in `protected-drift.json` and was not reverted. Seven existing production files
change, plus the new shared menu-scroll helper; the other 424 production files
in the prior inventory are unchanged, including the latest surface improvements.
The 483 before snapshots and 477 archived host-menu/surface artifacts remain
byte-identical.

Results are recorded in `menu-scroll-validation.json`. Evidence lives under
`build/menu-scroll-2026-12-23`; all earlier reports and before snapshots remain
historical. Hidden-window/captured-image and UDP-loopback tests are not a physical
display, LAN, listening, performance or full-engine sanitizer claim.
