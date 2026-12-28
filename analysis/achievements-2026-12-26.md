# Local achievements and native icons — 2026-12-26

Options > Extras > Achievements adds 28 persistent awards spanning campaign,
co-op and deathmatch. The original menu fonts, seven-row scroll helper, pointer
geometry, vertical grid and bottom margin are reused. A detail page shows full
requirements and progress. Every award has distinct native 16x16 art, an opaque
square bronze frame and a shared eight-color palette. The original ROM pickup
frames were inspected for chunky highlights, dark edges, red health items and
metallic shading. The objects are newly authored, not replacements of game art.
Locked badges use the same palette with a muted mapping. The detail page renders
the same sprite at 2x; the list and notification use it at 1x.

Names include references to The First Encounter, The Second Encounter, Mental,
and Sam's dialogue. The user-provided dual-gun wording is used for the second
Colt. Short dialogue references were checked against
[Wikiquote](https://en.wikiquote.org/wiki/Serious_Sam), the
[Xbox dialogue index](https://www.101soundboards.com/sounds/1697777-i-wont-pass-by-lets-fight/video/player),
and the [Serious Sam 4 review's Kleer line](https://www.golem.de/news/serious-sam-4-im-test-aaaaaaaaaaaaaaaaaaaaaah-2009-151193.html).
The SS2 time reference is supported by its
[dialogue page](https://www.imdb.com/title/tt0485485/characters/nm1693508/).
Some names are allusions rather than verbatim quotations; requirements stay
plain and factual. Long detail headings use the original smaller font to display
the complete name. Renaming changes no achievement ID, save bit or unlock rule.

The portable catalogue/tracker observes snapshots; it never alters simulation.
Local weapon serials, inventory and frags are separate from campaign enemy kills,
which explicitly count the team's shared kills in co-op. Baselines exclude old
world counters, repeated ticks cannot double count, and retries/world changes reset
attempt tracking. A frontend co-op session ID remains stable across network respawn
generations, retaining shot/time tracking and detecting dead-to-alive transitions.
Observers reacquire borrowed checked worlds before and after owner operations;
no world pointer escapes into achievement state. God mode disqualifies the attempt.

Completed campaign levels require a living local player. The twelve-bit base
campaign mask is independent of custom campaign levels. Difficulty and cosmetics
do not restrict awards. Existing campaign completions are not retroactively
imported. Local unlock state is not sent to other peers or a platform service.

Persistence is a separate strict 64-byte SSACHV01 profile, normally
`achievements.dat`, or `<--save-file value>.achievements`. Existing campaign,
settings, audio, controls and network formats remain unchanged. Atomic replacement
uses a nonblocking per-file lock, latest-file delta merging and flushed temporary
writes. Periodic saves are ten seconds apart; unlocks request a save on the next
main-loop iteration, and shutdown attempts a final save. Failed writes retain
pending in-memory progress. Invalid files are preserved with saving disabled for
that session. Campaign Clear Data leaves achievements intact.

Notifications are queued, last 3.5 real-time seconds each, and use the existing
SsaUiOverlay composition path. Text/icon pixels are rasterized once per unlocked
award, then reused. They share the scoreboard overlay without dropping its tint,
and are suppressed while menus/pause screens are active. Vulkan remains resident;
there is no notification-driven readback or frame wait. GBA and Software retain
their existing composition paths, and the App remains static.

Validation evidence is retained under `build/achievements-2026-12-26`. The first
menu fixture attempted scrolling before the existing deferred draw-page handoff;
the revised fixture waits one ordinary step, retaining its scrolling assertions.
The first isolated sanitizer menu link omitted multiplayer_config.c; the corrected
link includes the same source as the production menu library. Both diagnostics,
the first icon designs and the framed revisions remain archived. See the companion
validation JSON for completed checks and exact build results. These are focused
functional/rendering/component checks, not a complete campaign playthrough,
physical-display/controller/LAN/listening test, full-engine sanitizer or FPS claim.


Final validation: both Release games rebuilt. Nineteen focused regression runs
pass, including the existing co-op lifecycle/renderer fixture. After the requested
series-reference text changes, both builds additionally pass 1,592 tracker checks,
4,614,239 menu/capture checks and 15,516 / 10,515 frontend checks. All 61 final
achievement menu captures match between builds. Linux ASan/UBSan/leak checks pass
1,592 tracker and 2,271,717 final-menu assertions. The notification fixture checks
all available renderers, exact opaque panel pixels and unchanged Vulkan readback
statistics. All 526 protected inputs and 557 prior sealed artifacts match.
