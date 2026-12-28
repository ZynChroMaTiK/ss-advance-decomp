# Retryable Windows audio shutdown

The ordinary Windows adapter previously ignored reset, unprepare and device
close errors, cleared its ownership fields, and released the event and backing
storage anyway. A driver could still own those buffers or signal that event.
The launcher then had no handle with which to retry cleanup. The optional MIDI
backend likewise freed its object even when Windows refused to close it.

`ssa_win32_audio_close` now returns success or failure. Only the opening thread
may close or quiesce it. Close marks the adapter as closing under the mixer lock,
stops and joins the worker, and prevents further refills. Each successful reset,
header release, device close and kernel-handle release updates its own ownership
state. A failure retains the remaining resources for a later attempt; a partial
unprepare never releases the same header twice. Original playback/startup errors
and cleanup errors are separate. Successful close clears the borrowed mixer state
and permits a new open on the same object. Repeated close and null close succeed.

This follows the Windows contracts for
[waveOutReset](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-waveoutreset),
[waveOutUnprepareHeader](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-waveoutunprepareheader)
and [waveOutClose](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-waveoutclose):
queued buffers must be returned, their preparation released, and the device
successfully closed before its owned resources can be discarded.

MIDI reset/close failures also retain the backend and mixer. Allocations happen
before opening the MIDI device. A MIDI initialization error returns its owned,
disabled backend to the audio owner for eventual cleanup, rather than losing a
failed-close handle. Mixer callbacks are detached while their contexts still
exist. Music selection already excludes backends reporting an error.

The launcher distinguishes active playback from an owned device awaiting cleanup.
Gameplay callbacks and optional bank/music updates become inert during closing;
silent optional calls preserve their success convention. Menus, story screens,
completion music waits, map changes, mod loading and co-op admission therefore
continue silently. The ordinary frontend loop retries cleanup at 250 ms intervals;
the separate co-op owner loop retains its existing audio scheduling. Final shutdown
makes at most ten attempts before returning an error while retaining the static
application storage and ROM until process exit. Audio cleanup precedes freeing
mods, worlds and the ROM. Existing test callers now check close before releasing
their audio storage.

These are bounded retry counts, not a driver-hang timeout: driver calls and the
worker join remain synchronous. No device reconnect or automatic audio reopen
is introduced.

## Validation

`ssa_audio_cleanup_check` includes the actual adapters and mixer. Driver entry
points and selected Windows failure boundaries are substituted; events, locks
and worker threads are real. It passes 44 cases and 9,934 checks, covering:

- Reset, each partial unprepare, waveOut close and MIDI reset/close failures.
- Every partial prepare/write during startup, event allocation and worker creation.
- Worker signal/join and thread/event handle-release failures.
- Repeated failure, retained PCM/XM/mixer/event ownership, exact partial-release
  state, successful retry, reopen, original-error retention and wrong-thread close.
- Inert playback, settings and bank operations after close begins.

`ssa_audio_cleanup_frontend_check` also embeds the real launcher. Its 45 cases
and 10,192 checks include the adapter suite and a live write failure, callback
detachment, throttled retry, silent menu/story transitions, completion music
readiness, ten unsuccessful exit attempts, resource retention and eventual
successful cleanup. Both executables also pass with `SSA_VULKAN=OFF`.

Muted real-device checks cover Original and XM idle/assisted timing and continuous
effects. Original/SoundFont/XM transitions, exact decoder continuation, custom
music priority, the ordinary native mixer, concurrent status snapshots and the
existing co-op driver fault suite pass. These are not listening tests or actual
hardware-failure injection. No new full-engine sanitizer claim is made.
The native mixer suite records 716,288 checks with zero decoder errors; all six
real-device timing cases remain within their existing playback-speed tolerance.
All 32 focused CTests pass, including both new cleanup cases.

Run `python scripts/verify-audio-cleanup.py` after main Release, isolated co-op
acceptance and the fresh `build/audio-cleanup-2026-12-20/no-vulkan` Release builds.
The latter needs the game, menu presentation test and both cleanup test targets.
Preserve both before executables in that evidence directory. The script runs
the audio checks and `verify-gpu-effects.py --menu --evidence-dir` there, including
both earlier rendering gates. Historical reports and baseline executables are
not overwritten. The resulting report is `analysis/audio-cleanup-validation.json`.

The final gate passed, including both earlier rendering gates, exact legacy/GPU
image comparisons, synchronization validation, component sanitizer suites and
six fresh 2/4/16-player campaign teams in each prerequisite gate (12 teams total).
Main Release, isolated co-op acceptance and the fresh Vulkan-disabled targets
built successfully. Post-run verification matched the cleanup report's 737
source/binary/input entries, all four prerequisite reports, 2,513 manifest
references across the report chain and 99 unique recorded logs. The separate
failed route diagnostics below are included in that evidence, not counted as
passing acceptance.

## Separate open acceptance issue

The broader legacy audio-playability bot does not complete its route within
10,000 ticks. Its quiet counterpart reaches exactly the same state: score 24,000,
five pickups, health 68, no live enemies and no completion. The audio run records
zero mixer/callback errors and no clipped samples. Neither bot uses the Windows
device adapters changed here. All 386 portable engine source/header hashes match
the preceding menu-presentation baseline. This does not prove the cause of the
route failure; it establishes that it is independent of these adapter changes.

Both failures and logs remain visible in the cleanup report's diagnostics and
known issues. The old completion assertions and historical pass report are
unchanged. Repairing that route fixture and refreshing the older transitive audit
remain open. The fresh co-op acceptance is a separate gate.

GBA/Original and Software rasterization, Vulkan presentation, fixed 60 Hz gameplay,
detached interpolation, weapon/muzzle/cannon fuse fixes, static `App`, ROM, packs,
saves, palette, exclusions and wire formats are preserved. This change makes no
new performance claim and does not publish or redistribute a build.
