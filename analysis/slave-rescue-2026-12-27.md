# Slave Compound rescue encounter

Achievement 18 (stable ID 34) is now **Dicks Out for Harambe**, as requested.
Its description, icon, unlock route, profile encoding and hidden presentation
are unchanged. Both Release games were rebuilt. Each achievement menu checker
passed 5,248,266 checks; all 85 captures match across the Vulkan-enabled and
disabled builds. The full title fits the notification. The six user profiles
match the saved baseline. Evidence and the updated 24-icon HTML review are in
`build/slave-rescue-2026-12-27` (`rename-validation.json`).

The user specified doors in sectors **86, 4, 8, 20 and 25**, opening only the
closed ones. The rescue is implemented in shared native singleplayer/base co-op
level logic. It uses the achievement's live, consecutive, bounded 66 → 47
route, with intermediate sectors allowed. It works in Original and Classic
gameplay, without consulting achievement progress or eligibility. It can spawn
on entering sector 47 before the player has finished falling.

A normal Gunrilla spawns in the lower courtyard near door 86, preferably at
(768, 256). Five nearby alternatives avoid players/other bodies. Admission
checks sector 47, walls, floor and headroom using its normal 90-unit radius and
138-unit height. The existing script pool, activation delay, ROM definition,
difficulty, AI and combat remain responsible for the enemy. A non-group tag
keeps its death separate from the original encounter counters. Full allocation
or occupied spawn points retain a pending request for a later simulation tick.

Only one rescue enemy can be active across the team. Its death unlocks and
commands OPEN on selected movers whose opening flag is clear; selected doors
already opening/open and every other door are untouched. The usual mover
animation/sound path is used. Removal without a witnessed death does not open
doors; it retries the encounter. If selected doors are closed again later, a
fresh shortcut can create another rescue, even after achievement unlock.

New base co-op descriptors use **SSACOR14**, binding the repair to content
identity. The existing packed word contains rules in bits 0–15, difficulty in
16–23, balance revision in 24–30, and explicit difficulty in bit 31. Implicit
Normal uses zero difficulty bits. Existing COR01–13 packages keep their old
behavior and byte-identical relaunch representations. New rescue state is
included in the canonical digest only for the new policy. Updated peers are
required for newly hosted base campaigns; lobby packet layouts are unchanged.

Validation:

- Both Release games rebuilt; dedicated rescue suite passes **57,689 checks**
  per build: all Original/Classic difficulties, real movement and normal combat,
  all 32 door combinations, repeated escapes, duplicate suppression, world
  capacity retry, safe alternative placement, slot removal, pause, simultaneous
  co-op jumps, and matching observer digests for 1/2/4/16-player worlds.
- Existing achievement tests pass **18,167** checks and hidden gameplay tests
  **109,547** checks per build. Main original-campaign regression passes
  **420,876** checks, exercising all **116** original scripts.
- The co-op difficulty suite passes **2,407** checks. Its old malformed-format
  fixture used version 09, which is now a valid legacy format; that fixture now
  uses a non-version character. The strict rejection assertion is unchanged.
- Six user profile hashes remain unchanged. No ROM, artwork, renderer, audio,
  save or achievement encoding changed. The simulation remains 60 Hz.

Evidence lives in `build/slave-rescue-2026-12-27`; preserve all earlier logs.
Initial fixture diagnostics exposed cleared movement flags, a signed16 overkill
wrap from an excessive synthetic hit, a corpse obstructing a repeated test jump,
the revision API's nonzero-revision requirement, and digest rejection while
paused. The final fixture retains movement flags, uses a bounded lethal hit,
uses separate clear ledge positions, calls the matching launch API, and compares
the canonical state before pause/after resume. No production assertions or
gameplay deadlines were relaxed. The prior pending-door report is archived.

These are controlled native fixtures, not physical-display/LAN, full manual
campaign, listening, performance or full-engine sanitizer claims.
