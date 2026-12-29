# Visible boss Prion drain and Classic HUD warning - 2026-12-29

Classic gameplay's infected bosses now lose 30 HP per active second outside hurt
animations, about 1% of a full 6000-HP infected bar every two seconds. The existing
60-Hz simulation and doubled controller updates remain unchanged. Period/countdown
3 gives one HP every four controller steps; the first drain waits that interval.
Pause and hurt-animation suspension remain. Normal enemies retain period 30.

Only the Classic HUD turns the boss bar's fill red strictly below 25% health.
The frame and skull icon retain their usual colors. Original HUD colors, compositor
and renderer cache are byte-for-byte unchanged from before this task. The alert
compares actual health/max health, including the infected 6000-HP maximum, rather
than rounded bar percentages. Both infected and ordinary bosses use this Classic
HUD warning. HUD style remains independent of gameplay mode.

Reference: local Serious Engine 1 Sources/EntitiesMP/Common/HUD.cpp, lines 378 and
1330. Boss energy uses a red low color and 0.25 low/medium threshold; GetCurrentColor
uses a strict less-than comparison. The reference snapshot is preserved in the
evidence directory. This adopts its red threshold while retaining the port's
existing colors above the threshold and its original art and layout.

Current gameplay revision 14 uses SSACSP18 custom and SSACOR19 non-rescue original
co-op descriptors. Revision 13 retains its period-599 slow drain, revision 12 its
period-30 drain, and revision 11 its prior boss behavior. Rescue descriptors keep
their embedded revision. Older guest catalogue candidates remain available;
current-policy peers need the updated build. Entity, command, save and settings
layouts do not change.

Both usual Release games are rebuilt and installed. Final focused checks cover
34,029 boss assertions per build (both bosses, six difficulties, solo and both
co-op observers), pause/timing/legacy policies, 36 real enemy-damage cases, and
18 drain plus 18 direct-damage deaths. The Classic HUD suite passes 394,438 checks
per build. A real spawned boss supplies 24 rendering cases per build: Original
and Classic HUDs, armor on/off, 3000/6000 maxima, and below/at/above 25%. GBA and
software output match expected HUD pixels; main additionally checks 24 resident
Vulkan frames with no validation errors. 114 shared capture files match
exactly across builds. Original remains blue below 25%; Classic turns red.

Both final controlled co-op frontend suites and the main normal-Prion co-op suite
pass. Earlier unchanged-gameplay regressions also pass: 282,023 hidden-gameplay,
8,951 normal-Prion targeting, and 4,378,425 enemy-balance checks per build. Final
Linux ASan/UBSan with leak detection passes the 34,029 native boss checks; this is
bounded integration coverage, not whole-engine sanitizer coverage. The final
Original HUD cache checks run after restoration of its unmodified implementation.

All 11 protected files match, including eight root profiles/saves,
the ROM and the previous drain report/validation. Before/after sources and binaries,
commands, reference, captures and logs are in build/boss-health-bar-2026-12-29.
Initial rendering-fixture failures, the abandoned both-HUD candidate, stale-object
rebuild failure after restoring old source timestamps, and sanitizer log-copy
setup diagnostic are retained. The final attempts are in final-02; final sanitizer
results are in final. No physical display/input, real LAN, full manual campaign,
full CTest, whole-engine sanitizer or measured-FPS claim is made.
