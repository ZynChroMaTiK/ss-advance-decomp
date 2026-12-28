# Slave Compound: sector 66 then 47

The hidden achievement now arms on entry into sector66 and unlocks on the next
entry into sector47. Intermediate sectors are allowed. There are no additional
approach-direction, jump-velocity or landing-height requirements. The old test
required approach from the upper part of49, a particular jump sample and a later
fall below416; it also discarded routes through other intervening sectors.

The shared achievement observer handles solo and local co-op credit. Existing
base-campaign, eligibility, living-player, valid-position, consecutive-tick and
bounded-displacement checks remain. Death or a discontinuity cancels the partial
sequence; a new map/attempt resets it. Loading already in66 does not count as an
entry. A previous visit to47 does not block a later66 -> 47 trip; Herkat's separate
first-visit latch remains specific to Herkat. Entering47 without66 grants nothing.

Only `src/achievements.c` changes production behavior. Both normal Release game
executables have been rebuilt. Each build passes11,307 achievement assertions and
109,547 native hidden-gameplay assertions. The latter includes60 movement cases
across solo and both co-op observers, plus the existing90 boss cases. The24 Slave
Compound movement cases cover upper and outer-strip approaches, walking controls,
entering47 without66 and loading on66. Positive routes unlock on their first47
observation: the upper route atZ417 and the outer-strip route atZ416, without the
old wait to fall below416. All36 prior Herkat movement cases still pass.

Unit coverage includes intermediate49/48/50, direct transitions, prior47 visits,
height independence, duplicate observations, baseline/loading, invalid positions,
death, discontinuities, custom/DM exclusion and attempt/map resets. The new
regression fails the saved previous implementation and passes with Linux
ASan/UBSan and leak detection. This sanitizer claim covers the tracker component.

Fresh evidence, before/after sources and both executables are retained in
`build/slave-sequence-2026-12-27`. Root profile files remain unchanged. Previous
reports and diagrams remain historical; this report supersedes their Slave
Compound trigger descriptions. Gameplay physics, maps, rendering, audio and wire
formats are unchanged. Validation uses controlled native movement, not physical
input, a full campaign or a live network session.
