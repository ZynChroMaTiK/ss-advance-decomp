# MIDI / SoundFont percussion correction — 2026-12-24

The shared alternate-music mapping assigned the original snare to a crash cymbal,
and the original crash to a ride cymbal. The two entries in
`include/ssa/music_instrument.h` are corrected for both backends. The main Release
game executable has been rebuilt after the running game was closed.

| Original rhythm note | Source evidence | Previous GM key | Corrected GM key / installed SC-55 sample |
|---|---|---|---|
| 32 | Noise, resolved pitch parameter 60, ADSR 0/1/1/1; repeated backbeats and rolls | 49, crash | 38, Fat Snare |
| 38 | Noise, resolved pitch parameter 90, ADSR 0/3/0/0; longer phrase accents | 51, ride | 49, Crash Cymbal |

The source pitch parameters are GBA synthesis parameters, not GM percussion
identities. Selection continues to use `SsaAudioVoice.note`, the original rhythm
entry, rather than `SsaAudioVoice.key`, the resolved pitch. GM keys 38, 49 and 51
denote acoustic snare, crash cymbal 1 and ride cymbal 1 respectively
([GM percussion reference](https://www.midi.com.au/gm-1-soundset/)).

## Source comparison before changing the table

Read the existing local `orig/SSA.gba` bank at `0x3e8fdc`, voice 127's rhythm
pointer `0x083e94bc`, and all sixteen entries 24–39. Read the 26 existing music
sequences through one decoded traversal each: 43,098 note events, including
1,142 rhythm-32 events and 227 rhythm-38 events. No sequence or music file was
written. The audit calls only the existing `decode_song` reader; it does not run
the older module reconstruction or sample-generation paths.

The Title sequence has 136 rhythm-32 events, with repeated backbeats and short
rolls, versus six rhythm-38 phrase accents. Complete has 75 rhythm-32 events,
including a 48-tick-spaced run of backbeats, versus five rhythm-38 accents. The
short cue has eight short rhythm-32 hits followed by one long rhythm-38 accent.
These roles agree with the original noise pitches and envelopes. The ROM does
not supply semantic instrument names: this is a source-based interpretation,
not a recovered composer-authored General MIDI arrangement or a listening test.

Parsed the installed `soundfonts/SC-55.sf2` standard percussion preset, bank 128,
program 0, through preset/instrument key ranges and sample references. Key 38
selects **Fat Snare**, 49 **Crash Cymbal**, and 51 **Ride Cymbal1**. The SoundFont
file is unchanged. Machine-readable records, per-song counts and bounded timing
examples are in `build/music-percussion-2026-12-24/source-audit.json`.

All other mappings remain unchanged. Resolved PCM rhythm entries 28/29 and all
other original PCM instruments still bypass both alternate synthesizers. The
five sparse out-of-table rhythm events (four at 23, one at 22) remain on their
existing resolution/fallback policy; no new identity is inferred for them.
Melodic program choices, velocities, sequence timing, volume trims, MIDI 185 ms
delay, fades, channel ownership and release behavior are unchanged. Original/XM
music, SoundFont bytes, renderers, gameplay and network formats are unchanged.

## Verification

- The new percussion regression fails against the archived original mapping at
  the snare assertion, then passes with the corrected mapping.
- Main and fresh no-Vulkan Release game builds pass. Both percussion runs pass
  **75,388 checks**: all 14 PSG / 2 PCM rhythm entries, expected SoundFont sample
  streams, independence from resolved pitch, and actual production MIDI adapter
  messages captured through mocked WinMM calls. No physical MIDI device opens.
- MIDI overlap covers the two source snares sharing GM 38: releasing one track
  preserves the other snare and a concurrent crash; the final release and
  subsequent PCM note retire the correct voices. Reset/close are checked.
- Both existing audio-settings runs pass **46,190 checks**, exercising eight
  seconds of each of all 26 music sequences. Alternate and original sequencer
  state/timing agree; mute, volume, reset, split-buffer and retained-PCM/SFX
  checks pass. All 45 settings images agree across the two builds.
- The main existing audio suite passes **716,288 checks**, 131 audible catalog
  entries and 35,640,000 rendered frames, with no decoder errors or hard clips.
- The focused CTest passes in both builds. Linux GCC ASan/UBSan/leak checking
  passes **71,598 checks** for the portable mapping/SoundFont component. This is
  not a full-engine sanitizer or physical listening acceptance claim.

The first fixed-fixture run incorrectly required instant silence when replacing
a synth voice with PCM. TinySoundFont's existing quick release is 10 ms. The
fixture now compares the complete release stream against the reference library
and requires silence after it; production release behavior was not changed.
Preserve that failed source, executable and log, plus the expected old-mapping
failure. The initial game link failed because the running executable was locked;
the subsequent link succeeded after the user closed it. Existing unrelated
compiler warnings from unchanged gameplay sources remain in the fresh build log.

## Preservation

Production behavior changes only in the shared instrument header; CMake adds
the focused regression target and CTest, with one new test source. The two audio
adapter implementation files remain byte-identical. Before copies, commands,
logs, failed fixtures and both build results are retained under
`build/music-percussion-2026-12-24/`. Previous dated reports are not rewritten.

522 of the 524 protected inputs match the earlier baseline. `settings.dat` and
`multiplayer.dat` changed while the game was running; the values observed after
it closed were retained and snapshotted, never reverted. These validation
commands do not write those preference paths. ROM, installed SoundFont and
other protected assets are unchanged. The preservation manifest identifies
permitted live source/executable changes against all 6,468 previously sealed
files. The new `seal.py --check` verifies without rewriting evidence.
