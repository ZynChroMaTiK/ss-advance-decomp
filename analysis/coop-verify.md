# Private co-op digest agreement

This 2026-12-17 milestone implements the comparison and acknowledgement component
of [remaining subtask 1](modding-roadmap.md#numbered-remaining-work-toward-1818).
The [verified UDP owner](coop-checked.md) now connects this component to
[native gameplay digests](coop-digest.md) and gates each simulation step.

## Boundary

`ssa_coop_verify` is a portable, single-round state machine. The caller supplies one
opaque 32-byte digest for each peer's generation/tick. This module does not select
native gameplay fields or compute a hash. Equality proves only equality of those
supplied values, not complete simulation agreement. It owns no session or socket
and is not called by the existing live connection. The existing v1/v2 admission,
command relay, arena, package, save and UI behavior is unchanged.

The fixed authored roster is 2..16, host slot zero, with canonical source slots
provided by admission. Generation must be nonzero; any tick, including UINT32_MAX,
is accepted. The object never advances a token or infers lifecycle actions. The
caller serializes all calls and must poll its monotonic clock at the start of every
service batch, before submission, receive/send processing or observation. Calls in
that batch use the polled time; settled results remain immutable on later polls.
This is a trusted-peer protocol without authentication or resynchronization.

## Exchange

Each message has a 20-byte header: eight bytes `SSACHS01`, little-endian u32
generation and tick, then u8 kind, player count, canonical sender and reserved zero.
Every received message requires its exact length, role, source, token and stage.

| Kind | Direction | Payload | Total bytes |
| --- | --- | --- | --- |
| 1: report | Guest to host | Guest's 32-byte digest | 52 |
| 2: table | Host to each guest | All digests in canonical slot order | 20 + 32N |
| 3: acknowledgement | Guest to host | None | 20 |
| 4: release | Host to each guest | None | 20 |

The host waits for its own digest and every guest report before constructing the
table. A guest checks that its row exactly echoes the digest it submitted, then
compares every row against the host's row. It acknowledges only a validated table.
The host queues releases only after all acknowledgements arrive. It settles after
every release queues; each guest settles on receipt. This is not simultaneous
execution or proof that the last release has arrived everywhere.

Both matching and divergent tables use the same acknowledgement/release path.
Results distinguish `MATCHED` from `DIVERGED`; the module never accepts a majority
or overwrites another peer's state. Mismatch masks identify rows differing from
host zero, not which machine is correct. Diagnostics retain generation/tick, the
lowest differing slot, host and peer digests, and the complete table. A later
timeout, protocol error or explicit local failure preserves those diagnostics.

Submission copies the first digest and cannot replace it. Outgoing messages remain
byte-stable under backpressure. `sent` is called only after those bytes are queued
reliably; peeking alone never advances a phase. An invalid local argument does not
poison a healthy round. Receive validation precedes publication, including checking
the last possible own-echo row. Duplicate and out-of-order messages fail. The first
failure is retained, and terminal calls cannot restart a completed round.

An absolute 30-second deadline begins at construction. Traffic and partial progress
never extend it; backwards time fails. No deadline arithmetic wraps at UINT64_MAX.
The caller still needs transport-level departure handling and lifecycle agreement.

## Validation

Strict GCC, ASan, UBSan and leak checks pass in the
[portable gate](coop-verify-sanitizer-validation.json):

- 752 rounds, 3,289 settled peers and 76,419 in-memory message deliveries.
- Every roster size 2..16; tick zero, intermediate and maximum values; generation
  one and maximum; zero/full digests, host/guest divergence and every digest bit.
- 6,690 malformed rejections, including 3,840 changed-own-echo bit probes across
  all guest slots of a 16-player table, every header bit and lengths 0..533.
- 26 deadline/clock cases, 208 capacity/output guards and six retained-diagnostic
  checks. Tests withhold reports, acknowledgements or releases, exercise early
  acknowledgements while other tables remain unsent, and retain exact pending bytes.

The [Windows runner](coop-verify-validation.json) repeats the same component tests
and compares its output with the sanitizer report during the chained evidence
audit. Neither gate claims native simulation, actual UDP exchange or physical
network validation. The tests supply synthetic digests and clocks.

All 69 Windows executable targets build. The new component and its test compile
with strict warnings on both GCC and MSVC; its registered CTest check also passes.
Affected combat, boss, lifecycle, admission, command, relay, owned-execution and
audio gates were rerun successfully. All fourteen replacement-bank suites and
combined Windows output pass (264 observer cases, 14,060,256 PCM frame comparisons,
nine muted real-device runs). The final chained source, executable, input and
sanitizer evidence audit passes. All 55 backend files still match both distributions.

## Subsequent integration

The subsequent [native digest producer](coop-digest.md) implements explicit field
encoding with stable player/actor identities and an exact owned-session token.
Its separate gate checks cross-observer equality, presentation independence and
deliberate native mutations through this component. The original tests documented
above remain synthetic component tests.

The [verified owner](coop-checked.md) now exchanges these digests over the
admitted network, gates further execution and retains mismatch diagnostics. Its
native peer tests cover cross-observer equality, deliberate divergence and
packet faults.
