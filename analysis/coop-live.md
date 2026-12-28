# Private owned co-op network execution

The 2026-12-16 milestone connects the [session owner](coop-connection.md) to the
[admitted UDP relay](coop-relay.md). Explicit live constructors now own the native
world and execute agreed command batches. Entry 17 remains partial and overall
delivery remains **17/18**; this is not a player-facing co-op mode.

## API and ownership

`ssa_coop_connection_host_live/join_live` opt into the existing v2 relay protocol.
The original `host/join` constructors retain frozen v1 admission behavior. Both
modes use the same fresh-session construction, authored full roster, lifecycle and
Friendly fire settings, cancellation checkpoints and ownership rules. Package
input may be released after open; the immutable ROM remains borrowed until close.
No package, asset, save, arena protocol or UI format changes.

`entry` remains the immutable admitted snapshot. `current` records the last
validated native generation, tick, status and rules; cached relay state remains
available after transport closes. The native pointer is borrowed only for drawing
and inspection. No raw session mutator is exposed. Calls and drawing remain
serialized on one owner thread, with reentrant mutation rejected.

## Submit, execute and stop

Polling never executes gameplay. Explicit `submit` and `step` require the exact
current generation/tick; stale calls reject before transport polling. Each polls
transport and verifies native idle bindings, expected metadata, pause/error/
finished state and matching relay epoch, tick, roster and local slot. Invalid
local command values reject without advancing or stopping a healthy connection.

`step` returns zero while waiting. Once a complete agreed batch is available, it
takes that batch and executes the native session exactly once. Before acknowledging
the relay round, it verifies tick advancement by one, stable world address,
unchanged identity/rules/generation and the expected active or fatal status.
One call commits at most one tick. Repeated old tokens cannot replay it.

Unexpected native rejection, pause, execution error or failed postconditions stop
the connection. There is no rollback or replay: `current` remains the last
validated snapshot, and a failed native call may have partially changed the
retained world. If native execution succeeds but relay acknowledgement fails,
the accepted native tick remains recorded. First failures retain their reason.

A committed fatal tick returns two and closes transport; counter exhaustion also
stops. This is a **local terminal stop**, not coordinated death or team retry.
Other peers may stop at an earlier tick. All later mutations reject, while the
world remains inspectable. Close disconnects first; a busy native cleanup retains
the complete handle for another close attempt without replacing an earlier stop.
There is no inferred respawn, retry, map advance or reconnect.

## Validation

The [Windows/native gate](coop-live-validation.json) passes:

- 36 teams, 264 observer worlds and 25,344 owned-versus-direct ticks across 2/4/16
  players, two maps, both Friendly fire settings and ROM/full 110/sparse 55 banks.
- Reverse guest slots, real loopback UDP with DATA/ACK loss and duplication, host
  consumption delays, 1,056 guards and 792 Original/Software/Vulkan draws.
- 348 cancelled opens and 3,894 callback checks, erased/freed package input
  copies, 69 retained failed closes, 18 local fatal stops and 18 departures.

The maps contain movement/events without enemies. Same-observer direct-input
references and existing partial gameplay fingerprints are test comparisons, not
production cross-peer checksums or an independent single-player oracle. Controlled
private void floors and positions force local fatal stops; guests deliberately
remain one tick earlier. Tick/pause/error/query/finished edits exercise guards.
These are synthetic-clock loopback fixtures, not uninterrupted campaigns or
physical LAN/router/internet tests.

The [owner sanitizer gate](coop-connection-owner-validation.json) passes strict
GCC, ASan, UBSan and leaks: 48 legacy cases, 64 live cases, 312 rejected reentries,
18 native-step calls, 104 released worlds and 68 released transports. It uses
detached native and relay service doubles for construction failures, cancellation,
exact-once execution, invalid postconditions, failure retention and cleanup;
it does not sanitize the full native engine or provide network gameplay proof.

All 68 Windows executable targets build. The runner's `--audit-only` mode checks
current source, executable and input digests, owner sanitizer evidence and the
preceding relay/regression evidence chain.

The affected combat, boss, lifecycle, admission, connection, command and audio
gates were rerun successfully. All 14 replacement-bank suites pass, as does combined
Windows output with 264 observer cases, 14,060,256 matched PCM frames and nine muted
real-device runs. The final chained source/executable/input/sanitizer evidence
audit passes. All 55 backend files still match both packaged distributions.

## Remaining work

The [verified owner](coop-checked.md) adds simulation checksums, local input sampling,
synchronized respawn, team retry and campaign advancement. Gameplay music, native visual effects,
audio/frontend scheduling, launch and end-to-end co-op campaign validation also
remain. The single palette, existing working features and 33 exclusions are
preserved. Asterion, installed packs, ROM and saves are unchanged.
