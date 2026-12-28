# Achievement list cleanup ? 2026-12-27

The list no longer draws the white focus chevron or the Select for details footer. Selection now takes precedence over concealed styling for the name, using the existing white selected-text palette. Hidden icons and descriptions remain grey; names and artwork stay concealed until unlock. Navigation, scrolling and opening detail pages are unchanged.

Only src/menu_achievements.inc changed for this request. The preceding menu-popup source changes remain included. Existing menu checks pass 4,882,685 assertions per build; frontend checks pass 11,959,473 with Vulkan and 6,600,961 without. All 79 menu captures and 86 shared frontend captures match across builds. Of the prior captures, 75 menu and 132 frontend images are exact; differences occur only in achievement lists. A pixel comparison bounds list changes to the removed chevron/footer and selected hidden name. The hidden-list image was visually inspected.

Both normal game executables are rebuilt, including this change and the preceding menu-popup change. The main executable linked successfully after the user game closed. Prior linker diagnostics remain in build/achievement-menu-popup-2026-12-27. Evidence/before files/captures for this request are in build/achievement-list-cleanup-2026-12-27.

Achievement icon assets and five root profiles match the pre-change hashes. achievements.dat changed while the user game was running and was retained. No save restoration, gameplay/audio/network change, physical-display verification, FPS measurement or full-engine sanitizer claim.
