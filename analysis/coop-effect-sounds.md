# Private co-op original effect sounds

The later [observer presentation update](coop-visuals.md) animates the same
committed events in detached storage, including silent muzzle flashes. The
audio-only milestone below describes the original capture and sound policy.

Entry 17 remains partial; the retained roadmap remains 17/18. This work adds
original weapon impact, projectile explosion, Time Strike landing and requested
respawn sounds through `ssa_coop_session_effect_sounds_set`. It does not add
custom effect definitions, visual particle actors, networking or a launch path.

## Capture and capacity

The existing co-op traversal suppresses cosmetic type-96 particles. Allocating
them in the gameplay pool would change projectile availability and scheduling.
The sound adapter instead runs original `ssa_particle_create` cue selection on
detached storage. A copied native pool checks whether a gameplay slot is free
at that callback. A full pool suppresses particle-derived sound; no real slot
is reserved, no entity is inserted and no particle animation/lifetime is run.
This is the private co-op presentation policy, not a reproduction of the
original shared particle pool's occupancy across later ticks.

Original particle IDs 8–15 remain silent. The original sound table supplies
IDs 0–7, including explosion and respawn cues. Time Strike's first floor contact
uses its existing native landing callback and needs no spare particle slot.
Projectile callback bindings are restored after native execution, including
failure. Default low-level traversal remains quiet.

Weapon impacts run original `ssa_weapon_impact` with a private presentation
random state. Knife blood-height jitter advances on accepted muted ticks too.
Neither `game.impact` nor the gameplay random state is changed. A 256-entry batch
copies only songs and positions; the game borrows its capture pointer only
during the session step or requested respawn operation.

## Publication and ownership

Only accepted living ticks or a fully committed requested respawn publish.
Rejected, paused, fatal and native-error steps discard their capture. Whole-batch
validation precedes publication. Capture overflow or dispatch failure stops and
latches only this sound consumer; committed gameplay and respawn remain accepted.

Every cue uses the native particle `play_at` distance policy, including sounds
caused by the observer. Positions are stationary callback snapshots. A dedicated
source key owns the consumer's one-shot tails; it is never moved or rebound to
a reused projectile slot. Disabling stops only those tails. Muted cues are not
replayed, and idempotent enablement does not restart sounds.

Calls require an attached PCM mixer, exact generation/tick and serialized access.
Retry and next-map advancement retain enablement and reset random state, counters,
errors and mixer. Cancellation preserves the old state. Music detachment disables
the consumer. Pause, fatal state, native failure and completion freeze transport.
Tick publication order is music, footsteps, player, enemy, mover, hurt, effects,
then authored sounds. A requested respawn publishes after its generation change.

## Validation

The focused ASan/UBSan gate passes 1,616 particle/capacity cases, 4,096 original
knife RNG/position steps, copied-value bounds, full-pool suppression, independent
Time Strike landing, muted history, valid mixer drops, late invalid-batch
rejection and isolated dispatch failure. Strict GCC checks pass.

The expanded integration gate passes 197,120 PCM/quiet-world comparisons across
308 observer/weapon cases, with 1,812 cue submissions, 1,848 guards, 396 first-checkpoint
retry/map advance cancellations, 286 injected overflows and 22 requested respawns. It
includes wall impacts, 88 map advances and 308 final completions, with all three
renderers and 8000/44100/48000 Hz. Each tick compares 64 stereo PCM frames,
isolating this consumer from the separately tested earlier audio consumers.
All 56 Windows targets build, and both SLADE editor checks pass. All 55 backend
files match both distributions. Prior co-op combat, progression, lifecycle and
audio regression suites pass, along with arena, browser, multiplayer-content and
admission checks. The final rebuilt effect test passes against regenerated inputs.
The closing evidence audit verifies current sources, executables, input packages
and prior reports through the complete Friendly fire/combat/lifecycle/audio chain.

See [integration evidence](coop-effect-sounds-validation.json) and
[capture evidence](coop-effect-sound-capture-validation.json).

The independent single-player scheduler uses original impact/particle routines
with detached presentation storage too. Fixtures reset nearest player/enemy
positions, use god mode, private fatal floors, direct exit placement and callback
floods. These tests are not a listening test, an uninterrupted playthrough, or a
claim to match original particle allocation lifetimes. Combined device playback
and native visual effects still require integration.
Focused sanitizers do not imply full native-game sanitizer coverage; the existing
full-game portability limitation remains.

Remaining: replacement banks, original gameplay music/device integration, native
visual presentation, synchronized co-op admission/simulation, player-facing launch
and end-to-end campaign validation. The audio substep stays unchecked. Preserve
Asterion, installed packs, ROM, saves, working features and all 33 exclusions.
