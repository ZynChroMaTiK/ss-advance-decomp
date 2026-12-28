# Private co-op original hurt sounds

Entry 17 remains partial; 17/18 retained features are delivered. This milestone
adds player hurt cues 15/16 to the private synchronous co-op PCM consumer,
including damage from original enemies, projectiles and environmental lava.
Impact/projectile effects and respawn effects remain separate work.

## Capture without changing damage

`ssa_coop_session_damage_sounds_set` is a separate opt-in requiring an attached
PCM consumer, exact generation/tick and serialized access. `sounds_info` exposes
enablement, presentation error and PLAY submission count. Mixer capacity drops
retain the existing audio policy and still consume the presentation gate.

The private campaign damage adapter retains its existing local damage projection
and original health, armor, immunity, timer, hit-count, reward and Friendly fire
rules. An optional borrowed void callback copies eligible hurt candidates into a
256-entry value batch. Environmental lava uses the same capture boundary.
Original bomb and Time Strike request callbacks copy their flash requests into
the ordered batch too. No entity pointer survives capture, and neither capture
nor audio dispatch can reject committed damage.

The callback and its context exist only during `session_step` and clear on every
return. Default low-level traversal remains quiet. Only accepted living ticks
publish; rejected, paused, fatal and native-error batches publish nothing.
Malformed or overflowing capture and dispatch failure stop only this consumer
and latch its presentation error. Whole-batch validation precedes publication.

## Original per-player sound gates

Each player has a private presentation request. A hurt candidate plays only when
that request is zero, then sets it to the original count 9. Weapon 8/9 requests
overwrite that player's request at their original callback position in the batch.
The consumer runs `ssa_palette_effect_step` on private palette copies after the
accepted tick. This preserves normal hurt decay, bomb/Time Strike decay, flag-8
behavior, parity, byte wrap and the final count-1 transition.

These copies do not change the visible palette, the observer's `hurt_flash`, or
gameplay state. Muted accepted ticks still advance the gates; enablement never
replays old hurt cues. The observer is centered and peers use the existing PC
range/panning policy. Sources occupy their own namespace, use the copied callback
position, then move to accepted player positions. Disabling stops only their
owned tails.

Retry and next-map advancement reset the mixer, gates, counters and errors while
retaining enablement. Cancellation preserves the old world and transport. Music
detachment disables this consumer. Pause, fatal state, failure and completion
freeze PCM. Publication order is music, footsteps, player sounds, enemy sounds,
mover sounds, hurt sounds, then authored effects. No device, network, package,
input or player-facing launch change is included.

## Validation

The focused ASan/UBSan gate compares 49,152 original damage calls and 1,024
ticks of a sixteen-player presentation sequence. It covers native armor/difficulty/god-mode
gates, repeated hits, both weapon-flash requests, control locking, timer wrap,
muted history, source drops, 256 copied slots, overflow, invalid values/counts,
late invalid-batch rejection and isolated dispatch failure. The reference uses
the original damage and palette routines; the sink validates source identity
and centered/remote commands without owning a device.

The integration gate passes 154 observer/weapon cases, 98,560 native PCM and
quiet-world comparisons, 1,936 hurt cues, 176 committed weapon flashes, 924
guards, 308 first-checkpoint retry/advance cancellations and 132 injected capture
overflows. It covers 2/4/16 players, BSP/convex/wide maps, 8000/44100/48000 Hz and
Original/Software/Vulkan rendering. Each tick compares 64 actual mixer frames.
There are 154 fatal retries, 154 next-map advances and 154 final completions.
The PCM oracle isolates this consumer; earlier audio consumers have separate
regression gates. Combined device playback remains part of later integration.

All 55 Windows targets build. Strict GCC checks pass for the changed production
files and integration test. Original combat, pickup, enemy-control, weapon and
projectile component sanitizer gates pass, as do the earlier player, enemy and
mover capture sanitizer gates. The actual SLADE control and encounter editors
pass their checks. All 55 backend files match both packaged distributions.

The prior co-op combat, progression, lifecycle and audio regressions pass, along
with the arena, browser, multiplayer-content and editor checks. The final evidence
audit passes through the Friendly fire, weapon, projectile, controller, boss,
lifecycle and audio reports. It verifies current source/executable hashes and
the hurt gate's exact input-package hashes; no stale report was marked current
without executing its required gate.

Native CE melee, CF projectiles and lava supply damage. Fixtures activate enemies
outside the existing 128-unit spawn clearance before close placement, reset
enemy/target positions, replenish target health, and keep the target nearest in
every team size. For Time Strike comparisons, god mode isolates its live effect's
blast policy, while target immunity and deferred contact impulse are reset in
both worlds to isolate hurt presentation from player/contact scheduler phases.
Bomb/Time Strike casts and their requests remain native. These controlled traces,
private void floors, direct exit placement and wrapped visibility-callback floods
are not an uninterrupted playthrough or listening test. Normal combat and
Friendly fire behavior have separate regression gates.

See [integration evidence](coop-damage-sounds-validation.json) and
[capture evidence](coop-damage-sound-capture-validation.json). The focused capture
sanitizer is not a full native-game sanitizer claim; the previously documented
full-game portability limitation remains.

Remaining: impact/projectile and respawn-effect sounds, replacement banks,
remaining gameplay music/device integration, network admission/simulation,
player-facing launch and end-to-end campaign validation. The audio substep stays
unchecked. All 33 exclusions, Asterion, installed packs, ROM, saves and working
features remain.
