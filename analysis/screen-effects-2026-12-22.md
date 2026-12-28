# Screen-effect rendering and pause

Level-entry reveals explicitly disabled detached interpolation, high-rate presentation,
device composition and direct swapchain presentation. The saved launcher regression
records 61 presentations over a one-second reveal, with no additional presentations
between simulation ticks. Escape also left the reveal running instead of opening pause.
Both failures are retained under `build/screen-effects-2026-12-22`.

Active PC gameplay now uses its ordinary presentation deadlines during level-entry,
death and incoming arena fades. The simulation, effect counters and ordinary fade
durations keep their existing 60 Hz clock. GBA/Original keeps its original rendering
cadence. Software keeps CPU rasterization and window composition.

Eligible Vulkan level/death fades execute at the end of the existing composition
shader, after world effects, postprocessing and HUD. An integer gain, denominator and
bias reproduce the CPU channel operations exactly: reveal uses floor(channel*gain/60),
and death uses channel-floor(channel*darken/16), with the final frame fully black.
The shadow-only dispatch returns before this final operation. No additional compute
pass, scene readback or full-image upload is required. Device fields are optional and
zero-initialized; unsupported paths retain the previous CPU composition.

Direct device presentation now rejoins the common bookkeeping instead of returning
early. This preserves the first-black timestamp, terminal death-black acknowledgement
and existing NETRICSA acknowledgements. A materialized device image is already faded;
repeated presentation or GDI fallback must not multiply it again. Black window bars
remain black. Existing Vulkan synchronization and presenter ownership are unchanged.

Esc/P ends an incoming gameplay reveal before capturing the pause backdrop. Resume
does not restart the reveal, and this operation does not tick the current world.
During the outgoing campaign-map fade, pause skips the remaining visual handoff into
the normal loaded level and opens pause there. During death fade, it completes the
normal life/retry decision, then pauses the restored level; with no lives remaining
it returns to the main menu. It does not revive the dead world. Incoming arena fades
are cleared when opening the local menu; network simulation retains its usual rules.
These controls do not turn story, briefing, tally or lobby screens into gameplay pauses.

The new `ssa_screen_effects_win32_check` embeds the actual launcher, sends native key
messages and runs its real frame loop. It covers reveal start/mid/end, Esc and P,
resume, outgoing map, death retry and game over, all three renderers and both VSync
settings. Image cases compare all 61 reveal values and 61 death values, including
repeated presentation and explicit readback. Clock cases count extra presentations
between fixed ticks, retain the one-second reveal and check frozen death-world ticks.
Test-only death setup supplies the normal accepted entry and explicit life counts.

Rebuild the main Release project, isolated co-op acceptance project and the fresh
`build/screen-effects-2026-12-22/no-vulkan` project (game, menu and screen-effect test).
Then run:

```text
python scripts/verify-gpu-effects.py --menu --evidence-dir build/screen-effects-2026-12-22
python scripts/verify-screen-effects.py
```

The second runner verifies the first runner's source/binary/report hashes, creates a
new timestamped checks directory, runs exact pixels/input/clock and ordinary retry/audio
regressions, and performs alternating before/after native-resolution fade measurements.
The historical before executables, failure diagnostics, packs, ROM and existing reports
are preserved. The co-op audit refresh earlier on this date remains dated evidence for
its sealed source snapshot; its current-source check deliberately does not certify these
subsequent rendering changes. Fresh rendering/co-op gates cover the new executable.

Validation completed on December 23. The canonical result is
`analysis/screen-effects-validation.json`; its original is
`build/screen-effects-2026-12-22/checks-20261223-000222/validation.json`.
All 23 new verification runs and the full rendering gate passed. That gate includes
36 focused CTests, both prior rendering gates, component sanitizers, synchronization
validation, exact captures and two sets of six fresh 2/4/16-player campaign teams.
Each team completed in 3,182 ticks. These are loopback sessions, not physical LAN tests.

Paired level-entry fade measurements, two alternating runs per build, VSync off:

| Render resolution | Before FPS | After FPS |
| --- | ---: | ---: |
| 1920 x 1080 | 40.1 | 238.6 |
| 2560 x 1440 | 26.7 | 220.4 |
| 3840 x 2160 | 14.3 | 127.7 |

These measurements use the embedded real launcher loop, the initial campaign scene,
hidden windows and unchanged input. The client is one pixel wider than the render
buffer in both builds to avoid the old smoke-only unfaded-pixel assertion during a
fade. GPU work is drained at the new timing boundaries; the old CPU path was already
synchronous. Timings count presentation intervals, not physical scanout. The updated
runs performed no scene RGB readback, materialization or presentation image upload.
The original small-window check still rejects the saved build at 61 presentations
and zero repeated-tick presentations. The current reveal check records 239 presents,
178 on repeated simulation ticks, and 60 world ticks over 1.003 seconds. Death records
245 presentations, including 184 repeated fade steps, with its world counter frozen.

The input matrix passes 1,366 checks across all renderers and both VSync settings;
the Vulkan-disabled matrix passes 908. Pixel cases pass 32,114,160 checks, with another
15,116,985 in the Vulkan-disabled build. Both legacy renderers' ordinary before/after
captures also match exactly. The ordinary retry fixture passes 24 deaths, 12 retries,
12 main-menu returns and 24 black presentations. Audio fault suites retain their
44/9,934 and 45/10,192 results. Audio output is muted; no listening claim is made.

The expanded multi-window clock fixture initially consumed WM_QUIT left by its prior
window. Its teardown now drains only that quit message between independent cases.
The failed diagnostic remains in the first timestamped checks directory; it is not
counted as a pass. Earlier test-development failures are also retained. No production
change followed the successful full rendering gate.

The verifier confirms 1,721 pre-existing files unchanged, including every historical
analysis file in its baseline. Production changes are limited to five frontend/GPU
files; gameplay, audio ownership, ROM, packs, saves, weapon/muzzle/fuse behavior,
wire formats and static App storage remain intact. `final-artifacts.json` inventories
the final reports, tested executables, test sources, captures and retained diagnostics.

Outside transitions, the paired default-path means are 229.6/229.5, 227.6/227.2 and
134.4/136.0 FPS before/after at 1080p/1440p/4K. The heavier all-effects plus AA/AF/AO
means are 108.3/108.1, 72.0/73.9 and 38.3/37.8. This change removes the additional fade
bottleneck; heavy scenes still miss 120 FPS. VSync and rendering cost can still limit
FPS. These are automated window/input and component checks, not physical-display,
physical-LAN, listening or full-engine sanitizer claims.
