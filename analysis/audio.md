# Native audio integration

## Wave-envelope driver recovery, 2026-10-23

The32-sample wave channel now follows the envelope state machine at
`080C49E0..080C4D0C`, separately from pulse/noise hardware envelopes. Its
attack, decay, sustain and release countdowns run on native sound frames,
with the original extra countdown step every15 frames. Sustained volume is
refreshed every seven driver steps; it is no longer refreshed on every64Hz
hardware-envelope tick. Echo lifetimes still count ordinary sound frames.
Note setup consumes the initial countdown step, as in CgbSound.

A wave with nonzero sustain and zero volume now stays active, so later volume
commands can restore it. The previous generic PSG initialization retired that
note permanently. The corrected driver also holds silent sustain states during
later volume changes. PCM and pulse/noise envelopes, synth replacement voices,
user-requested music/effect balance and independent effect ownership are retained.

`tests/test_audio_wave_envelope.py` runs31668 isolated original-driver
comparisons, including2097 extra-step frames and128 continuous note traces
through volume changes, decay, sustain, release and echo. The native render
fixture covers silent-note recovery at six output rates, countdown holding,
pause/resume and identical output across buffer sizes. These are included in
`test-audio`. See `audio-wave-envelope-validation.json`.

Validation:716281 native audio checks pass on GCC ASan/UBSan/leaks and Windows
MSVC, with all131 sequences audible and no decoder errors or clipped output.
SoundFont/MIDI settings checks, all11 focused CTests and the rebuilt executable's
180-frame hidden/muted Vulkan resize launch pass. The older bus-gain fixture
now supplies a settled wave sustain countdown instead of an inconsistent
zero-sustain state. See `windows-audio-wave-envelope-validation.json`.

This recovers wave driver state and cadence within the existing native sound
frame scheduler. It does not claim cycle-identical alignment of sequence
commands, analogue filtering or pulse/noise hardware envelope phase. Physical
listening remains manual; no new matching-C function is counted.

## Sampled-instrument pitch recovery, 2026-10-23

PCM notes now use original `080C3D84`, with the key table at `083E8D94` and
fixed-point factors at `083E8E48`. The native implementation interpolates the
two factors at8-bit fractional precision, then takes the high32 bits of their
product with the sample header's frequency. This preserves both original
integer truncations. The earlier equal-tempered floating-point approximation
also clamped pitch to127; bends/modulation can now reach the driver's upper
bound of178+255/256. The existing host policy for negative pitches is retained.

Each voice caches its resulting playback step until pitch changes. The unused
128-double pitch table is removed from the audio object. Original music,
retained PCM in SoundFont/MIDI music, and sampled effects share the corrected
path. User-requested gains, channel ownership, spatialization, music policy and
MIDI synchronization are unchanged. This is frequency recovery, not a claim of
hardware-identical PCM resampling, filtering or PSG envelope timing.

`tests/test_audio_pcm.py` executes the original routine for14336 frequency/key/
fraction combinations, including all256 byte keys and unsigned frequency
boundaries. It then checks1116 real-instrument note starts across62 PCM tone
records and six output rates, with13387 playback-step/position comparisons,
including1487 cases above note127. Changing and repeated bend/tune/modulation
values exercise cache refresh and reuse. UBSan passes. The oracle is included
in `test-audio`; see `audio-pcm-validation.json`. Physical listening is not
claimed. No new matching-C function is counted.

The rebuilt Windows executable and GCC ASan/UBSan/leak checks both pass667523
audio assertions across131 audible sequences (35,640,000 rendered frames),
with zero decoder errors and zero clipped output samples. SoundFont checks
pass46220 assertions across26 music sequences; Windows MIDI/settings checks,
all11 focused CTests and a180-frame hidden/muted Vulkan resize launch pass.
See `windows-audio-pcm-validation.json`. The source ROM SHA-1 is unchanged.

## Sequence modulation recovery, 2026-10-23

Vibrato, tremolo and pan modulation now follow original `080C3936..080C3988`:
one update after each active track's sequence tick, including waits. Previously
the host advanced every sound frame, independent of song tempo. Delay counts
only while speed and depth are nonzero. Note start (`080C3C4C`) reloads delay;
only a nonzero delay resets phase/value. Undelayed modulation carries across
notes. LFOS/MOD commands with zero arguments reset phase/value (`080C3D5C`,
`080C3D70`). Ended tracks retain their final modulation during release tails.

The signed8-bit modulation value now retains original integer truncation and
the descending-wave overflow behavior for large speeds. `080C47CC` applies it
as1/16-semitone pitch,1/128 volume gain, or one unit of signed pan. This corrects
the former quarter-depth vibrato and doubled tremolo/pan modulation. Original
PCM/PSG and the SoundFont/MIDI adapters consume the same sequencer state;
hybrid control delivery also follows sequence ticks. Music/SFX gains, instrument
mapping, MIDI delay, concurrency and PSG envelope clocks are unchanged.

`tests/test_audio_modulation.py` compares12000 tick states,1024 note resets,
1792 command cases and8192 pitch/volume/pan results with isolated original ROM
instructions. `tests/audio_modulation.inc` drives18 sample-rate/tempo combinations
through actual audio rendering, verifies synth control delivery, buffer-size
invariance and pause/resume. SoundFont samples and Windows MIDI control values
also have directed pitch/volume/pan cases. These run through `test-audio` and
the existing audio-settings suites. See `audio-modulation-validation.json`.

Validation:667523 audio checks on GCC ASan/UBSan/leaks and Windows MSVC,
131 audible sequences with zero decoder errors/clipped output,46220 SoundFont
settings checks across26 music sequences, Windows MIDI/input/settings checks,
all11 focused CTests, and the rebuilt executable's180-frame hidden/muted Vulkan
resize launch. See `windows-audio-modulation-validation.json` and the refreshed
audio/settings reports. The initial SoundFont reference fixture retained old
release tails; it now starts each comparison with a fresh reference synth.

