# Ten empty Time Strikes

Achievement20 (stable ID37) is now **I See No Dead People**, requiring ten accepted
Time Strike gestures without a target. Description: "Fire Time Strike without a
target 10 times. All that hand waving, nobody home." The title twists Sam's
["I see dead people" line](https://gamefaqs.gamespot.com/boards/961109-serious-sam-hd-the-first-encounter/53047696?page=1),
itself a [Sixth Sense reference](https://www.eslnotes.com/movies/pdf/the-sixth-sense.pdf).
The icon and the other19 achievements are unchanged.

The existing local observer increments once on the accepted gesture's firing
edge. Held animation frames, repeated render/poll observations, targeted shots,
dead players, initial mid-animation baselines and disqualified attempts add no
progress. The counter is cumulative across sessions and applies in solo, co-op
and deathmatch. The shared refresh logic awards at10. Already-earned unlocks
remain earned and display10/10 without inventing historical counter values.

`SsaAchievements.time_strike_blanks` is a separate saturating counter. Retired shot,
death and level counters are not repurposed. The 64-byte profile gains version
SSACHV03: offset52 contains the new counter; bytes56..59 remain reserved. Original
V1/V2 layouts, strict validation and exact roundtrips remain. Profiles stay in an
old version until actual new counter progress requiresV3. Concurrent sessions
merge only uncommitted deltas through the existing atomic storage path. No user
profile is reset or written by this task, and no gameplay/network format changes.

The award remains secret. Its list row now observes the same concealment rule as
its detail page, preventing the new0..9 counter from exposing a hidden requirement.
After unlock the name, description and progress display use the ordinary menu.
Only three production files change: the achievement header/implementation and
the achievement menu include. Animation and every renderer remain unchanged.

Both normal Release games are rebuilt. Each passes12,288 tracker assertions,
58 atomic-storage checks and4,517,096 menu assertions. Main/no-Vulkan frontends
pass10,344,742/5,523,969 assertions, including1,000 native gameplay ticks containing
ten separate empty gestures: no unlock through the ninth, unlock at the tenth,
and unchanged ammo/real-shot counters. Existing renderer/overlay checks pass.
Linux ASan/UBSan/leak components pass12,288 tracker and1,713,750 menu assertions.

Evidence, before/after sources/executables and a refreshed review gallery are in
`build/time-strike-achievement-2026-12-27`. The previous review remains historical.
Image comparisons and root-profile hashes are recorded in the validation JSON.
This is focused component/native validation, not a full campaign, physical-input,
live-network, full-engine sanitizer or FPS claim.
