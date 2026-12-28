# Private admitted co-op UDP relay

The 2026-12-16 milestone connects package/rule admission to the bounded command
sequencer over actual reliable UDP. Entry 17 remains partial and delivery stays
**17/18**. The relay owns transport and command rounds; native worlds remain
caller-owned. The later [owned execution milestone](coop-live.md) connects this
relay to opt-in live connection constructors and explicit steps. Checksums and
synchronized lifecycle operations remain unfinished.

## Protocol and ownership

`ssa_coop_relay_host/join` accepts the canonical fresh-session descriptor produced
by `ssa_coop_agreement_describe`. It validates and copies that descriptor, then
uses `SSACNET2` and transport domain `0x53434f02` on the wire. The 96-byte layout,
full package/ROM digests, map, generation, player count, Friendly fire and lifecycle
policy are otherwise unchanged. Existing `SSACNET1`/`0x53434f01` constructors and
arena domains retain their behavior. No asset, package, source or save format
changed. No ROM/assets are sent, and peers remain trusted rather than authenticated.

The existing reliable D/C/R/S barrier requires the full authored roster of 2..16,
host slot 0 and distinct explicit guest slots. Descriptor matching now records
the transport-peer-to-canonical-slot mapping. Incoming command source identity
comes from this mapping, never from a packet's claimed sender. Extra joins cannot
displace admitted players; a tracked departure fails the attempt.

Command packets become eligible only after that particular peer's S commit has
been queued (host) or received (guest). This permits a fast guest to send its
first input while the host is still queueing other S messages. The host still
requires the full barrier before local submission or batch consumption. Unknown,
premature and datagram application messages fail closed. The older admission-only
API still rejects command messages.

All calls are serialized on one owner thread. The caller keeps the described
native world unchanged until admission, supplies one local command per exact
generation/tick, polls transport, takes a full batch, executes it, and explicitly
commits only after successful native execution. Backpressure retains local input
and pending messages. `take` does not step a world. Paused/rejected native execution
retains the caller's taken batch; unexpected native failure calls `fail`. Fatal
and campaign lifecycle agreement remain unfinished, so callers must stop rather
than invent a next round or independently retry/advance.

## Unequal peer progress

The host relays canonical `SSACMD01` bundles using the existing command format.
Outgoing messages are marked sent only when the reliable transport queues their
exact bytes. A full transport queue leaves them pending for a later poll.

A guest may receive and commit its bundle before the host consumes the same
round. The host therefore accepts at most one validated next-tick input per guest,
and only after that guest's current bundle was queued. Generation must match,
the tick must be exactly current+1, and the ordinary input codec must validate
the whole row immediately. Duplicate buffered input, a farther-future tick,
wrong sender or invalid row fails. At most 15 rows (420 payload bytes) are retained.
After the host commits, those rows enter the newly opened round in canonical
slot order. No missing input is synthesized and no player can run arbitrarily ahead.

Admission retains its absolute 30-second deadline. Each admitted command round
has a separate 30-second deadline, including a taken but uncommitted batch.
Partial traffic and polling never renew it; successful commit restarts it at the
last polled monotonic time. Clock regression fails. Polling is bounded to 32
stream calls, each retaining the admission component's 128-event bound. The first
failure is retained, sockets disconnect, and no automatic reconnect/reset occurs.
The caller must poll before consuming state, even when a batch was already ready.

## Evidence

The [portable relay gate](coop-relay-sanitizer-validation.json) passes strict GCC,
ASan, UBSan and leak checks with actual UDP sockets: 559 cases, 2,816 canonical
batches, 76 guest-ahead observations and 5,153 duplicated reliable packets in the
recorded run. It covers 2/4/16 players, both Friendly fire policies, reverse slot
joins, descriptor ownership, DATA/ACK loss, resend/backpressure, delayed host
consumption, extra joins and departures. It rejects every mutated descriptor
byte at both receivers, wrong nonempty packet lengths through 149 bytes, all
mutated command header bytes, invalid/late rows, own-input echo changes, duplicate
commands, datagrams, pre-barrier commands and invalid buffered future inputs.
Deadline checks include withheld and taken batches. Legacy/arena domain isolation
and first-failure retention are checked. Zero-length application sends are rejected
by the unchanged transport; the standalone codec gate covers zero-length decoding.

The [Windows/native gate](coop-relay-validation.json) repeats the portable matrix
and passes 36 teams, 264 observer worlds, 25,344 relayed-versus-direct ticks,
528 pause/rejection guards, 792 Original/Software/Vulkan draws and 456 guest-ahead
observations. Every team's actual native worlds and same-observer direct-input
references stay alive through admission and execution. It covers two maps, both
Friendly fire settings, 2/4/16 players, and ROM/complete110/sparse55 sound-bank
content. Network polling leaves worlds unchanged; only the test caller executes
the accepted batches and acknowledges their successful ticks.

The native fixtures contain movement/events without enemies. Pause flags and host
consumption delays are controlled test fixtures. Existing partial gameplay
fingerprints compare each world with its same-observer reference; they are not a
production cross-peer checksum or independent single-player oracle. Clocks are
synthetic and sockets are loopback. No physical LAN/router/internet, uninterrupted
campaign, new combat coverage, player-facing launch or full-engine sanitizer proof
is claimed. Legacy admission and standalone command sanitizer gates also pass.

All 66 Windows executable targets build. The affected combat, boss, lifecycle,
audio, connection, admission and command regression gates pass, including all 14
replacement-bank suites and combined Windows output. One temporary mover fixture
encountered a Windows sharing violation before native execution; its retry passed
without product changes. All 55 backend files match both distributions, and the
final chained source, executable, input and sanitizer evidence audit passes.

## Remaining work

The [owned execution milestone](coop-live.md) supplies live-session integration
and enforced world/round tokens. Local input sampling and simulation checksums remain. Requested
respawn, team retry and campaign advancement need synchronized agreement. Music,
visual/frontend scheduling, launch and end-to-end validation remain. Existing
implemented features, the single palette and all 33 exclusions are preserved.
