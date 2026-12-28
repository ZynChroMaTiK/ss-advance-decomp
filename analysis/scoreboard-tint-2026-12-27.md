# Unified NETRICSA green for scoreboards

Deathmatch, co-op and final-results scoreboards now use the same translucent
NETRICSA dossier tint as achievement notifications: rounded luminance followed
by 18% red, 48% green and 25% blue. Existing text, player colors, rows, sorting,
health/armor/frags/deaths/ping values and layout are unchanged.

The shared overlay planner selects the existing dossier tint for full-screen
scoreboards. A global tint now subsumes an achievement's bounded panel: one
rectangle covers both, so the backdrop is never tinted twice. CPU and Vulkan
consume the same placement. Vulkan reuses its already validated dossier tint
operation; its shader does not change in this task. There is no additional
readback, allocation or presentation/simulation scheduling change.

Production behavior changes only in `include/ssa/ui_overlay.h`; the associated
hardware API comment is updated in `include/ssa/pc_hardware.h`. Legacy tint
operation support is retained. Both main and no-Vulkan Release executables are
successfully rebuilt in their usual locations. This also installs the achievement
notification tint that was waiting for the previously running game to close.
The previous pending-status report remains a historical snapshot.

## Validation

The frontend compares every rendered pixel against an independent integer
reference for nine cases: standalone notification, an opaque base overlay,
tinted base overlay, actual 16-player deathmatch/co-op/results scoreboards, and
each real scoreboard with a notification. All three renderers use 240x160;
Software and Vulkan also use 639x359. Main passes 5,175,607 checks, no-Vulkan
2,765,217. Device-only Vulkan frames remain resident until explicit test readback,
with unchanged materialization/scene-readback counters and no validation errors.

Both builds pass 3,902,633 menu checks and 20,944 NETRICSA checks. Linux
ASan/UBSan/leak components pass 22,397,839 overlay/bin checks and 1,406,503 menu
checks. All 92 shared cross-build captures match. All 75 prior menu and standalone
notification/base-overlay captures remain byte-identical. Actual scoreboard and
overlap previews are saved with the evidence.

The first expanded frontend fixture omitted any available weapon from its dossier
snapshot, so strict NETRICSA initialization correctly rejected it. The fixture now
includes the starting knife. Both first-failure logs are retained, and production
initialization checks and assertions were not weakened.

Before/after sources and executables, failed/final logs, captures and reports are
in `build/scoreboard-tint-2026-12-27`. This is focused renderer/UI/component coverage,
not a physical-display, campaign, network-session, full-engine sanitizer or FPS claim.
