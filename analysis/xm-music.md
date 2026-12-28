# XM music (2026-10-25)

Settings cycles Original, XM, SoundFont, MIDI, skipping unavailable SoundFont and
MIDI backends. Saved numeric values remain Original=0, SoundFont=1, MIDI=2;
XM=3 is newly admitted by settings v23. The 16-byte CRC record is unchanged.
Enabled mods can now replace original tracks through the root `soundtrack`
mapping, independently of the selected fallback style. Since 2026-11-06, XM style
uses the optional local `music/xm` bank for songs110..135 when a mod does not
replace the song. This includes the two multiplayer songs; mod replacement
admission remains limited to the existing24 campaign slots. Without a valid
local bank, XM style uses Original playback. No automatic ROM-to-XM conversion
is performed. See [local installation](../music/xm/README.md) and
[the current music contracts](modding-implementation.md).

The local bank has26 fixed filenames and a138-byte `SSAXMD02` index containing
one repeat byte and a little-endian unsigned16.16 gain (0..4) per song. The old
34-byte `SSAXMD01` repeat-only index remains readable at unity gain.
Startup validates and decodes all modules before
publishing any borrowed mixer pointers under the audio mutex. Limits are8 MiB
per module and64 MiB total. Invalid or missing banks leave existing playback
intact. The Windows audio owner releases decoders after detachment and worker
shutdown. Style changes select the audible source without restarting the song.
When a local default is available, its decoder and the ROM sequencer advance
together by elapsed playback time (their authored tempos remain unchanged), and
both freeze during pause. ROM voices remain current for Original/SoundFont/MIDI
selection; hidden playback is never added to the mix. Mod overrides keep their
existing decoder, and custom authored music stays independent. Level resets
retain the local bank. Custom authored music
and enabled mod replacements keep priority. Original, SoundFont and MIDI do
not use this local default bank. The files are local assets excluded from Git
and the release allowlist.

The mode-balanced local revision changes only sample amplitudes and per-track
bank gains. It preserves accepted normalized waveforms, sample tuning, envelopes,
patterns, timing and the octave revert. Offline measurement uses the current
Original mixer to accumulate isolated instrument energy over each full arrangement;
XM isolated renders use the pinned linear-interpolation decoder. Instrument RMS
proportions follow Original, with overall track RMS targeting the geometric mean
of Original and the installed SC-55 SoundFont, through the existing stereo limiter.
This is game-mode balancing, not a claim about the author's original mix.

Custom campaigns always use their authored XM tracks, independently of the
original-song style preference. A map without initial music stays silent until
an authored music event selects a track. Music volume,
mute, pause/resume, fades and the independent effects bus apply. Level changes
and retries start the corresponding track; returning to the menu releases it
and restores the selected original-song backend. Music setting changes do not
restart an active custom track. Decoder creation and disposal are outside the
audio worker; attachment is protected by its existing mutex.

## Authoring

Create an `ssa.music` definition with `module` pointing to an embedded `.xm`,
`playbackProfile: "ft2-v1"`, `gain` between 0 and 4 (default 1), `loop` set to
`repeat` or `finish`, and empty `cues`. In each map definition, use:

```json
"music": {"level": "mymod:music/main"}
```

Save the source `.gro` normally. The compiler and existing content-addressed cache
include music bytes and linked dependencies. Music edits therefore invalidate
cached content and content-bound progress, just like geometry edits. The initial
level slot and bounded map `musicEvents` bindings are implemented. Module-level
`cues` and arbitrary script events remain unsupported. Individual XM files are
limited to 8 MiB. The existing FT2
authoring validator still checks patterns, effects, envelopes and mono samples.

## Native packaging and validation

Campaign previews with music use version3 (standalone) or4 (linked). Older v1/v2
archives and identities are unchanged. Without event bindings, `music.bin` contains
`SSAXM001`, little-endian map count, a zero reserved word, then one 16-byte record
per map: absolute offset, size, gain in unsigned16.16, and repeat flag (0/1).
Absent tracks have all-zero records. Nonempty payloads must follow contiguously
with no trailing data. At least one track must exist. All map and track consumers
validate before admission, including decoding every XM with the native loader.

Runtime v2 exposes this as `content/music.bin`; v1 wraps the same validated
consumer. `xm-music-v1` is required exactly when music is present, including
linked profiles. The file is hashed with all other logical content. No paths are
extracted or opened by the decoder; it receives bounded memory only.

Playback uses pinned MIT-licensed libxmp-lite 4.7.4, commit
`5d4f6aa2c7dcdf8e9cd8129fe579d45b36a302da`, statically linked from
`third_party/libxmp`. Upstream: https://github.com/libxmp/libxmp.
Only its lite source closure is vendored, with no archive depackers; the adapter
admits XM 1.04 only. Original/SoundFont/MIDI sequencing and gameplay/network
protocol are unchanged. The release allowlist includes the dependency license.

## Checks

The 2026-11-06 balance/continuity follow-up is recorded in
`xm-balance-validation.json`: all26 calibrated tracks are within0.06dB of their
mode loudness target, with no clipped output samples. Isolated instrument RMS
proportions differ by at most0.023dB before the common limiter. A decoder-control
comparison verifies exact continuation across Original/SoundFont/XM switches;
ROM transport snapshots and start counters remain unchanged. Real Windows worker
timing passes idle, assisted and simultaneous-SFX cases. The older local index
and malformed gain/module cases, mod/custom priority and existing original music
frontend regressions also pass. The previous installed bank is backed up.

`ssa_xm_style_win32_check.exe orig/SSA.gba music/xm <invalid-bank-directory>...`
uses the muted Windows worker to check all26 local tracks, style changes, pause,
mod/custom priority, invalid-bank rollback, disabled reload, reset and SFX.
The accepted bank and rebuilt game passed these checks and the existing original
music/frontend regressions; see `xm-style-validation.json`. Installed modules
match the accepted reconstruction hashes; settings, saves, ROM and installed
packs were unchanged. This does not claim a full gameplay playthrough.

`python scripts/test-xm-music.py` exercises native PCM output, pause/resume,
volume/mute, simultaneous effects, settings persistence, ordinary/linked
campaigns, source-cache reuse and malformed music/capability rejection. The
mod-browser test additionally uses a real muted Windows audio worker to check
custom start, map advance, death/retry and menu return. See
`xm-music-validation.json` and `mod-browser-validation.json` for results.
