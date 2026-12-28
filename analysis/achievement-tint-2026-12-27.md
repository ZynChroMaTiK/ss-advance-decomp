# NETRICSA tint behind achievement notifications

Achievement notifications now carry a bounded translucent green backdrop inside
their existing 224x32 frame. The shared RGB tint is the exact fully visible
NETRICSA dossier treatment: rounded luminance, then 18% red / 48% green / 25%
blue. The previous scoreboard treatment remains 18/40/22 with its original
luminance rounding. Text, icons, the grid and outer border remain opaque and
unchanged; the scene remains visible through the panel's empty tile pixels.

`SsaUiOverlay` has an optional native-coordinate panel. A shared helper converts
it to disjoint destination rectangles using the existing letterboxed scaling.
With the scoreboard active, the dossier tint replaces its green treatment inside
the notification, so it is never applied twice. Invalid or empty panel rectangles
are ignored without affecting the original global tint. Overlay producers zero
initialize their state. The achievement/base-overlay merge carries the panel.

The GBA/Software paths apply the shared rectangles directly. Vulkan queues them
into its existing resident composition pass, using the existing tint operation's
color selector to choose the dossier formula. Its shader mirrors the integer
CPU formula. No new readback, frame scheduling, shader pass or per-frame memory
allocation is introduced. A standalone notification adds one tint rectangle;
an overlapping full-screen scoreboard uses at most five disjoint rectangles.

Seven production files change: the overlay header, PC hardware documentation,
menu notification builder, NETRICSA tint reuse, PC overlay composition, frontend
overlay merge and Vulkan composition shader. Achievement rules, maps, saves,
network messages and audio do not change.

## Validation and installation status

Both sets of focused checks pass. Per build: 3,902,633 menu assertions and 20,944
NETRICSA assertions. The native frontend passes 1,731,377 checks with Vulkan and
927,913 without Vulkan, comparing every output pixel for standalone notifications,
opaque base overlays and the globally tinted scoreboard. All three renderers use
240x160; PC renderers additionally use 639x359. Vulkan frames remain device-only
until the test explicitly reads them back; neither materialization nor scene
readback counters increase during notification drawing. Validation errors stay zero.

The CPU overlay/bin component passes 22,397,739 ASan/UBSan/leak checks, including
random sizes, bounds, invalid panels and exact pixel references. The sanitized
menu component passes 1,406,503 checks. All 74 shared cross-build captures match;
all 65 previous menu/detail/icon/frame captures remain byte-identical. Screenshots
of the actual standalone and scoreboard compositions are retained in the evidence.

The no-Vulkan game executable is rebuilt. The main game is compiled and linked
to `build/achievement-tint-2026-12-27/ready/ssa_native_game.exe`, but replacing the
usual Release executable is pending: Windows holds it open while the user's game
is running. The user has been asked to close it. Do not kill their process or
overwrite this pending status with a completion claim before installing it.

Evidence: `build/achievement-tint-2026-12-27`. Preserve the first locked-link log,
the empty-link-tracking diagnostic, before snapshots, final sources and tests.
Validation is focused UI/render/component coverage, not a full campaign, physical
display/input/listening, full-engine sanitizer or performance claim.
