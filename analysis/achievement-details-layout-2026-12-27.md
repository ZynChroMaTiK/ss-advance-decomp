# Achievement detail layout ? 2026-12-27

Removed the game-mode subtitle beneath each revealed achievement title. Progress bars now use the same horizontal center as the progress text: bounds x48..192, center x120 on the 240-pixel canvas. Existing bar height, fill, colors and vertical placement are preserved. A shared range_bar_at helper accepts the horizontal position; the existing range_bar wrapper preserves Settings/Controls placement.

Only src/menu_achievements.inc and src/menu_widgets.inc change. No catalogue, unlock, profile, icon, navigation or popup behavior changes. Hidden details remain concealed.

Both Release games rebuilt successfully. Existing menu checks pass 4,882,685 assertions per build; frontend checks pass 11,959,473 with Vulkan and 6,600,961 without. All 79 menu and 86 shared frontend captures match across builds. Compared with the preceding list cleanup, 43 menu captures and all 138 main frontend captures remain exact. The 36 changed detail captures differ only in the subtitle row and progress-bar area. Fifteen bar captures match exactly after shifting 16 pixels right. A detail capture was visually inspected. All achievement authoring assets and six root profiles match the before hashes.

Before/after files, executables, logs and captures are preserved in build/achievement-details-layout-2026-12-27. No physical-display/manual-input, FPS, network or full-engine sanitizer claim.
