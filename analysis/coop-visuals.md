# Co-op observer presentation

Subtask 7 is complete on the private session and [checked UDP owner](coop-checked.md).
The subsequent [live audio milestone](coop-checked-audio.md) connects session
audio to this owner. See the [roadmap](modding-roadmap.md) for current progress.

## Which events the observer sees

The owned session enables the classic HUD, player colors within the map palette
and a local weapon view on world creation. It uses the same path when preparing
a retry or a new map. A declined transition leaves the displayed world intact.
A published replacement starts with fresh display state. Completion retains
the final world. Callers reacquire the borrowed game after owner calls.

| Event | Presentation |
| --- | --- |
| Weapon impact or projectile burst | The original particle creator selects the animation and timing. World coordinates and sector visibility determine where each observer sees it. |
| Local weapon fire | Particle IDs 8 through 12 are screen effects. They follow weapon bob and disappear in chase view or on death. Remote fire cannot put a muzzle flash on this observer's screen. |
| Successful requested respawn | The original effect appears at the accepted spawn, after the tick. A blocked request produces no burst. |
| Pickup or boss notice | The observer sees local pickup messages and shared boss messages on the classic HUD. |
| Local damage or special weapon | The existing palette effect and HUD use the observed player's cues. The map still has a single palette. |

Drawing builds the weapon sprite table from a copy of the observer's controller.
Maps without weapon pickups can defer the controller until the first action.
The idle display copy rises at eight pixels per tick. Drawing never advances
the weapon or spends ammo. An empty weapon table is skipped, including when
the observer is dead. The HUD time comes from committed ticks.

## Effect lifetime and limits

The session stages [effect cues](coop-effect-sounds.md) during the native step,
even with no PCM mixer. The original creator still probes for a free gameplay
slot. A full gameplay pool suppresses creation. Successful effects are copied
into a separate display pool, so they never consume future gameplay slots,
collide, enter world lists or change the shared [digest](coop-digest.md).
This preserves the established co-op gameplay rules. It does not reproduce
the original single-player competition for actor slots across later ticks.

At most 100 particles are staged per step and 100 can be live at once. Excess
visuals are counted and discarded in creation order once the pool fills.
The separate audio cue capacity still applies. Committed ticks advance the ROM
animation sequences. Waiting for input, drawing, pausing and rejected steps
leave them frozen. The original renderer keeps its 32-projection limit with
priority for live bodies. Software and Vulkan draw the same sources through
the PC depth and screen passes. No effect definitions or mod format changes
are required.

## Reproducing the checks

Build the Windows Release target `ssa_coop_checked_check` and generate the
existing fixtures with `scripts/test-coop-player-sounds.py`. With the local
ROM and Vulkan available, run the following from the project root.

```powershell
python scripts/test-coop-visuals.py
python scripts/test-coop-visuals.py --audit-only
```

The [visual report](coop-visuals-validation.json) records the source, executable
and input hashes. The audit also checks the [music evidence](coop-gameplay-music.md)
and previous gates. Refresh those reports first after rebuilding their inputs.

* Six loopback teams use 2, 4 and 16 players with Friendly fire off and on.
  The 44 observers run 15,400 verified steps with controlled placement, input,
  god mode and a test clock. They check impacts, rocket explosions, local
  muzzle flashes, chase suppression, special flashes and expiration.
* A separate direct session injects all 16 native particle types, reaches the
  100-particle limit, counts 102 drops across two submissions and preserves
  93 sound cues from the first capture. It checks pause, stale input, unchanged
  gameplay digest and retirement.
* Across both fixtures, 870 draws compare snapshots with the detached layer
  hidden and visible. Each renderer shows 37 changed pairs. The checks also
  compare the weapon controller and gameplay pool before and after drawing.
  An effect outside the view can leave a pair unchanged.
* The [checked lifecycle test](coop-checked-validation.json) separately checks
  detached ID 5 particles after network respawn. Retry, advancement and death
  rendering also run in the existing lifecycle tests.

These controlled Windows checks establish visible contributions. Pixel parity
with the ROM, physical LAN play and uninterrupted campaigns were outside the tests.
