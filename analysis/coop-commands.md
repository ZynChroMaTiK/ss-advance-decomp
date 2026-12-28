# Private co-op command rounds

The 2026-12-16 milestone adds a bounded command codec and single-round sequencer.
It is a transport-independent component: the live connection still performs
admission only. Entry 17 remains partial and delivery remains **17/18**.

## Round contract

`ssa_coop_commands_open` fixes the full authored roster (2..16), local canonical
slot, nonzero generation and initial tick. Slot 0 is the host. The caller
serializes every call. There are no sockets, callbacks, clocks or native world
pointers in this component.

Each player submits one copied `SsaCoopMoveCommand`. A second valid submission
returns backpressure without replacing that input; the caller retains any new
edges for the next round. Invalid local input leaves the round unchanged. Keys,
yaw, weapon and boolean bounds match existing co-op traversal. Values are not
silently normalized or discarded, including commands with controls disabled.

Guests send their one row to the host. The host collects exactly one row per
canonical slot, including its local row, then produces the complete bundle in
slot order. No absent player's input is synthesized. `outgoing` peeks stable
bytes without consuming them; `sent` is called only after those exact bytes are
successfully queued on an ordered reliable transport. A full send queue must
retain the pending message.

The host can take the batch only after every guest bundle has been queued. A
guest can take it only after receiving and validating the host bundle, including
an exact echo of its own submitted input. Queued delivery is not simultaneous
receipt or a simultaneous gameplay start. The source slot passed to `receive`
must come from admission's transport-to-slot mapping, not the packet's claim.

Taking copies the full canonical batch once. The caller retains that copy while
native execution is paused or rejected. `commit` requires the exact old generation
and tick, advances one tick and clears the round only after successful native
execution. Commit before take or with a stale token leaves state unchanged.
The last legal input tick is `UINT32_MAX-1`; committing it enters exhausted state
at `UINT32_MAX`, with no wrap. Generation never changes inside this object.

Unexpected native failure calls `fail`. Invalid incoming sizes, fields, sources,
epochs, stages, duplicate messages or altered local echoes latch protocol failure.
The first failure survives later errors. Whole-bundle validation precedes
publication, and failed output operations leave caller output unchanged. There
is no recovery/reset API: lifecycle agreement must precede creation of a fresh
sequencer. A fatal native tick can commit, but its caller must then freeze the
sequencer until the separately agreed lifecycle operation; it cannot infer death.

## Private byte format

This layout is exercised in memory. It has not been enabled on the existing
admission protocol and does not change arena packets, packages or source assets.
The later live integration must explicitly negotiate its protocol and preserve
the ordered reliable delivery and canonical source mapping contract.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | `SSACMD01` |
| 8 | 4 | Generation, little endian |
| 12 | 4 | Input tick, little endian |
| 16 | 1 | Kind: 1 guest input, 2 host bundle |
| 17 | 1 | Exact authored player count |
| 18 | 1 | Canonical sender slot; 0 for a host bundle |
| 19 | 1 | Zero |
| 20 | 8 or 8×N | One guest row or N rows in canonical slot order |

Each eight-byte row contains a little-endian u32 key mask (only `0x103f0`
allowed), a little-endian signed 16-bit yaw delta, a flag byte and a weapon byte
(0..10). Flag bits 0..3 are jump-down, controls-enabled, fire-held and fire-pressed;
the upper four bits must be zero. Signed yaw is decoded without implementation-
defined unsigned-to-signed narrowing. Rows contain no padding or native pointers.
An input is 28 bytes; a full 16-player bundle is 148 bytes.

## Evidence

The [portable sanitizer gate](coop-commands-sanitizer-validation.json) passes
strict GCC, ASan, UBSan and leak checks. It exercises all rosters 2..16, 1,935
rounds, 17,415 canonical batches, 30,960 stable resend peeks and 391 rejected
messages/commands. Coverage includes withheld inputs and bundle queues, reverse
submission/delivery, golden bytes, every wrong length through 149 bytes, every
header byte, invalid row fields, late invalid rows, local echo changes, duplicate
messages, wrong source slots, stale commit tokens, first failure and tick exhaustion.

The [native gate](coop-commands-validation.json) passes 264 observer cases and
25,344 decoded-versus-direct tick comparisons, with 528 pause/rejection guards
and 792 Original/Software/Vulkan draws. It covers two maps, both Friendly fire
settings, 2/4/16 players, and original/complete110/sparse55 sound-bank content.
The sequencer's messages are copied in memory; decoded commands run on one
native session and direct commands run on a twin with the same observer.

These are empty-actor movement/event fixtures with controlled pause injection,
not new combat coverage or an uninterrupted campaign. The existing gameplay
fingerprints cover selected fields; they are not a production cross-peer checksum
or independent single-player oracle. Sanitizers exercise the portable sequencer,
not the full native engine. No live admission-to-command handoff, real network
command exchange or synchronized world execution is claimed.

All 64 Windows executable targets build. The affected combat, boss, lifecycle,
audio, connection and admission regression gates pass, including all 14
replacement-bank suites and combined device output. All 55 backend files still
match both distributions. The final chained source, executable, input and
sanitizer evidence audit passes against the current tree.

## Remaining integration

The later [UDP relay](coop-relay.md) connects this component to admitted transport
slots and adds bounded stall handling. Local input sampling, execution on the
owned world and simulation agreement remain. Respawn, retry and campaign
advancement still need separate synchronized operations. Music/visual/frontend
integration, launch and end-to-end validation remain. Existing working features,
the single-palette policy and all 33 exclusions remain unchanged.
