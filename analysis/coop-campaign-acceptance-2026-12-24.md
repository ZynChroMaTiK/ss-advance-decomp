# Original co-op campaign input acceptance — 2026-12-24

All twelve original Serious Sam Advance levels now complete consecutively in
the one-player and two-player co-op input fixtures. This closes the earlier
eleven-level solo/seven-level team validation gap for the settings below.
Only three test-driver files changed. Production game code, game executables,
renderers, ROM, packs, saves and network/save formats were not changed.

## Accepted evidence

| Run, in both Windows build variants | Completed levels | Recorded simulation ticks | Wipes/retries | Individual respawns | Final health |
| --- | ---: | ---: | ---: | ---: | --- |
| One-player co-op | 12 | 171,021 | 2 | 0 | 66 |
| Two-player co-op | 12 | 182,965 | 3 | 19 | 28 / 94 |

The Vulkan-enabled configuration and a fresh `SSA_VULKAN=OFF` build produce
byte-identical per-level JSON outcomes, including failed attempts before normal
retries. The rebuilt main checker also reproduces both standalone final-level
results. Linux ASan/UBSan with leak detection passes those standalone one/two-player
final-level cases, with the same parsed outcomes as Windows: 14,992/15,037 ticks.
These sanitizer runs are not full-campaign or full-engine sanitizer acceptance.

Both complete campaigns start at level 0 and use Friendly fire off and host rules 7
(vertical aim, third-person permission and jump; enhanced weapons off). The
two-player fixture owns two independent worlds with canonical observers 0 and 1.
It compares step results every tick, digests every 60 ticks and at exits, and
lifecycle results. These are headless checked-session tests, not UDP/LAN tests.
All existing 30,000-tick attempt limits, three-retry bounds, real exits and
COMPLETE-status checks remain. Movement, fire, Use, weapon selection and explicit
respawn/retry/advance calls are ordinary production APIs. Inventory is earned
and carried through the complete sequence; no grants, relocations, script
enqueue, hazard changes or completion injection were added.

## Driver corrections

- Team formation now respects escape movement and uses actual jump input when
  following across lifts. An unarmed player approaches within chainsaw reach.
- The final-level driver takes nearby armor while aiming, permits supported
  jumps, and searches all reachable remaining enemies instead of a short radius.
- During spawning, timed wave pauses and waits on owned combat groups, navigation
  avoids unvisited script sectors. Useful group supplies remain collectible.
  The driver does not equate a nonempty VM queue with an unfinished fight.
- Read-only diagnostics retain positions, inputs, weapons, script waits and
  remaining actors when a run fails.

The supply-group 12 counter initially looked like a port defect: after collection
the actors were gone but the counter stayed at 2. Read-only inspection of the
original pickup/destruction call chain showed the same removal policy. The
onward door was already open. The successful unchanged-engine runs confirm that
waiting for every VM entry to retire was the driver's mistake. No pickup or VM
counter repair was made. Keep `original-pickup-call-audit.txt` and the diagnostic
failure as evidence; changing those counters would change original behavior.

## Preservation and limits

Evidence is in `build/coop-campaign-acceptance-2026-12-24/`. It includes six before
snapshots, diagnostic replicas of both historical failures, frozen candidate
sources/executables, unsuccessful runs, the first compile diagnostic, the explicit
not-run team04 marker and final passing logs. Unused candidates are not accepted
tests. `final-driver.patch` records the three test-file changes. The 524 protected
inputs match. Of 6,062 previously sealed live files, only the three test files,
main checker executable and this new AGENTS milestone differ; archived reports
and before files remain intact. `seal.py --check` only reads and verifies hashes.

Full original campaigns with 4/16 players or Friendly fire on remain unverified.
Earlier renderer/menu/network gates remain historical snapshots; no new broad
CTest, FPS, physical display/LAN/listening or full-engine sanitizer claim is made.
Heavy-scene GPU performance and broader transition grouping remain separate work.
