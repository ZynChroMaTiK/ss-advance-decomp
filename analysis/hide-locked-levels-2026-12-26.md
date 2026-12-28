# Base campaign unlocked level list — 2026-12-26

Select Level now shows only unlocked base campaign levels. Display rows map back
to original level IDs, including non-contiguous completion masks. Pointer hits,
keyboard navigation, wheel scrolling, scrollbar sizing and returning from the
difficulty menu use the filtered rows. The first level remains available and
clearing progress clamps the selection and viewport. Drawing does not mutate
navigation state. Existing level availability checks remain in place.

The user's clarification preserves visible locked levels for custom campaigns,
including their lock icons and launch restrictions. Multiplayer host map lists
are unchanged. `src/menu_mods.inc` matches its pre-task snapshot exactly; only
`src/menu.c` changes in production. Save formats and gameplay are unchanged.

Main and no-Vulkan Release games and menu checkers rebuilt successfully. Both
native menu runs pass 76,648 checks / 10,827 frames. Both multiplayer menu runs
pass existing eight-page list, editing and host-rule coverage, plus base campaign
empty-progress, sparse-progress, full-list, pointer, scrolling, launch-ID and
difficulty-return checks. The custom locked-level regression still passes.
Build logs retain an existing shadowed-local warning in menu_multiplayer.inc.
No full CTest, full frontend, sanitizer, physical display or performance claim.

Before sources/executables, resulting sources/executables and logs are retained
in `build/hide-locked-levels-2026-12-26`. Historical evidence is unchanged.
