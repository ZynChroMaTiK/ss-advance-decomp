# Verified co-op networking and PC frame scheduling

The private v4 owner in [coop_checked.h](../include/ssa/coop_checked.h) owns one
native session, admitted UDP stream, command sequencer and checksum round. The
earlier v1 admission and v2 command-only APIs remain available. The borrowed
game includes [observer presentation](coop-visuals.md). The owner also drives
[live audio](coop-checked-audio.md) through polling and scheduled frames.
The [Windows launcher](coop-frontend.md) drives this owner in the
[uninterrupted Windows campaign tests](coop-acceptance.md).

## Gameplay boundaries

Open a host with a null address and observer zero. Each guest supplies a numeric
IPv4 address and a distinct authored slot. The owner copies package content,
borrows the immutable ROM and derives the same initial identity and rules as the
live v2 owner. Its descriptor uses `SSACNET4` and compatibility ID `0x53434f04`.
The checked path now requires campaign transition support. Earlier private v3
peers cannot join a v4 session. The v1 and v2 APIs are unchanged. No ROM, assets,
save data or native structs are sent.

At tick zero and after every native commit, the [canonical digest](coop-digest.md)
is bound to the current generation and tick. The [digest agreement](coop-verify.md)
runs on the admitted reliable stream. All peers compare the same full table.
The host releases a matching boundary after all table acknowledgements and all
release messages have queued. Guests wait for their release. The next command
batch requires every player. A final local digest check immediately before native
execution catches accidental changes between reporting and stepping.

The host may receive a guest's next report before it has executed its own batch.
It accepts exactly one report per guest into a separate verifier, only after that
guest's current bundle queued. The host cannot contribute its digest to that
verifier until its own commit. Likewise a guest's next input may arrive while the
host is still queueing other releases. Only a released slot with a matching table
can contribute. A guest cannot advance more than one boundary ahead of the host.

Each service call polls the monotonic deadlines before handling messages. The
admission, verification and input phases each have a 30-second absolute limit.
The existing shorter transport timeout still applies to silent peers. Delays and
partial packets never extend the deadline. Unknown, stale, duplicate or premature
messages fail the attempt. The owner does no speculative execution or rollback.

On disagreement the owner stops input and simulation. Inspection retains the
generation, tick, mismatching slot mask relative to host zero, first difference,
host and differing digests, full table and the local six section hashes. A
difference against the host cannot establish which copy is correct. The same
diagnostics remain available if a later network failure interrupts the barrier.
Keep polling a stopped session while displaying results so lost final releases
can be retransmitted. Closing a connection ends that service. Team wipe also
passes through verification before waiting for a team decision.

## Individual respawn

While dead, press R in scheduled mode or submit a neutral command through
`ssa_coop_checked_respawn` in manual mode. Each player gets one command per
generation and tick. A request uses bit 4 in that player's row flags on the
checked stream. The host derives the slot from admission. Guests require an exact
echo of their request. The v1 and v2 formats remain unchanged.

After the agreed tick, each peer processes the same requests in ascending slot
order. The native lifecycle requires 301 death ticks, a survivor and a clear
authored start. An early or blocked request expires and can be repeated on a
later tick. A team wipe skips all requests. Successful respawns restore health
and retain the player's current weapons and ammunition. Each success increments
the generation once. The last committed request and success masks are available
in `SsaCoopCheckedInfo`.

An early guest report can advance the generation by at most the number of
requests in its bundle. The host checks the exact generation after applying
its own results. All peers must agree on the new digest before the next input.

## Team retry, advancement and completion

A matching fatal tick enters `SSA_CHECKED_FATAL`. A matching living tick that
meets the native sector or Ankh exit rules enters `SSA_CHECKED_EXIT`. Normal
commands and individual respawn stop at either boundary. Polling, drawing and
local focus changes can continue. Each player explicitly accepts or declines
the same operation through `ssa_coop_checked_transition`. Both manual and
scheduled callers pass the generation, tick and attempt from the latest info.
Attempt numbers begin at one for each boundary. A vote binds the player for
that attempt. No player can start a retry alone.

| State | Accepted action | New generation | New tick |
| --- | --- | --- | --- |
| Fatal | Restore the accepted entry for this map | Previous + 1 | 0 |
| Exit with a following map | Advance using the campaign carry/reset policy | Previous + 1 | 0 |
| Final exit | Freeze the last world as complete | Previous + 1 | Unchanged |

The [native session](../src/coop_session.c) prepares a private replacement world,
the accepted entry and any replacement mixer. Score and inventory follow the
same rules as the direct native APIs. A retry after a carry transition uses the
inventory accepted on entry, even when score and ammunition changed later.
Completion keeps the last world. The owner reserves the next command buffer
and hashes the candidate using the ordinary gameplay projection. All fallible
map loading and the synchronous cancellation callbacks finish before a positive
vote. The old game stays available for drawing until publication. Reacquire
its borrowed pointer after every owner call that can poll.

Each peer submits the prospective digest or 32 zero bytes for a decline, load
failure or cancellation. Zero is reserved and can never publish a candidate.
The [transition exchange](../src/coop_checked_transition.inc) uses the same
report, table, acknowledgement and release sequence as gameplay verification.
It uses the frozen source token, replaces the magic with `SSACTR01` and appends
eight bytes. The suffix contains a little-endian 32-bit attempt, action byte
1 for retry or 2 for advancement, and three reserved zero bytes. The maximum
table is 540 bytes. The first local vote or incoming report starts an absolute
30-second deadline. The transport still requires polling while players decide.
An early guest can send one next report after its release has queued. The host
defers that report until it settles the current round.

