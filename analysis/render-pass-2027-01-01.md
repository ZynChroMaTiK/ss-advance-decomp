# HUD and multiplayer rendering performance

Windows Release builds, 1 January 2027. The baseline includes the live multiplayer
pause overlay, GBA menu prompts and co-op weapon indicators. Local evidence is in
`build/render-pass-2027-01-01`. The original ROM and profile files are unchanged.

## Measurements

Median elapsed milliseconds per operation over seven alternating before/after
runs of the same local MSVC benchmark. The HUD test uses five nonempty original
HUD groups from level one after 90 ticks. A recording callback consumes the
rectangles that would be submitted to the device. Both versions emitted the
same rectangle checksum. The software tests include the full 1920×1080 tint
and the scaled UI layer. The scoreboard update case uses a stable 16-player
roster, with no changes to ping or other data between draws.

| Operation | Before (ms) | After (ms) |
| --- | ---: | ---: |
| Original HUD preparation and rectangle emission | 3.467 | 0.906 |
| GBA background and sprite composition | 0.415 | 0.355 |
| Pause tick and glyph preparation | 0.408 | 0.237 |
| Unchanged scoreboard preparation | 0.1984 | 0.0005 |
| Software pause overlay | 3.909 | 3.346 |
| Software scoreboard overlay | 20.540 | 6.619 |

Raw timings are in `bench.json`. These measurements cover individual CPU tasks.
The hidden-window Vulkan scoreboard timings varied between runs. They do not
establish a GPU throughput gain. The Vulkan tests confirm that pause and
scoreboard composition kept the scene on the device.

## Changes

- Validate all 128 sprite slots once, keep their original order, and account
  for full scanline cost including wraparound, offscreen boxes and affine
  doubling. Hidden slots can still supply matrix words.
- Emit RGB555 objects once with bit 15 reserved for transparency. Hardware
  submissions, software HUD cache fills and allocation fallback share one
  run iterator. Original intermission black and Classic outlines retain their
  distinct transparency rules.
- Cache one scoreboard per frontend. Compare the roster, stats, ping, winner,
  mode, local player, font, palette and ROM glyph tables. A cache miss
  redraws the board immediately. The cache owns its data.
- Share overlay scaling boundaries between CPU and Vulkan. Separate pause
  dimming from the software dossier tint and use a 256-level luminance table.

## Verification

Both builds passed the display, HUD cache, frame ownership, PC renderer,
presentation, NETRICSA, intermission, Windows intermission, deathmatch and
co-op frontend checks. Deathmatch covered 300 synchronized ticks with live
pause. The additional Vulkan-enabled co-op visual check exercised 44 observers
across six teams. Windows AddressSanitizer passed for display, HUD cache,
overlay bins and NETRICSA after the WSL service failed to start the Linux run.

The saved compositor and new compositor agreed on 1,398 randomized frames
and 650 rejected inputs. The ROM tests checked 311 images and four flip
settings against the two-background reference. Both builds matched the three
fixed PC renderer captures, all 30 solo captures and every co-op pause capture.
In the loopback captures, port numbers and ping values varied. Two Classic
arena views in the fallback build also varied on repeat runs of the same
binary. A fixed-input replay comparing the saved and new sources matched all
48 GBA and software frames across four arenas, both HUDs and three sample ticks.

Simulation timing, network formats, saves and assets were left alone. The
checks used local peers and hidden windows. No physical LAN, gameplay FPS,
full campaign playthrough or whole-engine sanitizer result is claimed.
