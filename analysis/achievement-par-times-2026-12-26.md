# All-level bonus-time achievement

Replaces the former three-minute **No Time for This** condition with completing
all 12 original Serious Sam Advance levels with bonus time remaining on Normal
or higher. Qualifying levels persist independently across runs and across
singleplayer/co-op. Custom maps and deathmatch do not count. The catalogue remains
16 entries and keeps the existing framed icon.

## Rules and integration

The shared `ssa_completion_par_seconds` accessor reads the same original ROM
table used by the completion tally, at `0x44a610`. Level-order targets in seconds
are `120, 300, 300, 420, 360, 360, 300, 360, 360, 360, 360, 360`.
Credit requires `elapsed_ticks < target_seconds * 60`, matching positive bonus
time; reaching the target exactly does not qualify. Singleplayer reads its full
gameplay elapsed clock. Co-op reads its canonical map tick count, as its HUD
already does; the solo elapsed field is not advanced by checked co-op.
Observation duration and render/poll frequency do not determine the result.
No simulation, network or presentation clock changes.

Native difficulty mapping admits Original Normal/Hard and Classic Normal/Hard/
Serious/Mental, and rejects Original Easy and Classic Tourist/Easy. Eligibility
is latched for the attempt: observing a lower difficulty, even without a new
tick, prevents timed credit until a fresh attempt. Existing god-mode exclusions,
living completion checks, retry baselines and co-op respawn handling remain.

## Profile compatibility

Retire saved ID 23 and append ID 32, without reusing any old bit. Fix active award
counting to retain all 64 bits. The new `par_levels` mask drives progress out of
12 and combines by union during atomic profile merging. Old three-minute flags
and ordinary chapter progress provide no timing/difficulty evidence and cannot
grant the replacement award.

Both profile versions remain exactly 64 bytes. V1 keeps its original reserved
bytes and accepted bit range. V2 adds a 12-bit mask in the word at offset 48,
retains reserved bytes 52..59 and allows saved ID 32. Decode accepts both versions
with strict size, checksum, mask and reserved-byte validation. Encoding retains
V1 byte-for-byte until timed progress or the new ID requires V2. Existing fields
and retired flags survive migration; malformed profiles are never overwritten.
The user's installed profile was not rewritten during validation.

## Validation

Both Release games built successfully. Six focused executables passed in each
build: achievement rules (3,227 checks), storage (44), achievement menu
(3,155,061; 53 captures), native frontend (124,270 with Vulkan / 85,858 without),
native menu (77,018), and native completion (410,217). The native adapter matrix
covers all 12 actual ROM targets, all nine difficulty choices, solo/co-op and
the tick before/at/after the deadline: 648 controlled completion cases, with
byte-for-byte world immutability checks.

Rules tests cover late observation, duplicate completion, cross-run progress,
retry eligibility, difficulty changes, exclusions, the high saved bit and
concurrent mask unions. Codec tests preserve a frozen V1 fixture, exercise V2
round trips, corrupted data and correctly checksummed invalid fields. Native
storage tests migrate a temporary V1 profile and merge concurrent V2 progress.
Linux achievement and menu components pass ASan/UBSan/leak checks (3,227 and
1,119,755 checks respectively). No full-engine sanitizer claim.

All 55 shared captures match between the builds. Against the previous snapshot,
53 of 56 captures match exactly; only the two replacement detail screens and
the locked list showing its new progress change. The retained notification icon
and gameplay overlays match. The new detail screen was visually inspected.
All 527 protected inputs and 1,658 artifacts in the five previous sealed
achievement archives remain unchanged.

Evidence: `build/achievement-par-times-2026-12-26`, including before/after
sources and binaries, build logs, focused checks, captures and preservation
results. `seal.py --check` verifies without rewriting. These are component and
controlled native checks, not a full campaign playthrough, physical input/display
test, full CTest run or performance claim.
