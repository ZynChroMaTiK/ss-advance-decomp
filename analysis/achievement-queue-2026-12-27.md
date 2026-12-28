# Achievement notification queue — 2026-12-27

The frontend already drew one notification, but its pending bitmask selected the
lowest achievement ID next. A later low-ID unlock could therefore overtake an
earlier award. Pending notifications now use a bounded FIFO shared by the existing
singleplayer, deathmatch and co-op scene path.

Each popup keeps the existing 3,500 ms wall-clock duration. New arrivals append
without replacing or restarting it. Simultaneous unlocks use catalogue order.
The queue holds all 20 achievements and suppresses duplicate queued, active and
previously displayed IDs during the App's lifetime. Retired/unknown IDs are
ignored. A head is removed only after its foreground and initial animated frame
are successfully prepared; a preparation failure leaves it available for retry.
A delayed frame starts the next pending popup with a fresh duration, rather than
expiring unseen entries to catch up. Empty event calls return without scanning
the catalogue.

Existing menu/intermission/leave-confirmation suppression and active wall-clock
expiry remain unchanged. Pending entries survive those screens and session
changes within the running App. As before, notification state is not persisted
across process exits. Achievement progress, requirements, icons, names, hidden
states, profile formats and the animated background are unchanged. No sleeps,
per-frame allocations, simulation/network clock changes or render deadlines were
added. App remains static.

Production changes are confined to `include/ssa/achievement_queue.h`,
`platform/win32/game.c` and `platform/win32/game_achievements.inc`. The portable
achievement test and native frontend test cover full-capacity bursts, rotated
arrival orders, interleaved dequeue, duplicates, invalid bits, exact expiry,
active-popup stability, suppression, preparation retry and delayed frames.

Both normal Release executables were rebuilt. Each passes 14,713 portable
achievement assertions, 58 storage assertions and 4,517,096 menu assertions.
Native frontend checks pass 10,345,611 assertions with Vulkan and 5,524,838 without
Vulkan. The existing GBA/Software/Vulkan matrices retain exact pixel oracles,
animation timing, scoreboard composition and device-residency checks.
All 163 main and 127 no-Vulkan captures match their prior counterparts exactly;
all 127 shared cross-build captures also match. Six root profiles are unchanged.
Linux ASan/UBSan/leak checks pass 14,713 tracker/queue and 1,713,750 menu assertions.

Evidence, before/after sources and executables, initial passing runs and final
logs/captures are in `build/achievement-queue-2026-12-27`. Machine-readable results
are in `analysis/achievement-queue-validation.json`. Prior reports are historical.
This is focused component/frontend validation, not a physical-display, live
network, full-campaign, full-engine sanitizer or measured-FPS claim.
