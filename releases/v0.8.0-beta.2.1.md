# Serious Sam Advance v0.8.0 Beta 2.1

Beta 2.1 improves multiplayer pause rendering, restores the Original HUD in
co-op, and adds two secret achievements. It also fixes double shotgun aim and
how buried Hermit Crabuloids react to rockets.

## Download and play

**You need your own European Serious Sam Advance ROM.** The download contains
the native Windows x64 port and does not include a ROM.

1. Download and extract `ss-advance-v0.8.0-beta.2.1-windows-x64.zip` into a writable folder.
2. Put your European ROM in the `orig` folder and name it `SSA.gba`.
3. Run `play-native.cmd`.

The supported ROM has SHA-1 `4ff48d8c18b70a5184758f1917343ae85a70858e`.
The ZIP includes the SDL2 controller runtime. The original campaign needs no
compiler, emulator or separate music files.

**Updating from Beta 2?** Back up your current folder first. Keep these files
if present, along with your ROM, installed mods and optional music.

- `save.dat`, `save.dat.difficulty`, `save.dat.serious` and `save.dat.mods`
- `settings.dat`, `controls.dat` and `multiplayer.dat`
- `scores.dat` and `achievements.dat`

## Changes since Beta 2

### Multiplayer

- Co-op now shows each living teammate's equipped weapon above them, as in
  deathmatch. Your own icon stays hidden in third-person view.
- The Original HUD displays your own weapon, ammo and stats in co-op.
- Connection prompts, team votes, respawn messages and session errors use the
  original GBA fonts and menu artwork.
- Opening the local pause menu keeps the live scene rendering in both modes.
  Vulkan keeps the frame on the GPU. **You remain vulnerable while paused.**
- HUD sprites take a single drawing pass. The scoreboard reuses its text
  until the displayed data or artwork changes. Software rendering also spends
  less time applying the scoreboard tint.

### Combat and achievements

- In Original weapons mode, the double shotgun fires straight down the
  crosshair across GBA, Software and Vulkan. Enhanced weapons retain their
  pellet spread.
- In Classic gameplay, rocket splash forces surviving buried Hermit
  Crabuloids to surface. Lethal hits now start their death animation.
- Two new secret achievements bring the total to **24**, including **10
  hidden awards**. Check progress in **Options → Extras → Achievements**.

## Playing together

All players should use **Beta 2.1**, the same ROM version and matching enabled
mods. Each player supplies their own files. Host or join from **Multiplayer**
using the host's IPv4 address and UDP port. The default port is 25600.

Hold **Tab** or **N** for the scoreboard. Use **Esc** or **P** to open the local
pause menu. In co-op, press **R** to request a respawn. Press **Enter** to
accept a team decision or **N** to decline. Joining in progress and host
migration are unavailable. A player leaving ends the session.

## Mods and support

Put supported `.gro` archives or editable mod folders in `mods` and enable
them in **Options → Mods**. Source mods need Python 3.10 or newer on PATH or
an interpreter selected with `SSA_PYTHON`. The runtime compiler and schemas
are included. No mod packs or external sound banks are bundled.

This is an unofficial beta. Performance varies by scene, resolution, renderer
and hardware. When reporting a problem, include the map, renderer, HUD style,
game mode and any enabled mods.

[Player guide](https://zynchromatik.github.io/ss-advance-decomp/docs/README.html)
· [Report a bug](https://github.com/ZynChroMaTiK/ss-advance-decomp/issues)
· [Source for Beta 2.1](https://github.com/ZynChroMaTiK/ss-advance-decomp/tree/v0.8.0-beta.2.1)
