# Private co-op original player sounds

Entry17 remains partial and17/18 retained features are delivered. This milestone
adds a separate original-ROM player-effects consumer to the private synchronous
session. It does not open a device or expose a playable/networked co-op mode.

## Capture and publication

`ssa_coop_session_player_sounds_set` requires an attached PCM consumer, exact
session generation/tick and serialized access. It defaults off and is independent
of footsteps, authored sounds and ambient emitters. `sounds_info` exposes its
flag, error and captured cue-submission count, including accepted mixer drops.

The capture covers original weapon play/stop events for all ten weapons, pickup
sounds for the canonical collector, original switch Use, jump/touchdown and
individual death sound17. Weapon callbacks retain their existing quiet return
values. The original simulation does not receive playback handles or callbacks.
No gameplay sound serial, score, inventory, controller, input or package changes
are caused by enabling this consumer.

A256-entry value buffer holds player index, song, operation and copied position.
A borrowed private pointer exists only during session traversal and is cleared
on every return. It is never serialized, retained in a native world copy or
passed to an external sink. Rejection/pause/fatal/native-error batches publish
nothing. Overflow latches a presentation error, stops this consumer and cannot
reject an already committed gameplay tick. Retry/advancement clears that error.

Jump/landing observes original before/after body state, jump edges and control,
health, hover and gravity gates. Its phase matches the original: snapshot before
players, observe after enemies and before movers. It does not change physics.
Camera footsteps remain in their separate existing consumer.

## Playback and lifetime

Music commits first, followed by footsteps, player effects, then authored effects.
The observer is centered. Teammates use existing PC positional-player falloff.
Sounds start at copied callback positions; positional tails then follow accepted
player positions. Numeric source tokens occupy a separate namespace from footsteps
and authored effects, so toggling this consumer cannot stop their sources.

Original knife/Uzi/minigun loops (12/16/19 hexadecimal) sustain only while their
original controller remains firing, held, healthy, usable and not switching.
Native wind-down cues stop the previous loop. Accepted ticks move remote sources
and retire ineligible loops. Muting stops owned effects; re-enabling resumes
eligible held loops without replaying old one-shots. Playback uses the existing
ROM synthesizer, priorities, voice limits, falloff and limiter.

Retry/advancement retains enablement but constructs a new mixer and resets cue
counts, loop state and errors. Cancellation preserves the old world, transport
and counters. Music detach disables this consumer. Pause, fatal, failed and
complete sessions retain the existing silent/frozen PCM contract. Individual
respawn preserves the user's weapons/ammo policy; no new respawn rewards exist.

## Validation

The focused runner compares weapon PCM with the existing native single-player
sound callbacks, projected to the canonical shooter/listener, and independently
compares every shared tick with a quiet co-op world. Fixtures exercise all ten
weapons, mute/re-enable during fire, stale/invalid/paused commands, all observer
slots, BSP/convex/wide maps,2/4/16 players,8000/44100/48000Hz and all three renderers.
Separate native references cover pickup, jump/landing, death and switch sounds.
Controlled void floors/positions exercise respawn, fatal publication suppression,
retry cancellation and advancement; an injected pickup callback exhausts the cue
buffer to verify presentation-error isolation. These are deterministic fixtures,
not a listening test or uninterrupted campaign playthrough.

The focused gate passes220 weapon/observer cases and52800 weapon PCM/quiet-world
comparisons, plus23760 event PCM/quiet-world comparisons across88 event cases.
There are880 weapon input/pause guards,88 retry cancellation checkpoints and44
injected overflow cases. The event cases also cover44 requested respawns,
44 total-wipe retries,22 next-map advances and22 final completions. These explicit
completion fixtures do not constitute a playable co-op completion claim.

A separate ASan/UBSan gate verifies the256 copied slots, overflow, invalid player,
song, operation and count, and disabled/null capture. Strict GCC checks pass;
this is not a full-native-game sanitizer claim.

All52 Windows targets build. Prior co-op, actual SLADE editing, arena, browser
and separate-process multiplayer regression gates pass. Final evidence audits
match current sources/binaries and component sanitizer reports. All55 backend
files remain identical in both packaged distributions.

See [validation evidence](coop-player-sounds-validation.json).

Remaining: damage/hurt, enemy, impact/projectile, respawn-effect and mover sounds;
original replacement-bank integration; remaining gameplay music/device plumbing;
network admission/simulation; launch and end-to-end co-op campaign validation.
All33 exclusions, Asterion, installed packs, ROM, saves and working features remain.
