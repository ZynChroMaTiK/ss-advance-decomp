# Achievement catalogue revision — 2026-12-27

The catalogue now contains 18 achievements: 13 regular and five hidden. The two
separate boss awards (old display numbers 11/12, saved IDs 30/31) are retired.
Their saved bits remain valid and are never reused; they no longer appear,
contribute to the count, refresh, or enter the notification queue. The Sphinx and
Wolfiator still belong to the 12 enemy species required by the bestiary award.

The 1,000-kill and 12-enemy-type awards now advance only in singleplayer.
Co-op team totals are excluded for every roster, including hosting alone.
Co-op completion, chapter awards, timed levels and boss-Prion infection retain
their prior eligibility. Deathmatch frag accounting remains exclusive to that
mode. Existing earned bits and partial progress are preserved: old profiles do
not distinguish earlier solo and team contributions, so there is no invented
retroactive subtraction. The SSACHV01/02/03 codec is byte-identical.

Titles, using the user's **previous display numbers**:

| Previous # | Title | Reference |
| --- | --- | --- |
| 02 | Gotta Kill 'Em All | Pokemon collecting slogan |
| 04 | Are you not entertained? | Gladiator, requested wording |
| 05 | Bad Boys | Buddy-action film |
| 08 | Hail to the King, Baby! | Duke Nukem |
| 10 | Guns. Lots of Guns. | The Matrix |
| 13 | The Fast Encounter | Serious Sam encounter-title riff |
| 16 | You Shall Not Pass! | Gandalf's barrier defiance, used ironically |
| 17 | Bogus Detour | Serious Sam's Bogus Detour, requested shortening |
| 18 | Unlimited Power! | Palpatine, for voluntarily strengthening a boss |
| 20 | Shooting Blanks | Requested title; description is only the ten-shot requirement |

The Prion description says “Classic gameplay mode.” Extras and host co-op
settings now label the selector **Gameplay: Original / Classic**; the Extras
label is also updated in German and French. HUD style remains independently
named. Settings values, host rules and control behavior are unchanged.

Four production files change: achievements.c, achievements.h, menu.c and
menu_multiplayer_rows.inc. Icons/palette/frames, hidden placeholders, toast
animation and FIFO queue code are unchanged. Queue capacity automatically follows
the live catalogue count. No gameplay/world, renderer, audio, save or wire change.

Both normal Release executables build and pass tracker (14,404), storage (58),
achievement menu (4,151,523), native frontend (10,345,622 main / 5,524,849 no-Vulkan)
and multiplayer-menu checks. Focused fixtures cover 1/2/16-player co-op exclusion,
mode-change baselines, singleplayer thresholds, preserved boss species, retired
bit round trips, chapter completion and unchanged queue behavior. Linux component
ASan/UBSan/leak runs pass 14,404 tracker and 1,578,589 menu checks.

Main/no-Vulkan produce 157/121 captures, including 90/54 gameplay images identical
to their prior counterparts. All 121 shared captures match across builds. Each
build has 33 expected changed UI images and six removed boss captures. The five
concealed detail screens remain exact. All 18 review icons match the native toast
pixels; artwork is unchanged. Six root profiles match the before hashes.

Evidence and before/after sources/executables live in
`build/achievement-revision-2026-12-27`, with reference links in references.json
and a complete review in review/achievements.html. Display numbers 11 onward now
shift by two; the review retains the previous number for comparison. Saved IDs
do not shift. Earlier evidence and review galleries remain historical.
This is focused component/frontend validation, not a full campaign/network,
physical-display, full-engine sanitizer or measured-performance claim.
