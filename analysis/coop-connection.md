# Private co-op live-world admission

The 2026-12-16 milestone binds an owned native co-op world to the existing
[network agreement](coop-agreement.md). Entry 17 remains partial and overall
delivery remains **17/18**. This completes private live-world binding through
admission; synchronized simulation and the playable frontend remain unfinished.

The later [owned execution milestone](coop-live.md) adds explicit live constructors
and guarded command submission/stepping using the v2 relay. The frozen admission
contract and native gate below still describe the original `host/join` constructors.

## Ownership and construction

`ssa_coop_connection` owns one native session and one agreement transport. Host
construction requires observer slot 0; guest construction requires a distinct
nonzero authored slot. The existing full roster of 2..16 players must agree.
Construction opens the requested campaign map, enables the selected individual
lifecycle policy and applies Friendly fire, then derives the descriptor from
that exact fresh world. Self-damage and the original gameplay rules are unchanged.

The output handle must initially be null and is published only after successful
native construction, descriptor validation and socket creation. Native load
cancellation checkpoints remain in place; three wrapper checks run before
allocation, before opening the transport and before publication. Failure releases
provisional resources without replacing an older connection. Callbacks must not
mutate input bytes, output handles or native state, or reenter mutators.

Package input bytes may be released after a successful open because the native
session owns its admitted content. The 8 MiB ROM remains borrowed and immutable
until successful close. No ROM or package payload is sent over the network.

The wrapper exposes no session pointer or gameplay mutator. Its native game
pointer is borrowed for drawing and inspection only, including after failure;
callers must never tick, free or change its state or bindings. Calls and drawing
are serialized on the owner thread. Reentrant mutation is rejected; cached info
remains readable. The world address stays stable until successful close.

## Admission, failure and cleanup

Before each transport poll, the wrapper verifies accepted entry metadata,
generation, tick, content identity, native idle bindings, and pause/error/finished
state. A mismatch stops transport and latches a local failure. These checks are
not a whole-world checksum or a detector for arbitrary writes through the borrowed
pointer. The caller must poll before consuming agreement status.

The existing reliable D/C/R/S barrier, absolute deadline, fixed roster, protocol
domain and full descriptor checks are unchanged. `AGREED` means admission only;
it does not schedule a simultaneous gameplay start. Network failure retains its
first reason. Local or network failure retains the native world for inspection
without advancing it. A failed attempt requires close and reopen.

Close disconnects transport first. If native cleanup refuses because its bindings
are busy, the wrapper retains its entire handle and world for a later close;
memory still owned by the native session is never freed. A failed close latches
local failure without replacing an earlier network failure. Successful close
clears the caller's handle, and closing a null handle is idempotent. Provisional
worlds are not exposed during construction and native construction/setters leave
them idle, allowing normal cleanup before publication.

## Validation

The [native gate](coop-connection-validation.json) keeps actual worlds alive
through loopback UDP admission, rather than admitting descriptors after closing
their source sessions. It passes:

- 36 teams and 264 observer worlds across 2/4/16 players, both maps and Friendly
  fire settings, with ROM, complete 110-sound and sparse 55-sound banks.
- 792 Original/Software/Vulkan draws, stable world addresses, unchanged gameplay
  fingerprints and tick zero throughout admission, with reverse guest slots and
  relay packet loss/duplication.
- 348 cancelled opens and 3,894 callback checks covering every construction
  checkpoint, while an older connection remains intact.
- 264 controlled local drift checks, 51 retained failed closes, seven content/
  rule/map mismatches and 36 rejected role/address/package opens.

The gate deliberately overwrites and frees its package-input copies after open.
Local failure fixtures alter tick, pause, error, query-active or finished fields,
then restore them for cleanup. Fingerprints cover the established gameplay test
fields, not arbitrary memory. These are controlled tick-zero fixtures, not an
uninterrupted campaign or physical LAN/router/internet test.

The expanded [owner sanitizer gate](coop-connection-owner-validation.json) passes
strict GCC, ASan, UBSan and leak checks: 48 legacy cases, 64 live cases, 312 rejected
reentries, 104 released worlds and 68 released transports. It exercises the real
wrapper with detached native-session, agreement and relay doubles, covering
construction failures, cancellation, drift, exact-once steps, invalid postconditions,
failure retention and retryable cleanup. It does not claim
sanitized execution of the full native engine or real transport.

The runner's `--audit-only` mode checks current source, executable and input
digests, the owner sanitizer evidence and the preceding agreement/regression
evidence chain. Existing backend files and packaged distributions are unchanged.

All 62 Windows executable targets build. The CMake-dependent combat, boss,
lifecycle and audio gates were rerun successfully, including all 14 replacement-
bank suites and combined device output (264 observer cases, 14,060,256 matched
PCM frames and nine muted real-device runs). The final chained evidence audit
passes; all 55 backend files still match both packaged distributions.

## Remaining work

The [owned execution milestone](coop-live.md) integrates explicit stepping with
the admitted command relay. Simulation checksums, synchronized respawn/retry/map
advancement, gameplay music policy, native visual presentation, frontend timing,
launch and end-to-end campaign validation remain. The original constructors stay
frozen; live constructors expose stepping but no audio attachment. No package, source asset, save,
arena protocol or UI format changed. The 33 excluded features remain excluded.
