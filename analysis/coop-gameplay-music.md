# Co-op gameplay music and soundtrack replacements

The private campaign session supports native level music, boss activation,
post-boss music and the native return to the level track. This is subtask 6.
The checked network owner can admit the same packages and agree on lifecycle
changes. [Subtask 8](coop-checked-audio.md) connects its output to a live device.

## Authoring

Use the existing root `soundtrack` mapping and registered `ssa.music` assets.
For example, a campaign can replace the music that plays when a boss wakes up
and keep the original level music.

```json
{
  "soundtrack": {
    "music/131": "example:music/boss"
  }
}
```

The [co-op compiler](coop-admission.md) accepts either audio bank or both.
The existing `SSAXMR01` definition covers IDs 110 through 133. Each replacement
uses the `ft2-v1` XM profile, no embedded cue list, gain from 0 through 4,
and a repeat or finish policy. The module limit is 8 MiB and the total bank
limit is 64 MiB. Choose **finish** for a post-boss replacement to let the mixer
return to the level track. A repeating replacement keeps playing.

Admission validates all entries, even those unreachable from the selected map.
It copies the encoded bank before publishing the preview. Local and central ZIP
directories must agree. The [package identity table](coop-admission.md#private-compiled-representation)
includes both banks and keeps older identities stable.

## Playback policy

Use `ssa_coop_session_gameplay_music_start` for gameplay playback. The existing
`ssa_coop_session_music_start` keeps its authored-only behavior, including
silence if no initial track was assigned. Both use the same serialized render,
stop, cancellation and effects interfaces. Only one can own the mixer at a time.

1. A map's initial XM takes priority over native music. If it finishes, the
   music bus stays under authored control.
2. With no initial XM, gameplay playback uses the original selector for the
   zero-based campaign map index until an authored music event fires.
3. The highest newly fired bound event index wins. A track restarts on a
   later cue for that track. An explicit stop keeps the bus silent through
   boss changes and reattachment until another authored cue or a fresh map.
4. When a boss cue and an authored event coincide, the authored event wins.
   Original cues still follow their native controller timing on maps without
   authored music.

| Source | Native command | Original song |
| --- | --- | --- |
| Map indices 0 through 9 | 2 | 115–119, then 122–126 |
| Indices 10 through 13 | 2 | 134, 134, 135, 135 from ROM |
| Indices 14 and 15 | 2 | No original level song |
| Either original boss activates | 19 | 131 |
| Either boss dies | 20 | 120 on index 5, otherwise 127 |

Missing replacements use ROM playback. Preparation decodes only the original
songs reachable on the current map. The ordinary mixer handles the pending song
and return from command 20. The music info query distinguishes the requested
command from the playing song and reports whether a replacement is active.

## State and lifecycle

Boss callbacks copy commands into a per-step batch even while detached.
Only a committed living tick publishes a cue. Pause, fatal and completion
render silence without advancing the decoder. A late attachment restarts
the current cue. Once the local mixer returns to level music, reattachment
starts that level song. Output timing stays outside the gameplay digest.

Retry and advancement prepare a fresh mixer at the existing rate with the
same playback mode. Cancellation discards the provisional mixer. Success
starts the destination map's initial selection and clears prior event history.
All decoders are freed before releasing their preview. No protocol change,
asset transfer, new music format or general scripting is required.

## Verification

Generate the boss and lifecycle fixtures using the corresponding co-op scripts.
Build the Release targets `ssa_coop_boss_check` and `ssa_coop_checked_check`.
Run the native gate on Windows, replay its fixtures on Linux with GCC and
CMake, then audit both reports on Windows. The Linux script also accepts the
project's local Linux CMake installation.

```text
python scripts/test-coop-gameplay-music.py
python3 tests/test_coop_gameplay_music.py
python scripts/test-coop-gameplay-music.py --audit-only
```

The [native report](coop-gameplay-music-validation.json) covers both boss types,
2, 4 and 16 players, 8,000, 44,100 and 48,000 Hz, ROM playback, a boss-only
bank and all 24 replacements alongside an SFX bank. It also checks all 16 map
positions, both post-boss choices, authored initial music, a stop and an event
track. The 21 valid scenarios compare 3,506,176 stereo frames including
suspended silence, verify 404 unchanged gameplay digests and exercise 650
cancellations. Twelve malformed packages fail admission.

The reference uses separate decoders and the same native mixer, driven directly
from controller state. Placement, damage, health and synthetic XM fixtures are
controlled. Six additional teams in 44 Windows processes use the checked
loopback lifecycle fixture with controlled floors, positions, inventory and
death timers. Friendly fire off uses the sparse bank. Friendly fire on uses
the complete bank with SFX. All peers match at wipe and completion after
an explicit veto, retry and map change. These checks cover
digital output and package agreement. They do not establish listening quality,
physical LAN behavior or uninterrupted campaign acceptance.

The [Linux sanitizer replay](coop-gameplay-music-sanitizer-validation.json)
builds the native boss test with AddressSanitizer, UndefinedBehaviorSanitizer
and leak detection. It repeats the 33 package cases and compares each test
outcome and count with Windows. Each platform checks PCM against its own
reference mixer. The Linux replay covers the actual native music session,
package loader and boss controllers. Device drivers, network processes and
renderer output are outside this replay.

The out-of-tree test build supplies missing standard limits and arena
declarations. Existing indentation, qualifier, precedence and initializer
diagnostics remain warnings for this build. The changed co-op C sources and
boss test also pass a separate strict GCC syntax check.