A veto discards every candidate, retains the original map and token, records
the rejecting slot mask in `rejected` and increments the attempt. A mismatch
between positive votes stops the session with the candidate table available
for diagnosis. On unanimous agreement publication swaps prepared objects
without loading or callbacks. Each peer compares the published state with its
prepared digest and runs another normal checksum round before gameplay or
terminal completion. No peer can play the next map without agreement.

Release is an ordered network decision. Peers can receive it at different
times. A partition during release can leave a disconnected peer on the prior
world. There is no recovery or rollback after a connection failure. A failed
or cancelled load is settled before release and never produces a partial load
on the team.

## Local controls and clock

Call `ssa_coop_checked_controls` before polling to select scheduled mode. Feed
key, left button, horizontal mouse, focus and overlay events on the same owner
thread. Call `ssa_coop_checked_frame` with a monotonic millisecond clock, an
optional draw callback and a result buffer. Manual submit and step are disabled
in this mode. The callback may render the borrowed game and cannot reenter the
owner. Its failure is reported separately from a committed tick.

The existing PC accumulator supplies WASD, Space, E, left fire and relative yaw.
Digits 1 through 9 select the corresponding original weapon and 0 selects weapon
10. H changes only the observer's third-person view. The current command format
supports yaw and the ten original weapons. Vertical mouse aim, variant selection
and a manual reload command are outside that format.

The first eligible sample is immediate. Subsequent samples use a 60 Hz clock
with fractional carry. One pump can consume at most one command and advance at
most one tick. Long stalls discard excess wall-clock debt. Network polling and
drawing continue during waits. The scheduler samples a copy of the accumulator
and consumes it only when submission succeeds. Further events wait for the next
boundary. Repeated events follow the existing PC accumulator's edge semantics.

Focus loss clears pending input. A local overlay suppresses new controls and
requires held actions to be released before they can trigger again. Either state
continues to supply neutral commands. Already submitted commands remain immutable.
These are local controls, with no shared pause or input replacement.

## Verification

The [native runner](../scripts/test-coop-checked.py) starts a Windows process
for each player, with an ephemeral host port and real monotonic clocks. Six
teams exercise an R request, inventory restoration, a wipe, a declined retry,
an accepted retry, a map transition and final completion.
The two-player cases run the full death timer. The four- and sixteen-player
cases advance that timer in the fixture after native death processing starts.
Each participant writes its final tick, generation and digest. The runner
checks equality within each team and records the result in the native report.

Separate in-process tests use live worlds, a direct reference session and
loopback UDP with a synthetic clock. They drive both
Friendly fire settings, both map indices, 2/4/16 players and all three renderers.
A relay delays host execution, drops reliable data and acknowledgements, and
duplicates packets. Fixtures change score on either host or guest at entry and
after seven steps. Additional probes cover stale commands, departures, local
drift, clock regression, timeout and failed close. PC scheduling uses injected
events, a delayed guest, controlled clocks, actual drawing, reentry probes and
deliberate draw failures. Final worlds are compared with direct command rows.

The lifecycle fixtures use a void floor, controlled player positions and edited
inventory to exercise the full death wait, occupied starts, stale and duplicate
requests, simultaneous host and guest requests, the R key and inventory retention.
They deliberately hold the host back while guests move into a new generation.

The wipe test runs six more teams. After the native death state starts, the
fixture advances one player's death timer and places every survivor over a
void floor. The dead player requests respawn. The last guest waits another
250 ms after the host commits the fatal tick. The relay drops data and
acknowledgements during final verification. All 44 peers settle on tick 3 with
matching team digests, zero successful respawns and further gameplay disabled.
The [campaign fixtures](../tests/coop_checked_campaign.inc) test both inventory
policies and both Friendly fire choices for 2, 4 and 16 players. They verify
entry restoration by comparing all five non-session digest sections. A
controlled score and ammo change precedes the wipe. The second map uses an
Ankh exit. Cancellation callbacks reject reentry, and invalid destinations
exercise a real failed load.

The [sanitizer runner](../tests/test_coop_checked_transport.py) exercises the
actual owner, stream, command and verification code with UDP for every roster
size from 2 through 16. It substitutes the native session and digest to inject
fatal ticks, digest failure and mismatches. Malformed checks include early
commands, stale and future tokens, source and roster claims, duplicate reports,
living respawn requests, either change to a guest's request echo, reserved
flags and bytes, and invalid lengths. Staging doubles exercise a single failed
load followed by a successful vote, disagreement, timeout and peer departure. These
checks give no physical LAN, latency, uninterrupted campaign or full native
sanitizer guarantee.

## Running the checks

Build the Windows Release target `ssa_coop_checked_check`. The native runner
uses the existing ROM, lifecycle, advancement and audio-device fixtures. Generate missing
fixtures with `scripts/test-coop-lifecycle.py`, `scripts/test-coop-advance.py` and
`scripts/test-coop-audio-device.py` after their prerequisite audio suites.
Run these commands from the project root, using Linux for the first command
and Windows for the last two.

```text
python3 tests/test_coop_checked_transport.py
python scripts/test-coop-checked.py
python scripts/test-coop-checked.py --audit-only
```

The [native report](coop-checked-validation.json) and
[transport report](coop-checked-transport-validation.json) record inputs and
source hashes. The audit checks those hashes and the prior regression chain.
