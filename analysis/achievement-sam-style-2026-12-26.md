# Serious Sam achievement names and artwork

The First Encounter is removed, leaving 15 active achievements. Saved bit 0 is
retired, never reused, and remains round-trippable in old profiles while being
excluded from the catalogue, counts and notifications. Every remaining ID,
description, requirement, counter and progress mask is unchanged. The observer,
merge and both profile codecs are byte-identical to the previous source.

Ten titles change:

| Previous | Current |
| --- | --- |
| Large Numbers | Serious Body Count |
| Mental's Guest List | Mental's Most Wanted |
| Sand, Sweat and Shells | Sand, Lead and Glory |
| When in Rome... | When in Rome... Shoot! |
| Serious Company | Bring Your Own Ammo |
| Seriously Serious | Ten Times the Trouble |
| No More Riddles | Riddle This! |
| No Time for This | Run, Sam, Run! |
| Participation Trophy | All Talk, No Frags |
| Party of One | I Work Alone |

Who Wants Some?, You Da Man!, Double the Gun, Double the Fun, Just What I Always
Wanted and Bad Dog! remain. New titles are original genre-appropriate wording,
not assertions that they are verified game dialogue. The user-provided dual-Colt
line and the existing in-game completion phrase are retained.

All 15 icons are redrawn as native pixel assets using weapons, ammunition,
NETRICSA imagery, an ankh, laurels, Sam portraits and the bomb emblem. Generic
trophies, crown and party hat are gone. The actual original boss resources were
identified through the spawn table: Syrian Sphinx uses resource 83, Wolfiator 77.
Their exported reference sprites establish the Sphinx's pointed head/broad
shoulders and Wolfiator's crested gladiator helmet. The new portraits follow
those silhouettes rather than the previous generic pharaoh and dog.

The 16x16 footprint, one-pixel bronze rim, 14x14 interiors, exact eight RGB555
colors, locked-state mapping and shared icon renderer are unchanged. Preview
art, first/final candidates and the source references are archived. A separate
review list contains all 15 names and requirements.

Both Release games and five focused executables per build pass. Rules: 3,243
checks, including first-kill retirement, 1/999/1000-kill boundaries and preserved
old bit 0. Storage: 44 checks, now retaining retired bit 0 through migration and
concurrent merges. Menu: 2,988,664 checks and 50 captures. Native frontend:
124,270 main / 85,858 without Vulkan. Native menu: 77,018. Linux rules and menu
components pass ASan/UBSan/leak checks (3,243 / 1,068,564). Existing tests retain
strict timed-map boundaries, save corruption rejection, retired notification
filtering, exact 1x/2x icons and GPU residency/no-readback assertions.

All 52 shared captures match between builds; all 15 preview sprites match native
notification pixels. Actual list/detail screens were visually inspected. All
527 protected inputs and 2,008 files in seven prior sealed achievement archives
remain unchanged. Only three production files change: achievements.h,
achievements.c and achievement_icons.inc. No gameplay, asset, audio, renderer
scheduling or wire changes. No full CTest/campaign/engine sanitizer, physical
input/display or performance claim.

Evidence: `build/achievement-sam-style-2026-12-26`. `seal.py --check` is read-only.
