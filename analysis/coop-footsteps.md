# Private co-op original footsteps

The private session now has a separate opt-in for the original ROM walking cues,
IDs 13 and 14. Co-op remains partial and private; 17 of 18 retained roadmap entries
are delivered. No playable launch path or new movement mechanic is introduced.

## Capture and publication

`ssa_coop_session_footsteps_set` requires an attached PCM consumer, an exact
generation/tick token and serialized session access. Enablement defaults to off.
It is independent of authored sound/ambient enablement. `sounds_info` also reports
footstep enablement, dispatch errors and the number of accepted cue submissions,
including valid mixer capacity drops. Rendering uses the existing stereo PCM API.

The original camera routine selects the left/right cadence during each canonical
player update. The original PC filter additionally requires movement keys, a
living player, current grounded contact, no previously airborne body and at least
1/16 unit of actual displacement on either XY axis. Camera bob while jumping,
standing still or pushing against a wall does not create a walking sound.

A private bounded value batch holds at most one cue and copied position per
player. It never stores entity pointers or invokes an external callback. The
body snapshot is taken at the entity phase, after shared teleports, matching the
ordinary native audio phase. Existing camera history advances even while muted;
the traversal's mute-field projection is restored after capture. No native world
field or command format changes are required.

Only a successful living-team tick publishes the batch. Paused, rejected, failed
and fatal batches leave the caller's output untouched and submit no footsteps.
This includes a camera cue captured before a later lethal hazard in the same tick.
Unexpected native failure retains the existing poisoned-entry contract.

## Playback and ownership

The fixed observer hears centered footsteps; teammates use the existing PC
positional-player routing and falloff. Positions are snapshots at the camera
phase. The listener uses the observer's accepted end-of-tick body, heading and
camera eye. Canonical player order resolves mixer contention. ROM synthesis,
effect priority, voice limits and output limiting are unchanged.

Music selection commits first, then footsteps, then authored sounds/emitters.
Both effect consumers may run together, including during music silence or track
restarts. Disabling footsteps retires only its numeric player sources, leaving
XM and authored effects intact. Late enablement uses current camera history and
does not replay earlier cues. Detaching the PCM consumer disables both effect
consumers. No sound device or worker is opened.

Retry and advancement retain enablement but construct a fresh mixer and reset
footstep counts/errors with the candidate world. Cancellation preserves the old
world, playback and counters. Pause, fatal, failed and completed sessions return
silence without advancing the transport. A dispatch error stops this consumer and
latches a presentation error; it never converts committed gameplay into a
retryable rejection. Fresh retry/advancement clears it.

## Validation and limits

The native fixture compares every accepted tick against an independently built
quiet co-op world, including camera-frame history and native sound bookkeeping.
PCM is compared against the original camera routine on value copies, the existing
PC grounded-movement filter, original mixer and actual authored-sound policy.
The fixture covers movement, observer positions, standing, blocked
movement, jumping, disabled controls, mute/re-enable, stale/paused output guards,
all observer slots, rendering and campaign lifecycle cancellation. Controlled
placements and forced previous-bob/void-floor fixtures are not an uninterrupted
team or single-player playthrough and do not constitute a listening test.

The focused gate passed 44 observer/map cases, 10,560 unchanged traversal/PCM
comparisons and 220 cancellation checkpoints across 2/4/16 players, BSP/convex/
wide maps, carry/reset, three sample rates and all three renderers. It submitted
976 left and 3,056 right cues, suppressing 1,104 airborne and 1,528 blocked-movement
candidates. Forty-four forced-cadence dry/fatal pairs verify fatal publication
suppression; these are controlled fixtures.

Strict GCC syntax checks and the existing co-op, editor, audio, arena, browser
and multiplayer regression gates passed. The final evidence audit matches current
sources and executables. All 55 backend files match both distributions.

See [validation evidence](coop-footsteps-validation.json) for executed counts,
source/binary hashes and regression reports. Full Linux sanitizer validation
remains blocked by the previously documented preview/render portability errors;
no new sanitizer pass is claimed.

During regression validation, the encounter-editor integration harness initially
reused a nonempty PID-named fixture directory. Its encounter-specific assertions
passed, but the overall gate was rejected. A fresh process passed the complete
gate with no assertions waived and no existing directories removed.

Original replacement-sound layering and other native gameplay sound callbacks
remain unfinished in co-op. Other original enemy controllers, weapon/projectile
execution, conversion, team/self-damage, individual lifecycle, device integration,
networking and launch also remain. All 33 exclusions, Asterion, installed packs,
ROM, saves and working features remain preserved.
