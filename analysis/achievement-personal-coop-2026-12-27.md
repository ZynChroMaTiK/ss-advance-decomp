# Personal co-op achievements and catalogue changes — 2026-12-27

Achievements 01 and 02 now also progress in co-op, using only the observed player's own enemy kills. This supersedes their earlier singleplayer-only restriction. Original singleplayer accounting is retained.

The shared native combat observer records each actual alive-to-dead enemy transition by source/owner, with independent Prion and Time Strike provenance for indirect kills. It ignores nonlethal hits, repeat corpse hits and unowned enemy infighting. These per-player counters are presentation telemetry, excluded from canonical checked digests. The frontend selects the local slot, never the shared team totals. New sessions/retries establish a baseline without importing old world counters; saved progress remains intact.

Waste of Time (24) now unlocks in singleplayer when Time Strike is successfully inserted on a living kamikaze, without requiring its death. Native tests cover both weapon modes, a surviving kamikaze, another enemy type and repeated projectile steps. Prion, chainsaw-boss and cannon-Gunrilla achievements remain singleplayer-only.

Catalogue text:

- 11: I Am Speed.
- 12: Mostly Harmless — The Hitchhiker's Guide to the Galaxy.
- 14: Assuming Direct Control — Harbinger, Mass Effect 2.
- 16: Planet of the Apes.
- 17: Removed the GBA sentence.
- 23: Removed the Mental-unlock sentence from the description. The actual unlock requirement and shirtless swatch remain unchanged.
- 24: Use Time Strike on a kamikaze.

Six production files and four existing test files changed. IDs, profile encoding, icons, notification queue, gameplay damage/rewards, rendering and networking formats are preserved.

Both Release games rebuilt. Each build passes 18,167 achievement checks, 62 storage checks, 2,636 native combat checks, 109,547 hidden-gameplay checks, multiplayer menu checks and 5,248,266 achievement-menu checks. Frontend checks pass 10,346,293 with Vulkan and 5,525,508 without Vulkan, including each observer slot in 1/2/16-player controlled samples. All 143 shared captures match across builds; 22 unoverlaid world/scoreboard captures match the prior native evidence. All six root profiles are unchanged.

The main build also passes existing co-op damage and blast matrices for 2/4/16 players: 2,325,596 original damage comparisons and 790,704 original blast-target evaluations. These renderer checks require Vulkan and were not run on the no-Vulkan build. Their first attempt rejected an archived package before simulation; the initial package/log remain preserved. Fresh packages generated with the current compiler pass without changing checker predicates, geometry or actor layout.

Evidence, before/after sources and binaries, updated 24-icon review and validation JSON are in `build/achievement-personal-coop-2026-12-27`. Machine-readable summary: `analysis/achievement-personal-coop-validation.json`. Historical reports and AGENTS.md remain unchanged. No physical LAN, manual campaign playthrough, FPS improvement or full-engine sanitizer claim.
