# Remaining high-rate rendering restrictions

Audit of the build accepted by `analysis/screen-effects-validation.json`.
No production source, executable, gameplay, renderer, profile, save or wire changes
were made. The new diagnostic is `scripts/check-render-clock.ps1`; raw observations
and the audit inventory are in `build/render-restrictions-2026-12-23`.

## Highest-priority findings

| Priority | Restriction | Evidence and consequence |
| --- | --- | --- |
| 1 | Co-op rendering uses a coarse clock | `game.c:1336` supplies `GetTickCount64()` to `coop_service`; `game_coop.inc:196,227` schedules draws at `now+4` milliseconds. This machine's clock advances in 15–16 ms steps, limiting this gate to roughly 64 fresh draws/sec. `game_coop.inc:179–183` uses the same clock for interpolation, so blending is coarse too. |
| 2 | Every arena session disables the device path | `game.c:344–350,499` rejects `a->arena` for device composition/direct presentation, including ordinary play with no scoreboard or pause overlay. A Vulkan arena therefore retains CPU frame materialization/composition and full-window upload. This is a throughput bottleneck, not a fixed numeric FPS cap. |
| 3 | Co-op notices require full-frame transfer | `game.c:340–344` rejects direct presentation for silent-audio notices, death/respawn prompts, stalled peers, leave/error overlays and non-plain session states. The fallback calls `display_readback`, GDI composition and full-window `ssa_vulkan_present`. `game_coop.inc:138–172` also creates/deletes the text font per overlay draw. A persistent audio error can therefore keep ordinary live play on the slower presentation path. Intentional mute alone does not set the silent-error flag (`game_coop.inc:68`). |
| 4 | VSync off can still select FIFO | `vulkan_present.inc:51–57` starts with FIFO and only selects IMMEDIATE when VSync is off. It does not consider MAILBOX. If IMMEDIATE is absent, rendering can remain subject to FIFO acquisition/back-pressure despite the off setting. Conditional code-path finding; an IMMEDIATE-less physical device was not tested. |

The clock finding was measured directly, without altering the system timer period.
Three one-second busy-poll samples and three samples using a high-resolution Windows
waitable timer with a one-millisecond due time produced:

| Observation | Busy polling | High-resolution timer waits |
| --- | ---: | ---: |
| GetTickCount64 changes per second | 64 | 64 |
| Observed increments | 24 x 15 ms, 40 x 16 ms | 24 x 15 ms, 40 x 16 ms |
| Four-millisecond coarse-clock deadlines admitted | 65 | 65 |
| Sixteen-millisecond coarse-clock deadlines admitted | 41 | 41 |
| Four-millisecond QPC deadlines admitted | 249–250 | 217–218 |

The first admission is counted, so these are inclusive one-second counts rather
than exact steady-state FPS. This is a native clock/deadline diagnostic, not a new
end-to-end co-op FPS benchmark. It uses WaitForSingleObject on the high-resolution
timer; the game waits on its timer plus messages. It confirms that the timer does
not increase GetTickCount64 precision. Rendering time can reduce the admitted rate
further. WM_PAINT can re-present old pixels without increasing fresh scene draws.

The 16 ms case applies to the co-op renderer's Original/unfocused/admission/leave/
error branch. On this clock, that nominal approximately-60-Hz policy can itself
deliver only approximately 40 fresh draws/sec. `coop_checked_frame.inc:76–80`
does invoke a requested draw independently of whether the current call advanced
simulation: there is no requirement to couple draw frequency to committed ticks.

## Deliberate policies and separate costs

* **Nominal 240 FPS PC gameplay target.** `game.c:1585,1690` uses a 1/240 second
  draw deadline. Tick/input/window events can request additional presentations;
  this is not an absolute hard counter limit. It is sufficient for the original
  >120 target but restricts ordinary scheduling on faster-refresh displays.
