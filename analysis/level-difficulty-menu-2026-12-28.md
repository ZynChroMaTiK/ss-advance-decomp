# Select Level difficulty records — 2026-12-28

Select Level now uses left-aligned level names and a right-aligned highest
completed difficulty for the selected Original/Classic gameplay mode. Base and
custom campaigns share one row renderer. Names start at x24, results end at x216,
and the scrollbar remains at x224. The seven-row viewport, y32 start, title,
bottom margin, hidden locked base levels and visible locked custom levels remain.
Long names use the existing measured text fitting. Clicking either column selects
the row; scrollbar clicks still only browse.

Original labels come from the localized ROM difficulty names. Classic shows its
six existing difficulty names. Selected values are white, other values yellow,
and locked custom rows remain dimmed. A dash means no recorded result. Existing
achievement Mental masks supply exact base Classic Mental results as a read-only
fallback. Generic completion and Serious unlock masks cannot distinguish the
gameplay mode, so no other historical difficulties are inferred or migrated.

`save.dat.difficulty` (or `<explicit save path>.difficulty`) is a separate
`SSABEST1` sidecar. It stores up to 256 campaign identities, 16 levels per campaign,
and independent Original/Classic best values. Zero means unknown; other values
are the corresponding difficulty index plus one. Lower/equal completions cannot
reduce a best result. Strict version, length, checksum, duplicate-key, level-count,
value and unused-slot validation rejects malformed files without replacing them.
Existing profile, achievement and Serious-unlock formats remain unchanged.

The existing shared completion hook records base singleplayer, custom singleplayer
and checked co-op results with their actual gameplay policy and difficulty. It
retains the existing campaign/mid-run mode-change eligibility guards. Win32 writes
reload under a lock, apply only the current completion, then atomically replace
the sidecar. Stale sessions cannot restore progress after Clear Data. Unreadable
sidecars are preserved until an explicit clear. Clear Data also clears these new
records. README backup and save documentation includes the sidecar.

Both normal Release executables were rebuilt and installed. Per-build checks
passed: 1,881 record/codec assertions; 537,935 menu assertions; 83 profile-I/O
assertions; 77,018 native-menu assertions; scrolling/multiplayer navigation;
601,839 profile/menu assertions and 108 launches; and a normal-input singleplayer
completion with 40 disk/profile checks. Achievement/frontend checks passed with
11,959,537 assertions in the main build and 6,601,025 without Vulkan. The broad
main co-op frontend passed with 84 renderer, 140 residency and 686 borrowed-world
checks. A separate co-op progression run exercised all six Classic difficulties
and Original completion through controlled real exit scripts, checking both
players' per-level results and mode separation. It is not a manual playthrough.

All 14 menu captures and 86 shared frontend captures match between builds.
English, localized and custom layouts were inspected. The standalone record
component passed 1,881 assertions under ASan/UBSan/leak detection on an unchanged
retry. The initial ASan launch emitted repeated DEADLYSIGNAL and hung; its cause
is unestablished and the log is retained. The initial stale six-row profile test
and incorrect no-Vulkan runner argument are also retained, alongside corrected
passing runs. No production assertion or deadline was removed.

Evidence, before/after source and game binaries, hashes, captures and logs are in
`build/level-difficulty-menu-2026-12-28`. The before copy of
`tests/test_profile_win32.c` comes from the published release source rather than
a pre-edit root byte snapshot. Eleven root data/asset hashes were checked. Four
progress/score files changed while the user's game was still running, before the
final tests; their current contents were preserved. Final test writes use fresh
evidence paths or disabled storage. No renderer, world, audio, asset or wire
semantics change; static App and 60 Hz simulation remain. No full CTest,
full-engine sanitizer, manual full-campaign, physical input/display, LAN or
measured-FPS claim. No commit, push or release was performed for this change.
