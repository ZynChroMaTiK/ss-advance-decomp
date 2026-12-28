# Serious Sam Advance v0.8.0 Beta 2

Beta 2 brings deathmatch and co-op, configurable keyboard/mouse and controller
bindings, optional Classic gameplay and 22 achievements to the native Windows
port. It also includes the rendering, audio, weapon and menu fixes made since
Beta 1.

## Refreshed download - 28 December 2026

This Beta 2 package has been rebuilt with the latest achievement text, including
the censored Harambe title. The version remains `0.8.0-beta.2`; the new SHA-256
checksum identifies the refreshed ZIP. Download it again to get this build.

## Download and play

**You need your own European Serious Sam Advance ROM. It is not included.**

1. Extract `ss-advance-v0.8.0-beta.2-windows-x64.zip` into a writable folder.
2. Put your ROM at `orig/SSA.gba`.
3. Run `play-native.cmd`.

No compiler, Vulkan SDK or emulator is needed. The Windows x64 package includes
the SDL2 controller runtime. The supported ROM has SHA-1
`4ff48d8c18b70a5184758f1917343ae85a70858e`.

**Updating:** back up your existing game folder first. Keep `save.dat`,
`settings.dat`, `scores.dat`, `controls.dat`, `multiplayer.dat`,
`achievements.dat`, `save.dat.mods` and `save.dat.serious` if present, along with
your installed mods and optional music. Older settings are migrated when loaded;
keep a backup if you want to return to Beta 1. **Clear Data also clears achievements.**

## New since Beta 1

### Deathmatch and co-op

- Choose **Multiplayer → Host → Deathmatch / Co-op**. Map lists, player limits
  and host-controlled settings are available for both modes.
- Co-op supports all twelve original Egypt and Rome levels, plus enabled custom
  campaigns. The host chooses the map, difficulty, minimum/maximum players
  (1–16), gameplay options and friendly fire. Hosting alone is supported.
- Lobby countdowns, player setup, scoreboards with ping, pause menus, respawn,
  weapon-wheel selection and single/dual Colt switching share behavior across modes.
- Each player keeps their own renderer, visual enhancements, HUD and control
  preferences. GBA, Software and Vulkan all work in multiplayer.
- Music and sound effects run locally; co-op's slowed/choppy audio has been fixed.

Everyone must use **the same Beta 2 build** and a matching supported ROM. For
custom campaigns, install and enable matching content on every computer; the
game does not transfer files. Guests choose **Multiplayer → Join** and enter the
host's IPv4 address and UDP port. The co-op host explicitly starts the ready lobby.

### Controls and menus

- **Options → Controls** adds keyboard, mouse and Xbox/PlayStation controller
  bindings, sensitivity, dead zone, inversion and button-label settings.
- Controls are local to each player. Controller support uses SDL2; PS Vita
  remains a future target and is not included in this Windows release.
- Menus have more consistent spacing, colors and alignment. Percentage inputs
  use bars, toggles use checkboxes, and right-click cycles choices backward.
- Campaign, map, mod and achievement lists scroll. Scrollbars disappear when
  unnecessary, and locked original campaign levels stay hidden.

### Classic gameplay and combat

- **Extras → Gameplay: Original / Classic** is separate from **Weapons:
  Original / Enhanced** and **HUD: Original / Classic**.
- Classic adds Tourist, Easy, Normal, Hard and Serious difficulties, with Mental
  unlocked by completing the campaign on Serious. Difficulty affects more than
  enemy health, including damage, behavior and player regeneration.
- Explosions and werebull attacks apply horizontal knockback according to size.
  Shotguns push small enemies gently and do not push large enemies. Kamikaze
  chain reactions and boss behavior have been adjusted.
- Classic permits Prion boss infection. Ordinary blood sprays are twice as wide
  and high; chainsaw sprays keep their original size.
- Weapon intervals, shared projectile muzzle placement, sprite-based projectile
  collision bounds and the player cannonball timeout have been corrected.
- Keep corpses retains enemy remains. Multiplayer player corpses disappear on respawn.

### Achievements

- **22 achievements**, including **eight hidden discoveries**, with individual
  pixel-art icons and progress in Extras. Hidden names and artwork stay concealed
  until unlocked.
- Notifications appear one at a time in menus and gameplay. **Extras →
  Achievement popups** can hide them without stopping progress tracking.
- Eligible kill achievements count your own co-op kills. Campaign, multiplayer,
  weapon and secret challenges each retain their own requirements.

### Rendering, mods and audio

- Shared singleplayer/multiplayer rendering improvements, Vulkan postprocessing
  changes and HUD caching reduce unnecessary work. Simulation stays at 60 Hz;
  presentation is independent. No particular frame rate is guaranteed.
- Fade transitions no longer impose a separate rendering limit. Pausing ends an
  active transition, and leaving gameplay restores the menus correctly.
- Mod loading shows its current phase and detailed image/graphics/compilation
  progress. Unchanged source content reuses cached preparation.
- Floor and ceiling stains have more varied placement and rounded contours.
- MIDI and SoundFont percussion mapping has been corrected. XM playback is
  supported when suitable local tracks are installed; no soundtrack or SoundFont
  bank is bundled.
- The final level-completion message can be dismissed without waiting for its
  song to end. Classic HUD and NETRICSA details have been refined.

## Mods

The package contains the runtime mod compiler and schemas. **Source mods require
Python 3.10 or newer** on PATH, or an executable selected by `SSA_PYTHON`. Python
is not required for the original campaign without source mods. Put supported
archives or editable projects under `mods`, then manage them in **Options → Mods**.
No example campaign, Heritage Graphics pack or standalone mod editor is bundled.

## Default controls

Rebind these in **Options → Controls**. Host rules still determine whether jump,
third-person and enhanced weapons are enabled.

| Control | Action |
| --- | --- |
| WASD / mouse | Move / look |
| Left mouse / E | Fire / use |
| 1–0 / mouse wheel / Q | Select / cycle / previous weapon |
| R | Reload enhanced Colts; request co-op respawn |
| Space / H | Jump / toggle third-person, when enabled |
| Tab / N | NETRICSA; hold for multiplayer scoreboard |
| M | Automap, when enabled |
| Esc / P | Pause menu |
| F11 | Fullscreen / windowed |

## Beta limitations

This remains a beta with original-game differences and further playtesting needed.
Multiplayer requires matching builds/content, does not support late joining or
host migration, and a player leaving ends the session. A multiplayer pause menu
does not pause everyone else's game. Physical LAN/router and physical controller
coverage is limited; automated loopback and virtual-controller checks do not
replace testing on real devices.

Saves retain progress and preferences, not a mid-level position. High resolutions,
reflections and optional effects can still be demanding. The release does not
claim a new manual full-campaign playthrough or a universal 120 FPS result.

[Website](https://zynchromatik.github.io/ss-advance-decomp/)
· [Report a bug](https://github.com/ZynChroMaTiK/ss-advance-decomp/issues)
· [Source](https://github.com/ZynChroMaTiK/ss-advance-decomp)
