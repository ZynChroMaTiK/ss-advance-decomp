# Retire Ridin' Solo and I'm Doing My Part! — 2026-12-27

Removed both achievements from the active catalogue, completion observation,
menu, progress/count queries and notification queue. There are now 22 active
achievements: 14 regular and eight hidden. Saved IDs 25 and 27 remain explicitly
reserved and are never reused. Existing earned bits survive loading, merging
and writing without contributing to the active count or generating a popup.
The profile remains 64 bytes, ID limit remains 44, and codec source is unchanged.

One-player co-op still tracks chapter completion, par times and Mental completion;
the team-completion award still requires at least two players. Deathmatch wins
and frag awards retain their prior behavior. No simulation, renderer, audio,
multiplayer rule or wire-format code changed. The queue's existing fixed capacity
follows the active catalogue count automatically.

The two unused embedded icon entries are removed. Their editable PNGs are archived
under `assets/achievements/retired/` with metadata; all 24 PNG byte sequences are
preserved. The 22 remaining editing filenames are unchanged to avoid disrupting
open edits. Current dense menu numbers are recorded in `index.csv` and
`manifest.json`; the working preview uses those numbers. User edits, including the
previously unimported Shooting Blanks PNG, were not imported or overwritten.

Both main and Vulkan-disabled Release games and four focused checkers rebuilt.
Each build passes 17,810 tracker/queue/codec checks, 62 storage checks and
4,882,685 menu checks. Frontend checks pass 10,346,293 main and 5,525,508 no-Vulkan
assertions. Regression cases cover both retired bits across all four profile
versions, exact re-encoding, refresh/events/merge/queue exclusion, old and fresh
one-player co-op completion, 2/16-player team completion, and all combinations
of deathmatch win/zero-frag finish. The frozen historical profile bytes remain
unchanged; expected active counts reflect only these two retirements.

All 79 menu captures match between builds. The 66 retained detail/toast captures
match the preceding 24-achievement review exactly; no captures exist for IDs
25 or 27. The 58 shared frontend captures match cross-build, and all 96 main
frontend captures match the saved 23-award intermediate. All 22 review icon
exports match current native toast pixels and their prior artwork. Six root
profiles retain their before hashes.

The original 24-award baseline and passing 23-award intermediate are preserved in
`build/achievement-retire-solo-2026-12-27`. The final two-removal evidence, sources,
binaries, checks and refreshed review are in
`build/achievement-retire-two-2026-12-27`. The review is
`review/achievements.html` within that directory, and machine-readable results
are in `analysis/achievement-retire-two-validation.json`. Earlier reviews and
evidence remain historical. This is focused achievement/frontend validation,
not a full-campaign, physical-input/network, sanitizer or performance claim.
