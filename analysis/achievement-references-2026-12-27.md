# Achievement names and matching native icons

Achievement20 is **The Blank Encounter**: "Fire Time Strike without a target
10 times. Still shooting blanks, Sam?" The title riffs on the series' Encounter
names and restores the requested shooting-blanks joke. Its new Time Strike hand
produces a feeble curl of smoke. The existing cumulative10-gesture requirement,
hidden status, old unlocks and SSACHV03 progress remain unchanged.

Twelve titles change; eight existing references remain. Nine icons are redrawn
in the existing code-defined16x16 system, with14x14 interiors, one-pixel bronze
frames and the same eight colors. Existing matching art is retained for the
buddy pair and both authentic Advance bosses rather than replacing their identity.

| # | Previous | Current | Reference / matching art |
| --- | --- | --- | --- |
| 1 | Serious Body Count | I See Dead People | Sam / The Sixth Sense; pile of alien skulls |
| 3 | Sand, Lead and Glory | Walk Like an Egyptian | The Bangles title; ankh and Sam's boot |
| 4 | When in Rome... Shoot! | Are You Not Serious? | Gladiator; Sam in a Roman helmet |
| 5 | Bring Your Own Ammo | The Buddy Encounter | Encounter titles; existing pair of Sams |
| 8 | Ten Times the Trouble | The Tenth Encounter | Encounter titles; Roman-X victory medal |
| 11 | Riddle This! | Riddle Me This! | The Riddler; existing Sphinx portrait |
| 12 | Bad Dog! | Who Let the Wolf Out? | Baha Men title; existing Wolfiator portrait |
| 14 | All Talk, No Frags | You Had One Job | Failure meme; task slate with red cross |
| 15 | I Work Alone | Sam Alone | Home Alone; Sam with hands on his cheeks |
| 17 | Serious Stuck | Sam's Bogus Detour | Serious Sam's Bogus Detour; sign leading into a closed passage |
| 18 | Not Serious Enough? | We Can Rebuild Him | The Six Million Dollar Man; infected bionic boss and health plus |
| 20 | I See No Dead People | The Blank Encounter | Encounter titles / shooting blanks; hand and smoke puff |

Reference checks include the official [Encounter](https://store.steampowered.com/app/41050/Serious_Sam_The_First_Encounter/)
and [Bogus Detour](https://store.steampowered.com/app/272620/Serious_Sams_Bogus_Detour/) listings,
[Paramount's Gladiator scene](https://www.youtube.com/watch?v=HmdpjkM3onk),
[Home Alone](https://family.20thcenturystudios.com/movies/home-alone),
[DC's Riddler title](https://www.dc.com/graphic-novels/detective-comics-2016/batman-detective-comics-vol-4-riddle-me-this),
and the [Six Million Dollar Man](https://www.universalpicturesathome.com/tv/the-six-million-dollar-man-the-complete-series).
The [Bangles](https://www.thebangles.com/about_thebangles.html) and
[Baha Men](https://www.bahamen.com/bahamen/index.htm) references are text-only titles;
no music is fetched, reproduced or changed. Sam's one-liners are corroborated in
[the community quote list](https://gamefaqs.gamespot.com/boards/961109-serious-sam-hd-the-first-encounter/53047696?page=1).

Only `src/achievements.c` display strings and `src/achievement_icons.inc` icon
interiors change in production. All code after the definition array is exact;
IDs, order, modes, thresholds, counter selectors, masks and secret flags are
exact. The palette, locked mapping, common concealed icon, frame drawing and
integer scaling functions are unchanged. Rendering and animated notifications
retain their existing paths.

Both usual Release games are rebuilt. Each passes12,288 achievement assertions,
58 storage checks and4,517,096 menu assertions. Main/no-Vulkan frontends pass
10,344,742/5,523,969 assertions across GBA/Software/Vulkan, including the original
ten-gesture test and device-resident notification/scoreboard checks. Existing menu
tests enforce title fit, unique icons, eight colors, one-pixel frames, identical
hidden placeholders and reveal behavior. Linux ASan/UBSan/leak components pass
12,288 tracker and1,713,750 menu assertions; no new tests were needed for this
cosmetic data change.

The fresh review gallery exports all20 icons and checks each against its actual
game capture. Before/after sources/executables, reference notes, captures, preview
sheet, logs and validation are in `build/achievement-references-2026-12-27`.
Prior reports and galleries remain historical. This is focused UI/component/native
coverage, not a physical-display, full campaign/network, full-engine sanitizer or
measured-FPS claim.
