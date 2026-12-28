# Private co-op network agreement

The 2026-12-07 milestone adds a separate co-op admission state machine over the
existing reliable UDP transport. Entry 17 remains partial and overall delivery
remains **17/18**. There is no gameplay command exchange or player-facing launch.

The later [private relay](coop-relay.md) reuses the barrier internally with
`SSACNET2` and domain `0x53434f02`, adding canonical peer mapping and command
delivery. The public admission-only API documented here retains its v1 protocol
and rejects gameplay messages. Its original snapshot validation scope is unchanged.

## Native descriptor

`ssa_coop_agreement_describe` copies a descriptor from a native session at tick
zero. The session must be active, unpaused, error-free and have the selected
individual lifecycle policy enabled. Generation must equal 2 plus Friendly fire:
open adds the first generation, lifecycle adds one and enabling Friendly fire
adds one. Retry, advancement and intervening rule history are excluded even at
tick zero, preventing carried state from being described as fresh admission.
The caller serializes all session calls.
Failure leaves the output unchanged; describing a session does not step it.

The 96-byte descriptor has fixed little-endian fields:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | `SSACNET1` |
| 8 | 4 | Protocol `0x53434f01` |
| 12 | 2 | Exact authored player count, 2..16 |
| 14 | 2 | Initial campaign map index, 0..15 |
| 16 | 1 | Friendly fire, 0 or 1 |
| 17 | 1 | Lifecycle policy 1: requested respawn retaining current weapons/ammo; team-wipe retry |
| 18 | 2 | Zero |
| 20 | 4 | Fresh generation: 2 with Friendly fire off, 3 with it on |
| 24 | 32 | Complete admitted co-op package identity |
| 56 | 32 | SHA-256 of the borrowed 8 MiB ROM |
| 88 | 8 | Zero |

The package identity already binds campaign bytes, authored starts and any
original SFX replacement bank. It includes authored music and sound assets
through the campaign digest. Legacy package identities and formats are unchanged.
Both digests must be nonzero. Every descriptor byte is compared; no truncation
or fallback to an original map or different pack occurs.

Observer, renderer and audio output state are not shared rules and are excluded.
Self-damage remains part of the existing protocol behavior. This descriptor does
not certify arbitrary modifications made through a borrowed game pointer.

The network object owns a descriptor copy and socket, not a live native session.
The caller must keep the described fresh session unchanged while admitting it.
The later [connection wrapper](coop-connection.md) supplies owned live-world
binding; synchronized simulation remains unfinished. These checks
provide compatibility agreement among trusted peers, not authentication or remote
attestation. No ROM bytes or asset payloads are transmitted.

## Transport and barrier

The transport compatibility value is `SSA_COOP_NET_PROTOCOL` (`0x53434f01`),
separate from the unchanged stock and modded competitive arena domains. There
is no extension to arena modes, arena configuration or arena packet decoding.

The host owns authored slot 0. Each guest explicitly claims one distinct slot
1..N-1. All N authored slots must be present; there is no partial roster,
replacement guest, join-in-progress, host migration or automatic download.
The future UI will need to arrange these slot choices. The private API does not
invent a lobby or silently renumber an already constructed render observer.

Application messages use the existing ordered reliable transport:

| Message | Bytes | Direction and prerequisite |
| --- | --- | --- |
| `D`, slot, descriptor | 98 | Both directions immediately after transport connection; host slot must be zero |
| `C`, player count | 2 | Host to each guest after every distinct slot's descriptor matches |
| `R` | 1 | Guest to host after matching its host and receiving confirmation |
| `S` | 1 | Host to each guest after all readiness replies |

The host reports `AGREED` after queuing all commits; each guest reports it after
receiving its commit. This is not simultaneous execution or proof that all peers
have already received the final packet. No gameplay API is enabled by this state.
The caller continues polling to detect departure or timeout.

Backpressure retries unsent messages; transport retransmission retains order.
Application duplicates, wrong lengths, out-of-order stages, unexpected datagrams,
unknown messages and any changed descriptor fail closed. Duplicate authored slot
claims fail the attempt. Extra transport joins after capacity/commit are dropped
without displacing the existing roster. Any tracked departure fails the attempt;
there is no reconnect path. The first failure reason is retained.

Admission has a 30-second absolute deadline, including peers that keep transport
heartbeats alive without completing agreement. Existing transport inactivity
timeouts still apply. The caller supplies monotonic milliseconds; a backward
clock fails the attempt. Work per poll and all masks/storage are bounded. Calls
must be serialized on one owner thread. Closing releases transport resources.

## Validation scope

The [portable sanitizer gate](coop-agreement-sanitizer-validation.json) passes
334 cases, including 44 matched players and 266 duplicated reliable packets. It
exercises the production admission code and real UDP sockets with synthetic descriptors
and a lossy loopback relay. It covers 2/4/16 players, both Friendly fire rules,
reverse slot arrival order, copied descriptor ownership, full-group readiness,
extra joins, departure, first-failure retention and deadlines. Every descriptor
byte is changed on both receiving sides; malformed lengths/stages, duplicate
claims and arena/incompatible domains are also checked. Strict GCC,
AddressSanitizer, UndefinedBehaviorSanitizer and leak checks apply.

The [Windows gate](coop-agreement-validation.json) repeats the network cases and
checks 132 native observer/rule cases and 660 guards with ROM, complete-110 and
sparse-55 SFX banks.
It checks equal descriptors across observers, the package and ROM digests,
Friendly fire and generation, and rejection before lifecycle enablement, during
pause/error, after intervening rule changes or after a simulation step. These are descriptor snapshot tests:
the sessions are closed after local guard probes, and UDP subsequently admits
their copied descriptors. They do not run networked gameplay.

Existing transport, admission, arena-session and multiplayer-content tests run
as regressions and pass. All 61 Windows executable targets built. The preceding
combat, boss, lifecycle and audio gates affected by the CMake evidence change
were refreshed, including all 14 replacement-bank suites and the combined device
gate. The final chained source/executable/input and sanitizer evidence audit
passes; all 55 backend files still match both distributions. All networking
evidence is local sockets with controlled clocks;
no physical LAN, router, internet, uninterrupted campaign or playable co-op claim
is made. Input ordering, shared simulation checksums, death/respawn requests,
retry/advance synchronization, music/presentation integration, launch and
end-to-end validation remain. The private agreement substep is checked; live
binding and synchronized simulation remain unchecked.

Reproduce with `python tests/test_coop_agreement.py` under Linux/WSL, build
`ssa_coop_agreement_check` and `ssa_coop_agreement_session_check` on Windows,
then run `python scripts/test-coop-agreement.py`. The native gate reuses the
existing audio-device bank fixtures. Finish with
`python scripts/test-coop-agreement.py --audit-only` to check current source,
executable, input and prior regression evidence.
