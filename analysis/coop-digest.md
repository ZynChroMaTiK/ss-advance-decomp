# Private canonical co-op gameplay digests

This milestone added a native digest producer to the
[portable digest agreement](coop-verify.md). The [verified UDP owner](coop-checked.md)
now uses that exchange to gate simulation. Existing v1 and v2 network paths,
single-player and arena behavior, package/source/save formats and UI are unchanged.

## API and ownership

`ssa_coop_session_digest(session, generation, tick, out)` reads one owned idle
session at its exact nonzero generation and current tick. Active, fatal and
terminal-complete sessions are allowed. Paused, busy, failed, errored or invalid
sessions reject. Success returns 1; invalid arguments, unsupported structure or
allocation failure return -1 with the entire output unchanged.

The caller serializes this with every session mutation, audio operation and draw.
The function performs no native callbacks, simulation, audio consumption or network
exchange. It allocates temporary bounded encoding storage and frees it before
returning. The result is copied value data: no borrowed pointers escape.

This is a divergence diagnostic for valid admitted worlds. Immutable ROM, package
content, decoded definitions and runtime bindings must remain valid. The function
is not a validator for arbitrary corrupt memory, a save format, authentication or
proof that two programs will behave identically. Admission separately compares the
full ROM hash; this function does not rehash the ROM every tick.

## Encoding

Every scalar uses explicit little-endian 32-bit encoding, except explicitly
64-bit counters, sizes and masks. Signed values convert modulo 2^32. No native
struct, padding, floating-point layout or host address is hashed. The absent cell
sentinel is normalized to UINT64_MAX on either host word size.

Entity references encode null as 0, canonical players as 1..16, all 100 stable
actor slots as 17..116, and static props as 117 plus their index. Retired or reused
actor storage keeps its slot identity because original projectile/source semantics
can retain those addresses. Unknown references reject; recognition compares
addresses without ordering, subtraction or dereferencing the foreign pointer.

Each section begins with `SSACDG01` and its little-endian section index, then hashes
its explicitly ordered fields with the existing SHA-256 implementation. The root
hash covers `SSACST01` followed by all six section hashes in this order:

| Section | Included state |
| --- | --- |
| Rules | Team size, map level, co-op policy/attack latches, native tick/flags, lava clock, shared score, Friendly fire, damage and original controller/projectile/weapon policies, hit/kill/shot/spawn counters and boss reference/phase |
| Players | Canonical bodies and world links, inventories and live pending acquisitions, movement/jump/vertical state, pitch/free aim, timers, death state, teleport cooldowns, actor animation, selected/requested weapons, cooldowns and pending/cadence/animation state that affects attacks |
| Actors | Ordered active pool and free suffix, reserved identities, all stable actor payloads including retained inactive data, activation/animation/group state, enemy and Time Strike provenance, active projectile source/speed/credit/clocks, navigation targets, crowd contacts, converted drain and bounded boss controller state |
| World | Hash and size of current mutable WOD bytes, geometry profile/counts, blockmap and sector-list heads in order, world entity count, static prop bodies and authored player starts |
| Controls | Authored activation/health/delay/defeat/retirement state, surface policy, mover records/waits/locks/hazards, switch state, teleport/event counters and masks, boss group masks, original group counters/visited flags and pickup count |
| Session | Admitted package identity, exact generation/tick/status/map/team/rules, and the accepted retry-entry carry policy, shared score, inventories and selected weapons |

These domains identify private projection version 1. Field/order/coverage changes
require a new projection version and corresponding compatibility rules in the
future network integration. This encoding is not an additional mod asset format.

Pool permutations, live occupancy/positions, bounded counts, player bindings,
active projectile bindings and referenced entities are checked before publication.
The blockmap's encoded dimensions must match the world grid. Temporary section
encoding is capped at 8 MiB; current WOD input is capped at 16 MiB. Hashing the WOD
also captures mutable mover heights and switch texture changes. This initial
implementation favors explicit coverage over incremental hashing or optimization.

The projection excludes observer selection and local/remote storage placement,
camera/view/pose, draw caches, palettes, HUD/name/color state, audio captures and
consumer cursors, presentation serials and sound tails. Accepted-entry third-person
view choices are likewise excluded. Pending inventory array tails and unused pool
bookkeeping are excluded; inactive actor payloads are intentionally retained.
Immutable content-derived tables and authored definitions are covered by admission
identity and the valid-binding contract, rather than rehashed as raw structs.

## Validation and limits

`scripts/test-coop-digest.py` runs actual native sessions for every observer with
2/4/16 players, both Friendly fire settings and two maps. Fixtures include all
original enemy controllers, bounded bosses, movers and ROM/full/sparse sound banks.
Commands are controlled stationary firing/selection with yaw, god mode and initial
ammunition replenishment. This is not an uninterrupted campaign or coverage proof
for every enemy/boss phase.

Observer zero supplies the quiet baseline. Other observers attach all seven audio
consumers and render PCM at 8000/44100/48000 Hz while their gameplay digests must
remain equal. Original, Software and Vulkan drawing, plus presentation-field
mutations, must leave digests unchanged. Gameplay mutations in each native section
must alter its section/root hash and produce the expected mismatch diagnostics
through the actual portable agreement component using in-memory message handoff.

Controlled void-floor deaths and player placement cover waiting deaths, requested
respawn with current ammunition, fatal wipe, cancelled/successful retry and map
advance, and terminal completion across every observer. Completion must change the
session section while leaving the five native sections identical.

`tests/test_coop_digest_values.py` runs the actual serializer and existing SHA-256
under ASan/UBSan/leak detection using separately allocated synthetic native-value
fixtures. It checks explicit encoding, the SHA-256 `abc` vector, relocation across
all 16 observer layouts, deliberately changed player/actor fields, stale unused
bookkeeping, foreign references and atomic failure. Windows must produce identical
section hashes and counts. This does not substitute for full-native sanitization.
Changed serializer/test code compiles with strict GCC; the unchanged preview
translation unit permits its pre-existing indentation warnings.

Results and hashes are recorded in [native validation](coop-digest-validation.json)
and [value sanitizer validation](coop-digest-values-validation.json). The runner's
audit chains the earlier agreement, live owner, networking, gameplay, audio and
editor evidence. Recorded inputs and executables must match the tested bytes.

The native gate passes 1,496 observer cases, 401,412 digest checks, 8,976 renderer
draws, 15,004 gameplay mutations, 21,032 atomic guards, 19,845,120 rendered PCM
frames, 17,952 in-memory agreement rounds and 44 lifecycle cases. The value gate
passes 48 relocated observer comparisons, 1,904 mutations and 208 atomic guards,
with identical Windows/GCC section hashes. All 71 Windows executable targets
build; the digest agreement and value CTest checks pass. These counts describe
the controlled fixtures above, not networked campaign acceptance.

## Live integration

The [verified owner](coop-checked.md) adds admitted UDP exchange, execution
gating and retained diagnostics. It uses the same projection to verify a
prospective retry, advance or completion before publication and again afterward.
