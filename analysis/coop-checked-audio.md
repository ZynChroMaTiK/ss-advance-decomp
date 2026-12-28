# Live co-op audio

The [checked owner](coop-checked.md) now drives the existing [PCM output
adapter](coop-audio-device.md) in both the PC frame loop and manual polling.
This completes subtask 8. The [Windows launcher](coop-frontend.md) uses this
path for hosting and joining. The private API is in
[coop_checked.h](../include/ssa/coop_checked.h).

## Attaching a device

On the same thread that runs the session, read the current generation and tick
from `ssa_coop_checked_info`. During admission or a verified input boundary, call
`ssa_coop_checked_audio_open(owner, generation, tick, rate, gain, NULL)` for
Windows waveOut. A trusted `SsaCoopAudioSink` can instead receive signed 16-bit
stereo PCM. The accepted rates are 8,000, 44,100 and 48,000 Hz. Gain is local
and ranges from 0 to 100. Zero mutes the output after mixing. Opening starts
no playback. A rejected open leaves responsibility for an explicit sink with
the caller.

The owner attaches [gameplay music](coop-gameplay-music.md) and enables authored
events and emitters, footsteps, player sounds, enemy sounds, movers, damage and
effects. Music uses the admitted map's XM policy, original cues, replacement
bank and ROM fallback. The session fixes the listener to the observing slot.
Peers can use different rates and gain, or play silently. No audio state enters
a gameplay digest, agreement packet or campaign save.

After opening the device, the launcher calls `ssa_coop_checked_audio_levels`
with the local music and sound settings. These mixer levels carry over to
prepared retries and map changes. The device gain applies to the final mix.

## Timing and ownership

Only the checked owner reads this mixer's PCM. Call `ssa_coop_checked_frame`
or `ssa_coop_checked_poll` regularly, even while waiting for input. Reacquire
the game after each owner call. Audio servicing runs on the owner thread,
under its callback reentry guard. No waveOut callback enters the engine.

| Session boundary | Device behavior |
| --- | --- |
| Admission and initial verification | Silence until the first verified input boundary. |
| Verified input wait | Recycle returned blocks and continue music and active sounds, without stepping gameplay. |
| Ordinary tick awaiting checksum agreement | Allow already queued samples to drain. Decode no new audio until the tick matches. A long wait can leave an audible gap. |
| Successful individual respawn | Flush the previous generation immediately. Resume at the current mixer cursor after agreement, including the accepted respawn cue. |
| Team wipe or map exit | Flush and freeze, including the interval before the checksum result. Declines and cancellation keep the frozen cursor. |
| Accepted retry or advance | Publish the prepared map and fresh mixer together. Resume only after the published state matches on every peer. |
| Completion, divergence or transport failure | Stay silent while continuing any required network servicing. |

The queue holds three 10 ms blocks. A flush discards up to 30 ms of decoded
audio without rewinding it. Hardware buffering is outside this bound. Use
`ssa_coop_checked_audio_gain` for local volume. A gain change discards old
queued samples. `ssa_coop_checked_audio_info` reports current music and cue
state alongside the device's last pumped generation, tick, peak, queue counters
and errors. During a freeze, the device token can still refer to the last
playing boundary.

Output errors remain local. To change rates or replace a failed device, detach
with `ssa_coop_checked_audio_close` during admission or verified input, then
open again. Reattachment starts from the current music selection. It cannot
recover discarded PCM or missed one-shots. A normal owner close releases
the device before freeing the mixer and world. If close fails, retain the
owner, ROM and driver buffers and retry close on the same thread.

## Verification

Build the Windows Release target `ssa_coop_checked_check`. Generate the device
and music fixtures with the existing audio-device and gameplay-music scripts.
After refreshing their prerequisite reports, run the following from the project
root. The checked transport and queue sanitizer tests run under Linux.

```powershell
python scripts/test-coop-checked-audio.py
python scripts/test-coop-checked-audio.py --audit-only
```

The [live audio report](coop-checked-audio-validation.json) checks four
two-player loopback mixes against a separate session using the same native mixer.
The host has a test sink and the guest is silent. The tests compare 385,920
stereo frames, including gain changes, returned buffers during input waits,
held buffers during verification, ROM and XM music, and replacement effects.
Injected write and close failures exercise continued agreement and retained
ownership. A second close releases the retained device. These comparisons
share the native decoder implementation.

Six real-clock teams run in 44 Windows processes with 2, 4 and 16 players and
both Friendly fire settings. Every observer opens waveOut at zero gain and
checks nonzero pre-gain samples. Tests cover four queue resets per observer,
a declined vote, retry, advancement, completion and close. The audit compares
the wipe and completion digests against the same packages without audio.
The [transport sanitizer](coop-checked-transport-validation.json) additionally
uses the real queue and checked transport with synthetic session and sink data
to check freeze and cleanup after a wipe, divergence and local failure.

These scenarios use controlled positions, hazards, inventory and larger-team
death timers. They provide no listening assessment, physical LAN measurement,
launcher acceptance or uninterrupted campaign result.
