# Private co-op original door and lift sounds

Entry 17 remains partial; 17/18 retained features are delivered. This milestone
adds original mover sound effects to the private synchronous co-op session.
Device, network and player-facing launch integration remain.

## Capture and publication

`ssa_coop_session_mover_sounds_set` is a separate opt-in requiring an attached
PCM consumer, exact generation/tick and serialized access. `sounds_info` exposes
enablement, presentation error and endpoint PLAY submission count. Loop
maintenance does not increment the count; valid mixer capacity drops retain
the existing audio policy.

The original sector mover step reports endpoints before clamping the final
height. Each callback copies a snapshot of all mover active bits and original
geometry-derived sound positions. A final world-sync snapshot follows successful
traversal. The fixed batch holds 26 snapshots of at most 25 movers: one endpoint
callback per mover plus final sync. This preserves native command order and
callback positions even when several movers stop in the same tick.

No entity or map pointers survive capture. The borrowed game capture pointer
exists only during `session_step` and clears on every return. Default low-level
traversal stays quiet. Only accepted living ticks publish; paused, rejected,
fatal and native-error batches publish nothing. Capture/dispatch errors stop
only this consumer and latch its presentation error without rejecting committed
gameplay. Publication order is music, footsteps, player sounds, enemy sounds,
mover sounds, then authored effects.

## Native behavior and ownership

Active movers submit original LOOP 0x67 at each native synchronization point.
The transition to inactive submits STOP 0x67 followed by PLAY 0x68. This preserves
native loop maintenance after valid mixer drops. Source XY uses the mean of
incident line endpoints; Z uses the sector floor/ceiling midpoint at capture.
Endpoint tails stay at that position rather than following later mover motion.
Mover sources use a namespace separate from enemies, players, footsteps and
authored effects.

Accepted muted ticks retain active history. Enablement resumes active loops on
the next accepted tick without replaying old endpoints. Disablement stops only
owned mover sources, including one-shot tails. Retry and next-map advancement
reset the mixer, history, errors and counters while retaining enablement;
cancellation preserves the old world and transport. Music detachment disables
this consumer. Pause, fatal state, failure and completion freeze PCM transport.

Original door/lift behavior, collision, hazards, gameplay sound serial, rewards,
input, package and network formats are unchanged. This adds neither a mover
behavior nor a new editor setting.

## Validation scope

The integration gate compares actual native single-player source commands with
the private consumer's ROM PCM and a separate quiet co-op world's gameplay.
It covers every observer, 2/4/16 players, BSP/convex/wide maps,
8000/44100/48000 Hz and Original/Software/Vulkan rendering. Existing door/lift
fixtures are supplemented by simultaneous and staggered lift endpoints at each
format's existing 8/16/25 mover limit. Source fixtures retain static entry sectors
and the existing minimum 30-tick mover wait. Each compared tick renders 64 PCM
frames through the actual mixer in each world.

The focused ASan/UBSan test checks copied snapshots, the 26-snapshot limit,
overflow, invalid map spans/indices/counts, and disabled/null capture. Its actual
consumer with a drop-only source sink checks native loop maintenance, muted
history, resume without old endpoints, callback position, whole-batch rejection
and dispatch failure isolation.

Controlled player placement, private void floors and direct exit placement are
test fixtures. These are not an uninterrupted playthrough or a listening test.
The integration gate passes 88 observer/map cases, 45,056 PCM/quiet-world
comparisons, 12,614 endpoints, 155,730 loop observations, 704 input/pause guards
and 176 first-checkpoint retry/advance cancellations. Its busiest native tick submits
350 source commands. It covers 88 fatal retries, 44 next-map advances and 44
final-completion fixtures, with mute/re-enable twice per case.
See [integration evidence](coop-mover-sounds-validation.json) and
[capture evidence](coop-mover-sound-capture-validation.json).

All 54 Windows targets build. Strict GCC checks pass for the changed production
files and native integration test. All 55 backend files remain unchanged and
identical in both packaged distributions.
Prior co-op combat/lifecycle/audio, actual SLADE editing, arena, browser and
multiplayer regression gates pass. Final evidence audits match current source,
executable and component-sanitizer hashes, including fresh player/enemy/mover
audio results. The existing full native-game sanitizer portability limitation
remains; the focused capture/consumer ASan/UBSan result is not a full-game claim.

Remaining: damage/hurt, impact/projectile and respawn-effect sounds; replacement
banks and remaining gameplay music/device integration; network admission and
simulation; player-facing launch and end-to-end campaign validation. The audio
substep remains unchecked. All 33 exclusions, Asterion, installed packs, ROM,
saves and working features remain.
