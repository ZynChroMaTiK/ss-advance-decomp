# Private co-op original enemy sounds

Entry17 remains partial;17/18 retained features are delivered. This milestone
adds original enemy-controller sound effects to the private synchronous co-op
session. Device, network and player-facing launch integration remain.

## Capture and publication

`ssa_coop_session_enemy_sounds_set` is a separate opt-in requiring an attached
PCM consumer, exact session generation/tick and serialized access. `sounds_info`
exposes enablement, presentation error and controller PLAY submission count.
Distance-loop maintenance does not increment that count; mixer capacity drops
retain the existing audio policy.

CD and generic enemy presentation callbacks copy authored actor index, song,
operation and half-height position into a256-entry batch. No entity pointers or
external audio callbacks survive capture. The borrowed game pointer exists only
during `session_step` and clears on every return. Default low-level traversal
stays quiet. Original AI, attacks, damage, score and gameplay sound serial remain
unchanged. The original D0/D5 controllers emit no attack/pain/death cues; their
silence is preserved rather than assigning new sounds.

Only successful living ticks publish. Rejected, paused, fatal and native-error
batches publish nothing. A capture/dispatch error stops this consumer and latches
its presentation error without rejecting committed gameplay. Publication order
is music, footsteps, player sounds, enemy sounds, then authored effects.

## Native loops and source lifetime

The consumer uses the existing PC enemy range/panning and half-height position
with signed overflow clamping. Controller cues first use their callback position;
live sources then move to the accepted post-tick position. All five native loop
IDs are preserved. CD3a and CE4e callback rows are suppressed as in native PC
audio: original navigation phase, signed distance, corpse state and hysteresis
determine their loops. Private CD storage supplies the same controller values
that the ordinary dispatcher obtains from its registered CD controller.

Accepted muted ticks retain controller loop history and distance-loop state.
Enablement resumes currently eligible loops on the next accepted tick, without
replaying old one-shots. No decoder is owned by gameplay and no device is opened.
Generic loops are otherwise requested only by controller events, preserving
native mixer drops instead of retrying dropped generic loops every tick.

Sources use a separate namespace keyed to each authored enemy's single lifetime
within the map attempt. Removed enemies stop their loops and leave one-shot tails
at their last accepted position. Those tails retain their private key so disabling
the consumer can stop them too; this differs from native RETIRE's anonymous tail
ownership without changing its sound or position. A projectile reusing the pool
address cannot move or restart the old source. Footsteps, player sounds and
authored effects use different namespaces.

Retry and next-map advancement create a fresh mixer and clear counters, loops
and errors while retaining enablement. Cancellation preserves the old world and
transport. Music detachment disables this consumer; muted history continues on
accepted ticks. Pause, fatal state, failure and final completion suspend PCM.

## Validation

The gate compares native single-player audio source commands against the private
consumer's PCM and checks a separate quiet co-op world for gameplay changes.
It covers all12 original controllers, every observer,2/4/16 players, BSP/convex/
wide maps,8000/44100/48000Hz and Original/Software/Vulkan rendering.

Results:264 observer cases,479600 PCM/quiet-world comparisons,2112 native
one-shots,29480 native loop observations,352 source retirements,1584 input/pause
guards and528 cancellation checkpoints. There are264 explicit advances,264
fatal retries,264 final-completion fixtures and220 injected presentation overflows.
Mute/re-enable runs twice per case, retaining independent native loop history.
Silent D0/D5 cases are checked explicitly.

Fixtures reset non-boss positions, replenish the stationary target's health and
impulse, and use direct damage for pain/death. Bosses use their existing bounded
reinforcement groups. Exit placement, private void floors and a wrapped native
visibility callback provide lifecycle and overflow fixtures. These are not an
uninterrupted playthrough, a listening test or a playable co-op completion claim.

The focused ASan/UBSan capture gate checks all256 copied slots, overflow, ten
invalid cases, native-loop suppression, height clamping and disabled/null capture.
An independent dropped-request sink also checks generic-loop starvation,
idempotent enablement, explicit restart, both CD/CE hysteresis boundaries, corpse
stops, source retirement/reuse and isolated presentation failure. This command
contract test uses the actual consumer with a drop-only audio sink; the larger
gate uses actual ROM PCM and native single-player callbacks,64 frames per tick.
Strict GCC checks pass. See [validation evidence](coop-enemy-sounds-validation.json).

All53 Windows targets build. Prior co-op, actual SLADE editing, arena, browser
and separate-process multiplayer regression gates pass. Final evidence audits
match current sources/binaries and component sanitizer reports. All55 backend
files remain identical in both packaged distributions.

Remaining: damage/hurt, impact/projectile, mover and respawn-effect sounds;
replacement banks and remaining gameplay music/device integration; network
admission/simulation; player-facing launch and end-to-end campaign validation.
All33 exclusions, Asterion, installed packs, ROM, saves and working features remain.