* **Native UI and automap cadence.** `game.c:1573–1577` excludes menus, story,
  campaign map, NETRICSA, authored screens, pause/completion and automap from
  interpolated world rendering. UI clocks remain 60 Hz; input can trigger extra
  redraws. Automap uses the original CPU image. Do not accelerate gameplay,
  weapons, HUD animation or UI logic merely to increase presentation counts.
* **Original/GBA mode.** Its recovered CPU rasterization/cadence remains separate
  by design. Software remains CPU rasterization; active PC Software views can
  interpolate and render between ticks, including the repaired reveal.
* **Focus and modal-window behavior.** Capture loss disables ordinary high-rate
  solo rendering. Native move/size/menu modal loops can suspend the outer game
  loop while WM_PAINT only re-presents cached pixels. This is distinct from a
  limit during focused gameplay; physical interactive dragging was not tested.
* **Co-op poll delay.** The co-op outer loop always waits another 1 ms after
  service (`game.c:1338`). Once the clock is repaired, this should be made aware
  of the next presentation deadline so render time and an unconditional wait
  do not accumulate. Keep timely transport polling.
* **Vulkan effect capability fallback.** `pc_scene.c:556–560` admits device-only
  effects only with all required callbacks/capabilities. `vulkan_effects.inc:53–59`
  requires 20 bytes per pixel within the storage-buffer range, a 512 KiB metadata
  buffer and suitable dispatch limits; initialization requires Float64/Int64 and
  six storage descriptors. Enabled water/godrays can therefore restore the older
  CPU-consumer path on unsupported hardware/resolutions. This fallback is required
  for correctness, not an arbitrary frame limiter.
* **Shared GPU resources and water metadata.** `wait_pending` joins users before
  shared storage is reused. Water preparation still synchronously reads 512 KiB
  of plane bounds before CPU reflection preparation. Device rendering overlaps
  bounded CPU work, but does not maintain multiple independent frames in flight.
  Removing the fences without changing resource ownership would be incorrect.
* **Heavy pixel processing.** AA/AO/motion, shadows, water and godrays add work and
  synchronization, not a separate 30/60-Hz scheduler. The preceding paired gate
  measured ordinary default-path means of 229.5/227.2/136.0 FPS and heavy-effects
  means of 108.1/73.9/37.8 at 1080p/1440p/4K. These are existing measured results,
  not new performance measurements from this audit.
* **Synchronous one-off work.** Screenshots, captured UI backdrops, resize/reset,
  loading/profile operations and synchronous audio-device cleanup can stall the
  owning thread. These are potential hitches, not a persistent rendering cap.
  Audio failed-close ownership and the opening-thread requirement must remain.

No additional high-rate scheduler gate was found for damage/palette flashes,
pickup notices, weapon sprites, classic HUD or ordinary screen-space actors.
Their simulation/artwork may update at the original tick cadence while the world
continues rendering between ticks. Normal eligible Vulkan HUD/effect composition
remains on-device. The recently repaired level/death fades also remain eligible.

## Recommended implementation order

1. Use QPC for co-op **render deadlines and interpolation timestamps**, with a
   deadline-aware wait. Keep transport/session/audio timing and 60 Hz simulation
   contracts unchanged. Verify actual frontend fresh-frame counts and digests.
2. Admit plain running arenas to GPU composition/presentation. Retain explicit
   fallback for actual scoreboard, pause, results, fades and GDI overlays until
   those paths have equivalent device composition. Test real arena peers.
3. Compose/cache co-op warning panels without reading back the entire scene.
   Preserve notice text, placement, fonts, resizing and error/leave transitions.
4. Prefer MAILBOX when VSync is off and IMMEDIATE is unavailable, retaining FIFO
   as the last supported fallback. Test present-mode selection and actual WSI.
5. Treat a configurable rate target and deeper GPU pipelining as separate work.
   Preserve legacy modes and exact output; do not remove synchronization to chase
   an FPS counter.

This audit identifies remaining work; it does not claim those changes are already
implemented. Existing accepted rendering source/binary hashes were rechecked and
remain unchanged. No new physical-display/LAN or full-engine profiling claim.
