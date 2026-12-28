Host multiplayer menus and co-op rules, 2026-12-23.

Multiplayer no longer contains a Renderer row. Each player selects and persists
their renderer through Options > Graphics. GBA, Software and capability-gated
Vulkan remain available. The optional Arena selection row remains intact.

Host Co-op now has Campaign / level, Players, UDP port, Settings and Create lobby.
Campaign / level opens a campaign list and then that campaign's level list.
Browsing and cancelling retain the previous committed selection. The deathmatch
Map row opens a separate list containing the four original maps and enabled
loaded arenas. Both lists support keyboard/mouse selection and six-row paging.

Both host modes expose Vertical aim, Third-person, Jump and Enhanced weapons in
Settings. Only co-op exposes Friendly fire. Co-op defaults preserve the previous
behavior: third-person and jump permitted, vertical aim and enhanced weapons off.
Guests adopt the host policy through checked content admission; there are no
guest rule controls. GBA input retains autoaim while PC clients may use pitch
when the host permits it. Enhanced co-op weapons reuse the native alternate
controller, including second-Colt pickup, reload, shotgun behavior and inventory
carry. Renderer selection remains local to each peer.

SSACSP01 and SSACSP02 packages remain supported. SSACSP03 binds the four host rule
bits and starting level into the prepared package identity. The existing lobby
and transport layouts remain unchanged. Legacy zero-extension inputs still emit
byte-identical SSACMD01 rows. SSACMD02 adds bounded pitch, aim mode, reload and
Colt variant input, including mixed legacy/extended bundles through 16 players.
Canonical state includes the new gameplay state only for the explicit rule
package version. Ordinary default-policy campaign digests retain their prior
format.

This completes the host menu/settings changes and removal of the multiplayer
renderer row. The separate base-campaign adapter is still pending: Advance
Remake Egypt/Rome entries are not playable co-op campaigns. No lossy original-map
import was introduced, and the prior partial catalog report remains historical.

Evidence is kept in `build/host-menus-2026-12-23`; the final machine-readable
result is `analysis/host-menus-validation.json`. Failed initial build/test logs
and all 900 before snapshots are retained. Initial profile changes in
`settings.dat` and `save.dat.mods` occurred while the pre-existing game session
was open; their timestamps and hashes are recorded in `protected-drift.json`.
Their current contents were retained. The dated regression wrapper captures a
fresh baseline of all 524 protected files and retains the original verifier's
full equality assertions, without exclusions or changes to old reports.

These are controlled native, hidden-window and UDP-loopback checks. They do not
establish physical display/LAN behavior, audible output, a new FPS result or
full-engine sanitizer coverage.

Main Release, isolated campaign acceptance and SSA_VULKAN=OFF builds pass.
Both focused Windows variants pass 35,113 host-rule assertions, all 16 policy
combinations, two render observers, mixed command bundles up to 16 slots,
enhanced pickup/carry/retry/respawn and the actual host/guest menu flows. The
legacy command suite passes 1,935 rounds and 17,415 canonical batches, including
391 rejection checks and its original byte-exact packet vector.

The frozen rendering gate passes 38 CTests, eight multiplayer renderer cases,
pause/menu/transition checks, GPU synchronization checks and exact GBA/Software/
Vulkan before/after captures. Six fresh 2/4/16-player campaign teams, both
Friendly fire settings and packet faults, finish in 3,208 ticks with matched
peers. Their observations and boundary digests also match the prior catalog
gate exactly. All 524 protected files match the fresh pre-gate baseline.

Nine additional weapon checks pass. Rocket, cannon and Prion co-op suites each
retain 44 observer/map cases and 31,680 single-player baseline steps. The direct
sprite-bound, aim and special-weapon checks pass, including the Vulkan-disabled
sprite-bound fixture. These are fresh replays of the retained sealed packages;
the historical fixture packages were not regenerated or overwritten.

Linux ASan/UBSan/leak checks pass the same 35,113 host-rule assertions, 540 loaded
catalog/package assertions and 1,935 legacy command rounds without diagnostics.
This includes controlled native simulation and lifecycle coverage; it is not a
full-engine or physical-network sanitizer result. Existing Linux portability
flags are recorded in the sanitizer report.

Rebuild main Release, the isolated `tests/coop_acceptance` project and the dated
Vulkan-disabled targets before verification. The dated `run-focused.py` accepts
`--native` and a fresh `--evidence-dir`. `run-regression.py`, `run-weapons.py` and
`run-sanitizer.py` record the other checks; select fresh output/baseline directories
when replaying their commands so the sealed evidence is not overwritten. Keep
the broad gate and other UDP fixtures sequential because the legacy deathmatch
test uses port 24791. `manifest.json` seals the final reports, logs, changed-source
snapshots and executables. All 900 before snapshots and 1,217 prior catalog
historical artifacts remain byte-identical.