This recovers modulation state and its application, not the GBA's full analogue
audio output. Hardware sweep, exact PSG envelope/oscillator phase and DAC
filtering remain outside this change; physical listening is not claimed.

## Noise-channel pitch recovery, 2026-10-23

The native noise oscillator now uses the original `080C4880` channel4 branch
and its60-entry pitch table at `083E8F2C`. It clamps notes to the original
range, ignores fractional pitch and bypasses pulse/wave pitch rounding. The
previous musical-note approximation and one-shift-per-output-sample cap are
removed. SOUND4CNT_H's divider/shift now clocks all required polynomial steps,
including multiple steps per sample, with an exact integer-valued remainder.
The four noise instruments in the effect bank at `083E969C` use this path.
Pitch changes discard complete old-divider periods before advancing the new
sample, so a large upward bend cannot replay old elapsed time as a burst of
fast-noise work. The oscillator advances at most66 times per output sample
at the minimum supported8kHz output rate.

This changes noise pitch only: the existing host polynomial phase/output,
envelopes, volume balance, spatialization and independent effect ownership are
retained. It applies to ROM effects in every music mode. It does not claim
hardware-identical waveform filtering, envelope timing or oscillator phase.

`tests/test_audio_noise.py` executes the original pitch routine for1280
note/fraction combinations, then checks2,359,296 host sample states across
all four instruments, six output rates, pitch controls and both noise widths.
829,888 samples require multiple polynomial steps. Another15,360 checks cover
changing pitches and the per-sample work bound. It runs under UBSan and
is included in `decomp.ps1 test-audio`; see `audio-noise-validation.json`.
Clock semantics follow [GBATEK SOUND4CNT_H](https://raw.githubusercontent.com/mgba-emu/gbatek/master/gba.md#gbasoundchannel4noise).
These are register/clock checks, not a physical listening comparison.

The full audio suite passes660,832 checks across131 audible sequences with
zero decoder errors or clipped output samples, under GCC ASan/UBSan/leak
checks and Windows MSVC. The Windows Release build and all11 focused CTests
pass; a muted hidden-window180-frame Vulkan resize launch also passes.
The Linux audio runner now links libm, required by existing scene sources it
includes. No campaign playthrough or new matching-C function is claimed.

The fixed mix adjustments below describe Original music mode. SoundFont mode
now retains every ROM sampled instrument and replaces only PSG music, with
unity gain before the Music volume slider, sequence fades and overload-only
peak protection. It does not inherit Original's fixed PCM boost/music cut.
See [audio settings](audio-settings.md) for the hybrid route and focused checks.

`play-native.cmd` now plays original ROM sound effects and the level soundtrack.
Overall music amplitude is now50% (-6.02dB) of the previous mix. This applies
equally to every music sequence and PCM/PSG instrument, including menus, map,
gameplay, boss and end cues. Menu clicks and player/enemy/world effects retain
their existing levels. The recovered note volumes, sample-to-wave balance,
timing, fades and channel ownership are unchanged; the reduction is applied at
the music output before effect headroom mixing.
M toggles the automap during gameplay; mute remains available through volume
controls and M on non-game screens. `--mute` starts silently; `--no-music` keeps effects while disabling
the background song. Start/restart shows the original pre-level map with its
start cue (command3). Fire confirms the map; its screen fade completes before
gameplay begins with the level soundtrack (command2). Restart clears active sounds while
preserving these settings. A missing or failed output device is logged and the
game continues silently.
The death/restart notice and level-clear screen now select their original
music cues once. End-screen transitions clear old effects so frozen controllers
cannot leave a weapon/enemy loop playing. The death voice is emitted afterward
and can still play. `--no-music` suppresses the music cues and keeps effects.
Original language/title/new-game menus now precede the first map. Audio starts
silent on language selection; confirming it requests the original menu command8.
Navigation/confirm/back/boundary effects and the menu Music On/Off setting are
bound. New Game requests its original fade before transitioning to the map cue.

Footsteps now play while walking or strafing on the ground in either camera
mode. The original alternating sounds13/14 follow the camera bob cadence.
The native composition suppresses them without movement input, after less than
1/16 unit of horizontal displacement, or while airborne/dead. The recovered
camera/physics routines remain unchanged. This avoids walking sounds while
jumping, standing still or pushing against a wall.

The native jump extension now plays a non-vocal bootstep (sound14) once on
actual takeoff, replacing the hurt grunt at the user's request. Landing plays a
local boot impact (sound13), including
stationary landings and falls. Both use the ordinary player-effect path/source1,
without distance attenuation or camera-dependent panning. Held Space, rejected
airborne presses, disabled jumps and death/respawn do not generate takeoff cues.
The normal bob footstep is suppressed on the landing frame to avoid doubling it.

The composition snapshots player position/velocity, jump latch, health and
control flags before the entity phase, then checks the result immediately
before movers. A jump requires a newly consumed edge and a grounded body
actually rising above its floor; a landing requires a descending airborne body
to reach the floor. Movers and later scripts cannot masquerade as that contact.
Original physics, camera and controller routines are unchanged. This audio is
a PC extension alongside the requested jump, not an original GBA jump feature.
The updated audio suite passes660209 checks under GCC ASan/UBSan/leak detection
and MSVC, including eight takeoffs/eight landings across moving and stationary
jumps, both camera views, legacy and source-aware sinks, held/rejected input and
disabled controls. All131 populated songs still render without decoder errors
or catalogue clipping. Windows audio buffering/restart checks pass with music
enabled and disabled (output muted, no physical listening claim). All121 native
Windows libraries/frontend rebuild; executable SHA256:
`19d3155b12804e7faa20bca6d2bbaf62085c63a7bd1a65a42584443c870c422f`.

Enemy, activation and impact sounds now pan and attenuate with distance from
Sam. Turning or moving updates their direction. H keeps the listener at Sam's
eye, rather than moving it behind him with the chase camera. Sam's weapons,
footsteps and music stay centered. Pickups and doors now use world positions.
Each door owns its movement loop; its stop cue cannot leave that loop running
or stop another moving door. Multiple CD and CE enemies emit independent loops.

## Recovered data and native playback

The ROM's08C3EAC routine indexes the136-entry song table at083E99D0. Five entries
are empty;105 effects/jingles and26 music sequences are populated. Headers point
to instrument banks, tracks and PCM/wave data. Music selection at08008FBC reads
the14-entry campaign table at0844A9DC: level0 selects song0x73. The two remaining
diagnostic maps have no entry in this table and request no music.

`src/audio.c` reads this data without executing ARM instructions. It handles wait
and note durations, running status, ties/EOT, pattern calls/returns, repeats,
jumps, tempo, instruments, key/rhythm splits, volume, pan, pitch controls and LFO
parameters. Rhythm-note identity is retained separately from remapped instrument
pitch so tied percussion can be released correctly. Per the latest PC audio
request, player0 is reserved for music (song IDs6E..85). Each music sequence
track owns one voice, replacing only its own preceding note/tail at note-on.
Effects and menu cues use32 independent sequence instances and64 separate
oscillators. Repeated copies of the same sound can coexist, with separate
positions, clocks, envelopes and PCM/pulse/wave/noise phases. The original ROM
route is only a free-slot hint; it does not reserve exclusive hardware voices.
Footsteps13/14 therefore cannot replace the soundtrack, and still work with
`--no-music`. Output is signed stereo PCM with linear sample resampling and
pulse,32-step wave and LFSR noise synthesis.

Effect instances remain occupied through release/echo, even after the sequence
ends. Local centered effects have priority over positioned enemy/world effects
at both instance and oscillator capacity, including their release/echo tails.
Allocation first uses free slots, then recycles world effects before local ones.
Within a class, old instances and released/old notes yield first. Incoming world
sounds are dropped if all eligible storage belongs to local sounds. Music is
never a candidate. The native APIs classify NULL-position play as local; world
play_at/source positions remain lower priority even after their emitter retires.
Stop(song) stops every instance of that ID, without affecting other IDs/music.
Move(song,point) updates the newest positional instance without restarting it.
These legacy ID-only calls remain available for old sinks and diagnostics.
The Windows composition now uses the source API: each numeric emitter identity
owns its effects independently. PLAY permits overlapping one-shots; LOOP
ensures one instance per(source,song), moving it without a restart; MOVE updates
every positional sound attached to that source; STOP affects only its matching
sound (or all of that source with the song-count sentinel). RETIRE ends its
loops and detaches one-shots at their final position, retaining death tails.
No live gameplay pointer crosses the audio worker boundary.

PSG voices now follow instrument-defined attack, decay, sustain and release
instead of holding full volume and applying a generic fade. Rates count64Hz
steps; sustain uses4-bit levels, and zero rates skip phases. A fractional sample
clock keeps this timing independent of render-buffer boundaries. Envelope peaks
now follow the driver's integer volume goal instead of always reaching15.
The public
[MP2K CgbSound implementation](https://github.com/pret/pokeemerald/blob/master/src/m4a.c)
was used as an additional reference for the instrument envelope format.

The CD08/CD09 extension commands now set pseudo-echo volume and length. Each
new voice copies these settings, so a later track change cannot change an
already playing note's tail. This holds the oscillator at a low level after
release; it does not replay a delayed recording. PCM envelopes now use the
driver's8-bit attack/decay/sustain/release arithmetic, including the exact
release threshold and sustain-zero transition into the tail. Tail length
counts sound frames independently of tempo and PSG's64Hz envelope clock.
PSG tails use ceil(volume_goal*echo_volume/256), including quieter notes.
Stop/restart clears tails immediately; mute advances them silently.

## Channel ownership and sample/PSG balance

The original SoundMode call at080C3E48 uses0092D300. Executing its field setup
at080C43E6 confirms three PCM channels and PCM master13. The original
080C3BBE..080C3C32 allocator shares those three channels and four exclusive PSG
channels across players, using release status, priority and track addresses.
That recovered allocator remains an explicitly test-only reference. The latest
user request supersedes its use in the PC mixer: music is monophonic per
sequence track, while effects have independent voices and can overlap even
when using the same PSG type. This is a deliberate native-port extension.
The BA command still records priority, but cannot suppress an independent PC
effect or steal a music voice.

Track volume/pan at080C47CC, note velocity/rhythm pan at080C3AC4 and PCM envelope
gain at080C3356 now retain their integer truncations. Driver byte2 is right,
byte3 left. Removed the arbitrary music0.28/effects0.7 gain split. PSG volume
goals come from080C4978; the wave channel uses the original five-step DAC table
at083E8F68. Full and reduced-volume fixtures verify all five instrument types,
including the relative sample/wave amplitudes and stereo orientation.

User-requested PC balance adjustment: all sampled voices now receive a 2x
(+6.02 dB) output-bus gain. This applies equally to sampled music/percussion,
effects and footsteps. It follows the recovered note/envelope
arithmetic, preserving instrument dynamics, stereo, fades, distance and tails.
Music PSG gain and wave DAC levels are unchanged. This is an intentional PC mix
adjustment after listening feedback, not an additional claimed ROM behavior.
The ARM packed PCM mixer at080C3394 confirms the existing multiplication scale;
there was no newly discovered missing driver factor to justify the boost.
The tests keep the ROM volume proof separate from the host output gain.

132 representative slot/player combinations verify that PCM receives the same
boost, with a reference signal at6912/6976 stereo units instead of3456/3488.
Three simultaneous reference voices sum to20736/20928 without clipping.
The catalogue now explicitly rejects clipping for every tested song, and both
the GCC and MSVC audio-enabled completion checks reject clipped output too.
The catalogue renders35,640,000 frames across131 populated songs, with a peak
of27,377/32,767 and zero clipped samples with independent voices. The48kHz first-level
completion also produces zero clipping across3,722,400 mixed frames.

Gameplay effects now receive an additional1.5x (+3.52dB) bus gain: world and
enemy sounds, player weapons/voices, pickups, doors, impacts and footsteps.
This applies to both sampled and PSG effects. Song IDs7..6D identify this
group; menu cues1..6 and music6E..85 keep their previous gain.2,310 reference
cases cover every player, all five instrument types and category boundaries.
The positional tests retain their exact stereo/distance ratios at the new gain.

A direct50% boost caused562 clipped samples in the first-level combat route;
25% still caused31. The final50% boost includes effects-only peak protection:
keep music/menu contributions unchanged, then apply separate linked-stereo
local and world gains that fit the mixed output within+/-32760. Local effects
receive headroom first. The world limiter cannot alter the local limiter state
or suppress its volume while recovering from an enemy burst. Attack is immediate; gain
recovers with a100ms time constant and settles to unity within1e-6. This
preserves stereo balance and avoids boosting distortion when several effects
overlap. The limiter state resets on level/device reset and advances while muted.
Tests verify exact linked-stereo peaks, unchanged music through recovery,
recovery timing, reset, mute and arbitrary buffer splits. The complete route
now has1,011,272 frames with some effects attenuation/recovery on Windows, zero hard-clipped
samples and zero decoder errors. Note data and per-note arithmetic remain
intact; channel allocation follows the requested PC concurrency policy above.

The normal first-level route reaches16 active effect instances,11 effect
voices and5 music voices. No effect instance or voice is recycled during that
route. The current Windows route finishes in4,977 ticks with2,623 notes and3,981,600 mixed frames.
The shared sanitizer/MSVC catalogue and concurrency suite passes651,003 checks,
including all131 populated songs, six concurrency/tail scenarios and six
source/world integration scenarios. Windows
WinMM buffering, worker progress, mute, music-on/off, menu/map cues and restart
also pass with output muted; physical listening remains unverified.

The ROM initializes SOUNDCNT_L=77 and SOUNDCNT_H=A90E. Host oscillator levels
use their100% PSG/FIFO ratio. As an independent scaling reference, mGBA's
[GBA mixer](https://github.com/mgba-emu/mgba/blob/master/src/gba/audio.c) and
[PSG mixer](https://github.com/mgba-emu/mgba/blob/master/src/gb/audio.c) show
the separate hardware gains. No emulator code is linked into the port.

### Wave bass pitch and quieter wave levels

The first-level bass uses music-bank wave instrument1 (also shared by7),
with its32-step waveform at083E9980. The former host renderer incorrectly
used the pulse oscillator's frequency for wave instruments. Original C4880
produces the same period register for both kinds, but the wave's32-step
hardware cycle runs at half the pulse frequency. Instruments with bit8 set
also round that period according to SOUNDBIAS40 (C4D18..C4D4C). Native pulse
and wave pitch now use the actual ROM period tables at083E8E90/083E8F14,
including low-note clamping, fractional pitch and register rounding.

The earlier wave gain conversion selected the correct DAC setting but then
scaled a centered sample smoothly. The DAC instead truncates the raw nibble:
25% maps15 to3,50% to7,75% to11, and100% to15. This made25% output25% too loud
and50% output about7% too loud. The corrected path applies that integer
conversion before centering, with no instrument-specific normalization.
Hardware period and nibble semantics are cross-checked against the original
[mGBA PSG implementation](https://github.com/mgba-emu/mgba/blob/master/src/gb/audio.c).

At first-level volume105, bass note40 now uses41.21761Hz instead of about82Hz.
Velocity44 selects goal4/25% DAC and1536 peak-to-peak host units (formerly1920);
velocity108 selects goal10/75% DAC and5632 units (formerly5760). This correction
applies to every wave instrument, including the other waveform shapes.

`tests/test_audio_wave.py` checks all six music-bank wave instruments
(1,5,7,18,24,32), three distinct waveforms,960 original CgbSound note-on cases,
3,840 original pitch-register cases across both pulse channels and wave,
and every combination of16 envelope levels and16 sample nibbles. Note-on cases
cover full/quiet velocities, four track volumes and low/high keys. The original
ROM supplies wave DAC registers, envelope goals and source samples; hardware
nibble arithmetic is checked independently. `audio-wave-validation.json`
records the bass measurements and hashes. The shared GCC/MSVC C fixture also
checks25/50/75/100% wave output and the corrected wave half-cycle boundary.

`tests/test_audio_channels.py` compares the archived original allocator against
12,000 ROM channel-ownership cases, explicitly marked as a reference unused by
the PC mixer. Its6,000 volume cases still exercise the production per-note
arithmetic. It also executes the original SoundMode channel/master setup.
ARM execution is test-only. `audio-channels-validation.json` records that scope.
`tests/audio_concurrency.inc` exercises actual PC note setup and rendering for
all five oscillator types: independent tracks, duplicate positioned effects,
music-only plus effects-only stem summation, music state/phase preservation,
same-track music note replacement, effect-note polyphony, pool saturation,
stop isolation and release-tail ownership. Catalogue checks reject overlapping
voices on any music track. Footsteps are also compared against music-only
oscillator state across three seconds of real level music.

Original PCM envelope logic at080C32EE..080C3354 and extension dispatch at
080C51F8,080C52D8,080C52E4 were checked directly in the supplied ROM.
`tests/test_audio_echo.py` compares18,307 PCM envelope steps/lifetime cases and
512 extension-command cases against those instructions, using ARM only as a
test oracle. The [MP2K mixer](https://github.com/pret/pokeemerald/blob/master/src/m4a_1.s)
and CgbSound reference above also document the format. This does not implement
the separate global GBA reverb mixer.

The sample header and command layouts were checked against the supplied driver;
the public [MP2K structure definitions](https://github.com/pret/pokeemerald/blob/master/include/gba/m4a_internal.h)
and [command definitions](https://github.com/pret/pokeemerald/blob/master/sound/MPlayDef.s)
were additional format references. This implementation is new host code, not a
byte-identical recovery of the original hardware mixer. No third-party runtime
library, emulator, downloaded soundtrack or extracted audio package is required.

`SsaNativeGame.audio_ops` is an optional presentation sink. Existing weapon,
enemy, pickup, mover, particle and player callbacks now dispatch play/stop events
to it. Device success and song preemption do not change gameplay return values.
An unbound sink retains the prior headless behavior for original subsystem tests.
The remaining original menu dispatcher remains future work; recovered pages
and unsupported destinations are described in [menu.md](menu.md).

## Recovered music selection and PC transitions

`ssa_audio_music_select` reconstructs the music-request portion of08008EB0.
Settings at`[0300572C]+2C` enable requests only when the byte equals1. This is
the music setting, not player count. Command21 requests stop even after this
setting is disabled. The selector preserves the original level-dependent choices:

| Command | Requested song |
| --- | --- |
| 1,3 | 84 for levels0–5,12,13;85 otherwise |
| 2 | Campaign table0844A9DC;73 on level0 |
| 7,8,10,19 | 70,6F,81,83 respectively |
| 9 | 78 for levels0–5,12,13;7F otherwise |
| 11 | 71 on level0;6E on level6;82 otherwise |
| 20 | 78 on level5;7F otherwise |
| 21 | FFFF: stop music |

Song numbers in this table are hexadecimal. The music request at0800257C
confirms command9 on the original level-complete path;0800625E issues command10
for game over. `analysis/inspect_music_modes.py` records read-only ROM call-site
evidence. Other commands' UI/SFX/pause behavior is outside this selector.
Diagnostic maps14/15 safely request no command2 music, rather than indexing past
the14-entry campaign table.

The native composition has a separate music-mode latch, independent of gameplay
sound-return serials. The first death notice requests10; the real exit requests9.
Repeated frozen-screen ticks do not restart the cue. Late sink binding restores
the current terminal cue. A newly initialized composition has mode2 as its
default; the Windows backend starts map command3 on open/restart and command2
only after map confirmation/fade. Boss music
events now reach the same optional callback, though the full boss/campaign path
is still unfinished.

The PC shell offers manual restart for each death, so it uses the game-over cue
at the death notice. This does not reproduce the original continue screens or
their timing. Commands9/10 also clear old SFX on the PC, including in effects-only
mode; they do not alter health, entity ownership or controller state. Complete
original pause/resume and the remaining menu/SFX command dispatcher are still
unfinished.

## Music queue, fades and intro return

The music backend now reconstructs the queue/fade policy at08008C04,08008D30
and08008E74. New requests replace the pending song and commit at a sound-update
frame. An explicitly requested fade holds them until its volume reaches zero.
Requests do not start a fade on their own. Initial playback on an empty player
starts immediately in the PC backend. The public `ssa_audio_fade` entry point
starts the recovered global fade; repeated calls leave an existing fade running.
The fade applies to music and effects, including the extra PC footstep player.

The original base volume is65500 (FFDC). Each decrement removes4093
(base>>4), so17 decrements reach zero:16 leave a residual12. The interval byte
is capped at15 and stored in both nibbles of the countdown. A pending song starts
on the following sound frame and restores the base volume. Gain follows the
driver's rounded volume control, without resetting the sequencer while fading.
Stop can cancel a matching pending request; restart clears the queue/fade and
restores gain. Muting advances both the fade and queued changes silently.
The remaining game-transition call sites for requesting fades are not all
connected yet; the device check explicitly exercises the backend fade path.

Original09120 returns modes1 and20 to mode2 when the music player finishes,
only when music is enabled. This does not describe the pre-level map screen:
original01ACBC explicitly requests command3, which selects the same84/85 songs
but does not automatically return. The map waits for fire and original fades;
gameplay initialization at020A0 requests command2. The Windows frontend now
follows that separation. It flushes queued map buffers and resets fade/voices
at the handoff, so the map cue cannot leak into gameplay. See [map-view.md](map-view.md).
Modes9/10 remain terminal
and do not restart the level song after their cue finishes. Diagnostic maps14/15
have no campaign music entry and cannot index beyond its table.

`tests/test_audio_policy.py` compares8,360 frame steps,166 requests,1,552 fade
starts and2,688 automatic-return cases with isolated original routines. It
includes complete fades at every interval, all interval-byte values, pause-bit
conditions and random states. This is12,766 ROM comparisons, with ARM execution
confined to the test oracle. Sampled-tone fixtures separately check actual gain,
silence at fade completion, pending replacements, buffer-size invariance,
stop/reset and mute. Four real ROM cues cover both intro families and both
post-boss choices through their return to campaign music.

Reverb reconnaissance found the init mode0092D300 at080C3E48, whose low byte
does not enable reverb, after sound-info zeroing. The only other direct mode-set
call is song start080C46AE, gated by a header flag; every supplied header has
reverb0. The port preserves the resulting dry output. It has not added a global
reverb effect. `analysis/inspect_audio_policy.py` records the direct call-site
scan and init/header settings. The [MP2K mode setter](https://github.com/pret/pokeemerald/blob/master/src/m4a.c)
provides additional format context.

## PC spatial playback

The sound-start boundary at08008D5C takes a sound ID, without source coordinates.
The new spatial model is a PC feature, not a matching recovery of that routine.
Enemy/CD controllers and activation callbacks supply their entity positions;
impact/explosion particles supply the particle's position. Pickups use the same
unpositioned local playback path as player sounds. Enemy sounds attach to a numeric lifetime identity and
follow the body's center. Each live enemy is updated after the simulation tick.
Retiring an actor stops its loops and freezes its remaining one-shots; slot
reuse obtains a new identity. Particle/impact one-shots copy the emission point.

`src/native_audio.inc` observes the existing mover records without altering
the ROM-verified mover algorithms. The centroid of each sector's boundary
endpoints supplies XY, and the current floor/ceiling midpoint supplies Z.
Flag8 identifies active movement. Commands ensure a single0x67 loop for that
mover;0x68 stops only its loop and plays the finish cue at that mover's position.
Post-tick reconciliation also retires loops when movement stops or a terminal
screen freezes the world. Repeated open/close/reverse commands cannot accumulate
loops. Other doors and enemies using the same sound retain their own instances.

Player line interactions have a second sound path:
`player_line -> player_sound_id -> SsaLevelPlayerOps.sound`. The native
`player_sound` callback must forward IDs67/68 to `mover_sound`. Treating these
as local player effects created a second tied67 sequence on source1 for every
opened door. Mover stop callbacks could stop only their own copy, leaving all
player-owned copies playing until the level-end clear. The previous paired-mover
test exercised the mover callback alone and missed this path.

The player-door regression now activates a real map line through that adapter,
runs three opening/closing cycles, renders the finite finish cue to completion
and requires exact zero PCM afterward, including repeated use of an open door.
It failed on the prior code. The full normal-input route additionally rejects
every67 instance without a valid mover source and every67 instance whose mover
has stopped: the old code accumulated14,866 frames of stray copies; the fixed
route has zero stray/stopped loops across394 active mover frames. This check
runs before the level-end sound clear, so terminal cleanup cannot hide the leak.

The original CD/CE controllers' canonical loop owners remain untouched for
gameplay/differential parity. With the source-capable sink, its single-owner
presentation callbacks are superseded by per-emitter checks of the original
phase and dying-state conditions, with PC sound distances extended fourfold.
Every qualifying CD plays0x3A and every qualifying CE plays0x4E, moving and
stopping independently. One-unit hysteresis is retained at the extended range:
CD (kamikaze) starts through4095 and continues through4096; CE starts through1599
and continues through1600. The recovered controllers' gameplay/navigation
distances remain unchanged. Local weapon stop events target the player source,
so they cannot stop an enemy's copy of the same sound. Legacy sinks retain the
old canonical CD/CE callback paths. Unbind/teardown retires owned loops. Other
continuous enemy sequences3D/51/5F also receive loop ownership if emitted;
retirement stops them instead of preserving them as finite one-shot tails.

`SsaAudioListener` copies Sam's eye position and yaw's right vector; it uses the
original player camera, independent of chase framing and vertical aim. Stereo
balance combines with each sequence track's own pan. At the listener's right,
the left channel retains25% of the right channel's level; front/back/vertical
sources remain balanced. Ordinary positioned sounds use gain
`256/(256+distance)`, with three-dimensional distance and no hard cutoff. The
old full-volume radius of256 units is removed: gain is1 at the source,1/2 at256
units and1/5 at1024. Enemy effects instead use `1024/(1024+distance)`:
half volume at1024 units and one fifth at4096, extending their audible reach
without increasing point-blank volume. The source bridge explicitly marks enemy
PLAY/LOOP commands; the mixer retains that range across MOVE and detached
one-shot tails after RETIRE. All CD..D8 types use it, including bosses,
activation, attacks, hurt and death. Doors and impact particles retain the
ordinary curve. Pickup cues use local playback like player sounds, with no distance gain
or positional pan; original sequence track pan is retained. Integer
square roots use bounded24.8 deltas for the fullint32 coordinate range. Moving
sources/listeners smooth channel gains with a10ms time constant, per sample,
independent of buffer boundaries. Music and local sounds bypass this model.
There is no HRTF, Doppler, wall occlusion or room reverberation.

The2026-10-20 enemy-range change passes660,832 MSVC audio checks, including
PCM comparisons at fourfold XYZ distances, loop stop/start boundaries,
independent emitters, retired one-shot tails and all12 enemy-type presentation
routes. All131 populated songs render without decoder errors or clipping.
The Windows Release build, eight focused checks, and muted audio device
startup/restart checks (music on/off) pass. No campaign run or physical listening
test was performed for this change.

The world-distance fixture drives the actual native mover67/68 presentation
callbacks. Rendered peaks decrease at0/32/64/128/256/512/1024/
2048/4096 units, including within the old plateau. It checks half/fifth output,
vertical distance and stereo direction. Pickup35 callbacks instead render
identical PCM to local playback across item/listener positions and listener yaw,
with both source-aware and legacy sinks. Existing unpositioned reference
fixtures retain the same output gains. The normal-input
completion still rejects both stray and stopped-mover door loops.

Independent emitters and concurrent effects intentionally supersede the
original shared-player preemption and08D5C per-frame SFX gate.

## Windows output and ownership

`platform/win32/audio_win32.c` sends48kHz stereo16-bit output to the default
Windows device using three800-frame buffers, a nominal50ms queue. A worker
waits on the device's manual-reset CALLBACK_EVENT and a separate stop event,
refilling completed buffers immediately and independently of UI activity.
Reset the completion event before scanning all headers so completions during
the scan cannot be lost. Preserve its handle through waveOutReset/waveOutClose;
stop and join the worker before teardown. This follows the documented
[WinMM event callback](https://learn.microsoft.com/en-us/windows/win32/multimedia/using-an-callback-to-process-driver-messages)
protocol. A critical section serializes
mixing, game events, mute and restart. Reset returns pending device buffers before
reuse; shutdown signals and joins the worker before unpreparing/freeing storage.
The ROM stays alive throughout. The [Windows buffer lifetime rules](https://learn.microsoft.com/en-us/windows/win32/multimedia/audio-data-blocks)
are followed. Audio does not change system volume.

Normal play enables audio automatically. Existing hidden rendering/startup tests
stay silent unless `--audio-test` explicitly enables the device path.

## Validation and limits

Run `.\decomp.ps1 test-audio`, `.\decomp.ps1 test-audio-playability`, and
`powershell -ExecutionPolicy Bypass -File scripts/test-native-audio.ps1`.
The Windows wall-clock regression is
`powershell -ExecutionPolicy Bypass -File scripts/test-audio-timing.ps1`.
It plays muted music on the actual device, with no window or input messages,
comparing three seconds of playback to elapsed QPC time. Cases cover the idle
worker, frequent main-thread refill assistance and idle music plus16 effects.
The old4ms timer-polling worker measured0.83353 speed idle versus1.00009 with
frequent assistance; idle with effects measured0.97849. Buffer-event wakes
measured1.00007/1.00015/1.00003 for the same cases. No music tempo/sample-rate
change was needed: delayed buffer delivery inserted gaps. The previous160ms
worker test only required some progress, so it did not detect this slowdown.
`scripts/test-audio-playability.ps1` compares Windows audio-enabled completion
against the sanitizer run.

The catalogue test renders35,640,000 stereo frames at24kHz: every populated song
produces nonzero audio, with three seconds per effect and45 seconds per music
entry. Level-one music is additionally run through its first sequence loop.
Independent fixtures check signed samples, pitch/resampling, panning, tie release,
block-size invariance, mute, independent source selection, priority-gate bypass,
loop/stop handling and bounded malformed-data rejection. GCC runs with ASan,
UBSan and leak detection; MSVC executes the same C checks.
The current suite passes651,003 assertions, including independent PSG envelope
timing/zero-rate fixtures, fractional64Hz timing at44.1kHz, and repeated footstep starts/stops compared against an
uninterrupted music player. Actual PC-input checks cover all four movement keys,
both views, jumping, idle and disabled input:23 alternating footstep events,
156 airborne frames and872 blocked/idle frames.
Constant-PCM fixtures additionally verify left/right/front/back/vertical sound
levels, inverse distance, full coordinate bounds, rotation, smooth transitions,
moving sounds without note restarts, centered-play reset, music isolation and
spatial buffer-size invariance. Composition tests exercise real impact-particle
creation, controller/activation callbacks, local firing and H/pitch/yaw input.
It also checks a real combat-damage death, once-only cues across hundreds of
ticks, game-composition teardown/restart, late binding, music-stop isolation,
terminal loop cleanup, mute and effects-only transitions.
New sampled/PSG fixtures check audible tails and exact expiry, per-note copies
of echo settings, nonzero PSG release, buffer-size invariance, stop/reset and mute.
`tests/test_music_selection.py`, invoked by`test-audio`, compares1,400 original
08EB0 request cases across14 campaign levels,25 commands and4 setting-byte
values. ARM execution is confined to that Unicorn test oracle. Two diagnostic
map guards and6 invalid-argument guards are checked separately; results and
source hashes are in`music-selection-validation.json`.

The normal-input completion with an attached audio sink and a48kHz mix on every
tick still finishes in4,653 frames with28,000 score,7 pickups,19 spawned enemies,
23 health and13 pistol/22 shotgun shots. All3,722,400 mixed frames are produced
without decoder errors. This includes254 footstep events and2,434 admitted notes, with
the level song from the first gameplay tick, then exactly one final-tick command9
transition to song78. No samples clip in this route.
The route contains198 spatial starts,4,788 listener snapshots and20,775 source
position updates. GCC and MSVC agree on these counts and completion results;
the sanitizer run produces7,442,834 nonzero stereo samples.
The Windows device test verifies buffer submission and completion, both footstep
routes with/without music, hardware sample-position advancement, restart, the M
handler, spatial play/move after restart, level-clear music before restart and
map playback while simulation is frozen and level music at restored gain after
each confirmation, game-over/level music callbacks,
queued music waiting for a real global fade, and continued buffer delivery during a
deliberate160ms rendering stall. Device tests
keep output muted; no physical listening comparison has been performed.

One repeat device-check invocation failed its aggregate assertions before the
test retained individual case output. Isolated launches and five consecutive
full Windows audio checks then passed. The script now captures the launcher exit
code before JSON decoding and saves each device case under `build/native-audio/`.
The initial failure's cause remains unconfirmed.
Later startup testing reproduced a separate failure when a running game held
the launcher's shared stderr log open. The launcher now reserves a separate
session-log directory atomically; audio/startup tests use private logs, and two
simultaneous default launches pass. `last-launch.log` is a best-effort copy on
exit, rather than a file every running game must share.

This remains a native audio renderer with limits: PSG envelope timing,
modulation and oscillator phase have not been validated over complete songs
against the hardware. Hardware sweep, global GBA reverb and exact low-rate DAC
behavior are not reproduced; the supplied ROM's normal mode has zero reverb.
Linear PCM interpolation and centered host oscillators are retained. Long
later-campaign patterns beyond the tested excerpts still need validation.
The tested per-note volume arithmetic follows the ROM. Independent effect
instances, music track monophony, the2x sample-bus boost and1.5x gameplay-effects
gain/peak protection are requested PC changes. In addition,
the full waveform is not bit-identical. The complete campaign remains unfinished.

Current evidence: `music-selection-validation.json`, `audio-policy-validation.json`, `audio-echo-validation.json`, `audio-channels-validation.json`, `audio-wave-validation.json`, `audio-validation.json`, `audio-playability-validation.json`,
`windows-native-audio-validation.json`, `windows-audio-playability-validation.json`
and the current Windows build/game reports.
The ROM and the matching decomp export are unchanged. The decomp.wtf catalogue
remains74/526 matched functions,2,152/87,648 bytes (2.46% of the incomplete
catalogue); this audio milestone adds native port code, not claimed matching C.

Boss gameplay now keeps local weapon, mover and enemy loops active during music
commands19/20, as well as normal level music2. The native sixth-map completion
mixes10,632,800stereo frames and verifies battle/post-boss requests without decoder
errors. See enemy-boss.md and campaign-validation.json. Waveform fidelity limits
above still apply.

## Player sound priority under saturation

Seven new stress cases in tests/audio_priority.inc cover both full effect pools,
128-event enemy floods, protected local pickup/weapon/hurt instances and notes,
released player tails, new local sounds displacing world sounds, world-only
rejection, recovery when slots free, and peak protection. Music state/voices
compare unchanged. After a loud world crowd stops, the output matches the
music/local-only reference immediately, without a local recovery fade.

The allocation policy remains bounded at32 effect instances and64 oscillators.
Overflow is handled by priority rather than unbounded allocation. effect_drops
and voice_drops record lower-priority rejections without treating them as decode
errors. This does not change the original note data, mono music tracks, local
centering, world stereo/distance, per-note volume or requested gain boosts.

GCC ASan/UBSan/leak and MSVC pass653,659 mixer assertions with131 audible catalogue
songs,35,640,000 mixed catalogue frames and zero clipping/decoder errors. The
existing ROM-envelope/channel/volume/policy/wave oracle checks pass. Both real
Windows device startup/restart cases pass with music enabled/disabled and muted
output. The Windows first-level audio route passes with4,977 ticks, no decoder
errors or clipping. Weapon-loop/rocket regressions still pass126,730 assertions.
See current audio-validation.json, windows-native-audio-validation.json,
windows-audio-playability-validation.json and weapon-fixes validation reports.

The completed eighth campaign map now also binds the real mixer for its entire
14,324-frame normal-input route in the second original resource family. It mixes
11,459,200 stereo frames at48kHz, with player/enemy/world effects and level/end
music, producing nonzero audio and zero decoder errors. Both recessed switches
and the real VM exit execute normally. This complements the sixth map's boss
audio coverage; it is automated mixer evidence, not a physical listening test.
See campaign-validation.json and windows-native-campaign-validation.json.

## U.M.T. pickup lifetime

Pickup item0x27 grants weapon8 and requests sound0x1D (HUD name0x93, U.M.T.).
Its three ROM tracks tie PSG notes and repeat indefinitely with GOTO. With the
PC mixer's independent effect instances, later sounds do not replace those
tracks. A baseline isolated replay still had three sustained voices and105
repeats after19.5seconds, explaining the persistent buzzing.

Non-loop playback of sound0x1D now ends each track at its first GOTO, releasing
its tied notes through the existing envelope. The original first-pass notes,
waits and volume remain intact. Jump addresses are still validated. Explicit
SSA_AUDIO_SOURCE_LOOP requests retain their repeats and require a scoped STOP;
other songs, music tracks and source lifetimes are unchanged.

test-umt-audio covers actual pickup dispatch, legacy and source-aware playback,
24/48kHz, isolated silence after release, concurrent music/weapon/door audio,
three overlapping pickups and an explicitly requested1D loop. GCC with
ASan/UBSan/leak checks and MSVC agree on2,927 assertions over9 cases with8 actual
pickups and zero decoder errors. Windows launcher startup/restart and the real
audio device check pass. No physical listening or campaign playthrough was
performed. See umt-audio-validation.json and windows-umt-audio-validation.json.

The full GCC and MSVC mixer regressions also pass654,862 assertions across all131
audible catalogue entries and35,640,000 stereo frames, with zero clipping or
decoder errors. The music-transition fixture now waits for the recovered death
notice/fall phase to enter input state4 before expecting the terminal music;
the old immediate-on-damage expectation failed after HUD notice restoration.
Runtime death timing was not changed. Original-ROM audio oracle checks pass.
Windows device startup/restart passes with music enabled and disabled, output
muted. An initial report write hit a Windows sharing lock; rerunning the standard
check completed successfully. See audio-validation.json and
windows-native-audio-validation.json.

M-key mute removal (2026-10-19): M no longer changes mute in menus, NETRICSA,
chapter screens or pause/completion. During gameplay it remains automap-only;
password/name text input remains intact. Volume sliders and the CLI mute option
keep their behavior. The existing startup audio diagnostic/JSON/script now
checks audio_m_key_preserves_mute rather than expecting a mute toggle.
Static125libraries/frontend rebuilt; automap Windows1053 checks/four paths/two
renderers/two chapters pass with mute preserved. Build/automap-tests/m-key-route.json
contains the focused result. Full audio startup/campaign were not rerun.
Executable SHA256: 41c695c3977b3f6b7b56f396816f06732b1507bad0db7e4daa5b66260a0d52c3
