# Co-op chained audit refresh — 2026-12-22

The current co-op acceptance run and its complete prerequisite audit pass in
`build/coop-audit-2026-12-22/workspace`. The original historical reports and logs
remain in their original locations. No production game code changed.

The [validation report](coop-audit-validation.json) binds 84 chained reports and
1,427 artifact hashes. Its run ledger contains 88 attempts: 81 distinct script/mode
steps ultimately passed, one successful test was repeated, five diagnostic attempts
failed, and one dependent bank run was deliberately stopped. The failures and the
interruption remain recorded; none is relabelled as a pass.

## Fresh campaign acceptance

All 44 Windows peers in six teams completed the three-map fixture. Peers agreed
within every team at the checked boundaries. Original/GBA, Software and Vulkan,
ROM/sparse/full audio banks, individual death and inventory-preserving respawn,
team wipe, explicit retry, bosses, exits and unanimous completion remain covered.

| Players | Friendly fire settings | Ticks per team | Ammunition at the two KILLS observations |
| --- | --- | ---: | --- |
| 2 | Off and on | 3,182 | 5, 4 |
| 4 | Off and on | 3,182 | 5, 4 |
| 16 | Off and on | 3,182 | 5, 4 |

FF-on teams also dropped and duplicated HELLO, ACK, command, checksum and vote
traffic. The original positive-below-25 ammunition predicate and all completion
assertions are unchanged. Historical KILLS values of 98/97 still fail that
predicate; those logs were neither edited nor treated as current passing evidence.
The full acceptance script ran normally, then passed its `--audit-only` mode.

## Two component fixture repairs

The shared enemy packages now use ROM health. Two older component fixtures still
depended on high-health targets that their packages no longer supplied.

* **Prion:** the saturation encounter expected 32,767 but observed 80, correctly
  doubled from the ordinary target's 40 health. Saturation and full-pool cases now
  explicitly set 20,000 health after native spawning. The simultaneous-hit case
  explicitly starts at 60. Existing cap, repeat-hit, overlay, capacity and cleanup
  assertions remain. An untouched-ROM-health check verifies doubling, and 450
  repeated-hit steps assert that converted health never increases.
* **Damage sounds:** a bomb killed the ordinary-health enemy before the required
  hurt cue. This sustained audio comparison now sets enemy health to 30,000 after
  spawning in the audible co-op world, quiet co-op world and independent
  single-player reference. The original nonzero-cue, state and PCM assertions remain;
  an additional end check requires a surviving enemy with matching reference health.

These are controlled component fixtures, not changes to gameplay or the final
uninterrupted campaign runs. Code changes are confined to `tests/test_coop_prion.c`,
`tests/test_coop_damage_sounds.c` and the new audit runner. The runner also
creates the screenshot directory required by the older mod-browser fixture.

## Validation scope

The refreshed chain includes weapons and projectiles, enemy/boss controllers,
death/respawn/progression, audio, renderer observers, networking and the launcher.
Selected results:

* 14 full/sparse sound-bank suites, including the wrong-bank PCM negative control.
* 264 audio-device cases and 14,060,256 matched PCM frames; nine muted waveOut runs
  and injected adapter failures, including retained ownership after failed close.
* Checked audio across 44 peers, and checked-owner tests with 88 advances,
  88 retries, 88 completions, 532 aborted votes and four failed destination loads.
* 401,412 native digests, 8,976 renderer draws, 19,845,120 PCM frames and 44 native
  lifecycle cases. Observer presentation and audio do not alter gameplay digests.
* 18 Linux validation-script runs, including component ASan/UBSan checks and all
  33 native music cases matched against Windows. Leak checking follows each
  component's recorded options; this is not a full-engine sanitizer claim.

Unchanged prerequisite leaf evidence is hash-validated. Historical dates and
partial-feature labels inside older script-generated schemas describe their original
milestones; the new ledger identifies this execution. Component fixtures use their
documented controlled state, while final campaign acceptance uses real clocks and
UDP loopback without live gameplay edits. Hidden windows and muted audio do not
establish physical-monitor, physical-LAN or listening coverage.

There is no new FPS measurement or rendering change. Heavy-scene optimization
remains separate from this audit refresh.

## Preservation and reproduction

The main game executable and all 424 production code files match the preserved
pre-route baseline. The broader current snapshot also verifies all 427 files under
`src`, `include` and `platform`, the ROM, 468 historical reports and 984 historical
fixture/log files. GBA/Original and Software, Vulkan presentation, fixed 60 Hz
gameplay, muzzle/cadence/fuse repairs, static `App`, installed packs, saves,
palette/exclusions and wire formats remain unchanged.

Read-only verification of the current evidence:

```powershell
python scripts/verify-coop-audit.py --check
```

For a fresh replay in this preserved workspace, first rebuild the main Release
project and isolated acceptance target using the existing CMake installations:

```powershell
$auditCMake = 'C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
& $auditCMake --build build/native-windows --config Release --parallel 6
& $auditCMake --build build/coop-acceptance/native --config Release --target ssa_coop_acceptance --parallel 6
python scripts/verify-coop-audit.py --evidence-dir build/coop-audit-rerun --prepare --replay build/coop-audit-2026-12-22/replay.json --seal --check
```

Use a new output directory; preparation refuses to overwrite a workspace. The
runner uses Windows Python, Ubuntu WSL and the existing Linux CMake installation.
`replay.json` retains successful step ordering, including prerequisite audits.
It runs the existing acceptance validator without changing its assertions.

The old default `scripts/test-coop-acceptance.py --audit-only` still points at the
preserved historical evidence. Use the new verifier for the current result. Keep
the dated workspace, sealed report, run ledger, logs, captures and replay plan.
