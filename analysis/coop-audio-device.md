# Private co-op Windows audio output

The 2026-12-07 milestone adds a private PCM output adapter for the existing co-op
session. The [Windows launcher](coop-frontend.md) now uses this adapter through
the [checked owner](coop-checked-audio.md).

## Ownership and scheduling

`ssa_coop_audio_device` owns three immutable output buffers. Its caller owns the
session, attaches its PCM mixer and enables the desired sound consumers before
opening output. Close output before closing or replacing the session. Opening
does not decode or play audio, and failed opening does not take sink ownership.

The caller serializes session mutations and output calls on one owner thread.
The adapter is the exclusive `music_render` reader while attached. Each pump
requires the exact current generation and tick and runs no simulation step.
The Windows wrapper enforces its creator thread; no device callback or worker
enters the session. The [checked owner](coop-checked-audio.md) now services
the adapter during verified play and flushes it at network lifecycle boundaries.

Output is stereo signed-16 PCM at 8,000, 44,100 or 48,000 Hz, using three 10 ms
blocks. Gain 0..100 scales only this output; zero mutes it without changing
system volume or stopping PCM transport. Buffers remain unchanged until the
sink reports completion, successfully resets, or successfully closes.

Pause, native/session error, fatal state, completion and PCM detachment flush
queued audio and stop decoding. Retry, advancement, generation changes, mixer
replacement and resumption flush obsolete output before refilling. Same-rate
PCM reattachment is supported. A rate change requires close/reopen. Cancelled
operations that preserve the session epoch leave existing output intact.

Every flush can discard up to 30 ms of already decoded PCM. Transport is not
rewound; hardware latency is not measured. A gain change also flushes queued
audio. Frame counters describe decoded transport, not the hardware playhead.
An unexpected nonzero PCM cursor change detects another reader, including across
pause or generation changes. Replacing the mixer at cursor zero remains legal.

## Windows backend and failures

`ssa_coop_audio_win32` uses `waveOut` with `CALLBACK_NULL`, polls returned headers
on the owner thread, and prepares headers lazily. It never changes global volume.
Shutdown resets output, unprepares headers, then closes the device. If a driver
operation fails, the handle and PCM storage remain owned so shutdown can be
retried, including after only some headers were unprepared.

Sink/readiness/render failures latch the output adapter's error and attempt to
flush. They do not reject already committed gameplay, detach session PCM, or
disable sound consumers. Failed submissions can consume decoded transport;
there is no rewind. Recovery is close/reopen. Failed close retains the complete
object and outstanding driver buffers until a successful retry.

No package, source schema, protocol, input, save or UI changes are introduced.
Original SFX replacements and ROM fallback use the existing owned preview bank;
authored sounds, ambient emitters and XM continue through the existing mixer.
The later [gameplay music](coop-gameplay-music.md) extension admits root
soundtrack mappings. Checked network playback remains under subtask 8.

## Validation and limits

The [native gate](coop-audio-device-validation.json) exercises 264 observer cases
across 2/4/16 players, all three rates, ROM/complete-110/sparse-55 sound banks and
BSP/convex/wide fixtures. It checks 25,344 paired simulation steps, 14,060,256 PCM
frames, 792 guards, cancellation, retry, advancement, completion, detachment,
gain changes and isolated competing-reader failure. All seven sound consumers
produce cues in the matrix; Original, Software and Vulkan rendering preserve
the tested gameplay state. PCM is compared with a separately stepped session,
not an independent original single-player oracle.

Nine real Windows output runs use gain zero, while confirming nonzero decoded
peaks, queue recycling, pause, reattachment, generation changes and rejection of
wrong-thread calls. These are muted output tests, not listening tests. Actual
WinMM adapter code also passes substituted-driver failures for open, prepare,
write, reset, partial unprepare and close; these do not simulate real hardware
failure conditions.

The [portable sanitizer gate](coop-audio-queue-validation.json) runs the actual
queue with detached session/sink doubles: 33 cases, 6,000 pump cycles, 2,356,354
compared frames and 24,192 reentry probes, each rejecting gain, close and pump
mutations. Strict GCC compilation,
AddressSanitizer, UndefinedBehaviorSanitizer and leak checks pass. The doubles
test ownership and error handling, not gameplay execution.

All 59 Windows executable targets built. The 14 replacement-bank audio suites
and the combat, boss, lifecycle and audio gates whose evidence includes CMake
were rerun successfully. The final chained source/executable/input and sanitizer
evidence audit passes; the 55 backend files still match both distributions.

Native fixtures use controlled movement, health, enemy placement and exit/fatal
floors. No uninterrupted campaign was played. Gameplay music policy, original
soundtrack admission, native visual effects, frontend scheduling, synchronized
network admission/simulation, launch and end-to-end validation remain. The audio
roadmap substep therefore stays unchecked.

Reproduce with `python tests/test_coop_audio_queue.py` under Linux/WSL, the two
Windows targets `ssa_coop_audio_device_check` and
`ssa_coop_audio_win32_faults_check`, then
`python scripts/test-coop-audio-device.py`. Existing audio fixture packages and
replacement banks must already be generated by their gates. Run
`python scripts/test-coop-audio-device.py --audit-only` last to verify current
source/executable/input hashes and the preceding regression evidence chain.
