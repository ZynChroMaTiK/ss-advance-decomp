# Private co-op authored sounds

The private session can mix existing campaign sound events and ambient emitters
into its synchronous PCM stream. Entry 17 remains partial; 17 of 18 retained
roadmap entries are delivered. This is not a playable co-op launch path.

## API and ownership

Attach the PCM consumer with `ssa_coop_session_music_start`, then opt into authored
effects with `ssa_coop_session_sounds_set`. The consumer also works on maps without
XM music. `ssa_coop_session_music_render` returns the combined stereo stream.
Sound enablement defaults to off. Generation/tick guards and external thread
serialization apply to every mutating call. Invalid calls leave state unchanged.
`ssa_coop_session_sounds_info` exposes committed cue/emitter history and any
presentation error. There is no output device or background audio worker.

The session owns the immutable admitted campaign PCM bank; its mixer only borrows
samples during that ownership. Existing sound gain, channel format, voice caps,
priority, looping, falloff and output limiting remain unchanged. No new asset,
package, source, save, capability or network format is introduced.

## Tick and listener policy

After each accepted living team tick, sound events dispatch in authored event
order. Every bound newly fired event may play; music's highest-index selection
rule does not suppress other sound cues. Non-positioned events remain centered;
positioned events use the fixed observer's body position, matching the ordinary
campaign's local-player policy. Ambient positions remain authored world positions.
The listener uses that observer's heading and camera eye. Other teammates may
trigger shared events without becoming the listener. Audio never mutates gameplay.

Emitters preserve existing start/stop conditions. Same-tick stop wins. A loop
outside its radius is retired and starts again on reentry. An out-of-range
one-shot is consumed without later replay. Source identities remain distinct;
voice-cap drops are valid presentation outcomes, not gameplay errors.

History advances while sound output is disabled, including before PCM attachment.
Late enablement therefore skips old event and emitter one-shots. Eligible loops
resume on the next accepted tick. Repeated enablement, queries and renders do not
retrigger cues. Disabling stops owned effects without resetting XM transport;
detaching the PCM consumer disables both. History remains until map entry changes.

Paused/rejected ticks and fatal/error batches do not commit sound history.
Pause, fatal, failed and completed states return silent PCM without advancing
transport. A mixer presentation error retires effects and latches an inspectable
error until retry/advancement; it does not reject a committed gameplay tick.

## Transitions and validation

Advancement and explicit fatal retry retain sound enablement while replacing the
mixer with the candidate world's fresh consumer. Old effects and cue history are
discarded only after successful publication. Cancellation preserves the previous
world, transport and sound state. Final completion suspends the retained mixer.

The focused native fixture runs the actual single-player frontend sound policy
through synchronous mixer adapters against a projected observer snapshot. This
policy was moved into `platform/win32/game_campaign_sounds.inc` without changing
its behavior. The test compares exact PCM, emitter history and cue history with
the private co-op consumer. Projection is a test fixture, not a single-player or
team playthrough. It also covers concurrent XM silence/restarts, audible and muted output, late attachment,
observer motion/turning, voice limits, cancellation and map lifecycle.

The gate passed 46 observer/map cases, 3,680 exact PCM comparisons, 230 cancellation
checkpoints and seven late attachments across 2/4/16 players, BSP/convex/wide maps,
both inventory policies, three sample rates and all three renderers. The largest
fixture admits 64 sounds, 64 event bindings and 16 emitters. Prior co-op, editor,
single-player sound/music, arena, browser and multiplayer regressions and the
current evidence audit passed. All 55 backend files match both distributions.

See [validation evidence](coop-sounds-validation.json) for source/binary hashes and
bound regression reports. Strict GCC syntax checks pass for the session and native
fixture. Full Linux sanitizer validation remains blocked by previously documented
preview/render portability errors; no new sanitizer pass is claimed.

The later [footstep milestone](coop-footsteps.md) adds original walking cues.
Native weapon/enemy/pickup/mover sound callbacks remain quiet in private co-op.
Device integration, other original enemy controllers, weapon/projectile execution,
conversion, team/self-damage policy, individual lifecycle, networking and launch
remain unfinished. All 33 exclusions and existing assets, packs, ROM and saves
are preserved. No sound zones or other excluded features are added.
