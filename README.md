# Serious Sam Advance for PC

This is a fan-made Windows port of the GBA game. It keeps the original levels,
weapons, enemies and music, with configurable keyboard, mouse and controller inputs. Beta 2 includes all
twelve campaign levels, deathmatch, co-op, Classic gameplay and achievements.

**[Download v0.8.0 Beta 2](https://github.com/ZynChroMaTiK/ss-advance-decomp/releases/tag/v0.8.0-beta.2)**
· [Website](https://zynchromatik.github.io/ss-advance-decomp/)
· [Explore the maps](https://zynchromatik.github.io/ss-advance-decomp/#levels/1/3d)

It’s now a beta, so you’ll find bugs and unfinished bits. The game runs
directly on Windows—there’s no emulator to set up.

## Download and play

**You’ll need your own ROM of the European version of Serious Sam Advance.**
A ROM is a file containing the original GBA game. Other regional versions
won’t work. The download doesn’t include a ROM.

1. Download the **Windows x64 ZIP** from the release page.
2. Extract it to a folder where you can save files, such as your Games folder.
3. Name your European ROM **`SSA.gba`** and put it in the **`orig`** folder.
4. Double-click **`play-native.cmd`**.

The download is ready to run once you add your ROM. Extra SoundFont music is
optional; you can stick with the original music. If you’re updating, keep
`save.dat`, `settings.dat`, `scores.dat`, `controls.dat`, `multiplayer.dat`,
`achievements.dat`, `save.dat.mods`, `save.dat.serious` and `save.dat.difficulty` if present, along with
your mods and optional music. Back up the old folder before updating; older
settings migrate when loaded.

If the game cannot load your ROM, check its region and filename. The supported
European ROM has SHA-1 `4ff48d8c18b70a5184758f1917343ae85a70858e`.
This fingerprint is only needed if you want to check the file you have.

## What you can play

- All twelve campaign levels, from Egypt to Caesar's Palace.
- Original enemies, weapons, pickups, music and sound effects.
- Mouse look, optional jumping and a third-person camera.
- Graphics that fit your window, or the original GBA-resolution view.
- NETRICSA briefings and an in-game guide, chapter screens and the ending.
- In-level automap with live walls, player/entity markers and zoom.
- Pause menus, end-of-level bonuses, saved level unlocks and original passwords.
- Finite lives, automatic level retries, and Game Over after the last life.
- The original Scores screen, name entry and saved high scores.
- English, German and French menus.
- Optional dual Colts and alternate double-shotgun behavior.

Beta 2 includes **1–16-player UDP deathmatch and co-op**. Deathmatch supports
the four original competitive maps and custom arenas; co-op supports the
original campaign and loaded custom campaigns.
There are still bugs and differences from the GBA game to work through.

## Co-op campaigns

Run `play-native.cmd` and choose **Multiplayer > Host > Co-op**. The host
opens **Map**, selects a campaign and starting level, sets **Min players** and
**Max players** (1 to 16), and chooses **Create lobby**. **Serious Sam Advance**
contains all twelve original campaign levels, with their original maps and
scripts. Enabled loaded custom campaigns appear alongside it. **Settings**
contains the host's difficulty and gameplay rules, including Friendly fire.

Guests use **Multiplayer > Join**, enter the host's IPv4 address and UDP port,
and choose **Connect**. The game detects the session type. Campaign and game
rules come from the host; guests receive a free start slot automatically.
The game matches the original ROM or enabled local custom campaign. Files are
not transferred over the network, so everyone needs the same build and matching
ROM; custom campaigns must also be installed and enabled on each computer.

Once the minimum team has matching content, the host chooses **Start game**. The
lobby does not start automatically, and there is no 30-second deadline for
choosing files in a connected lobby. Cancelling returns to Multiplayer.

Press **R** after an individual death to request a respawn with your current
weapons and ammo. Original campaign respawns find a safe spot near the death
location or a living teammate, avoiding a return to a sealed entrance room.
Custom campaigns keep their authored respawn positions. On a team wipe
or map exit, **Enter** accepts the team
decision and **N** declines. Every player must agree. **Esc** opens a leave
prompt during play. Leaving ends the session for everyone.

See [original campaign co-op](analysis/coop-original-2026-12-24.md) for current
implementation and validation details, and the
[co-op playthrough audit](analysis/coop-playthrough-2026-12-24.md) for respawn and
progression repairs and remaining full-campaign test coverage. Six teams
completed [automated three-map campaigns](analysis/coop-acceptance.md)
on Windows loopback with both Friendly fire settings. Testing on a physical
LAN remains unverified.

## Deathmatch

Everyone needs the same build and their own supported ROM. Open **Multiplayer**
from the main menu:

- **Player configuration:** type your username and choose one of sixteen colors,
  including black. Preferences are saved in `multiplayer.dat`.
- **Host > Deathmatch:** select one of the four original arenas, a player limit of 1–16,
  a kill limit of 1-100, and a UDP port. **Min players** and **Max players**
  include the host (1-16, defaults 2/4). Start game becomes available when the
  minimum is present; clicking it begins the 10-second countdown. Reaching
  Max players starts it automatically. A departure cancels the countdown;
  click Start again or refill the lobby to restart it. The lobby shows joined usernames and player colors. Joining
  after a match starts is not supported.
- **Join:** type the host's IPv4 address and UDP port, then select **Connect**.
  Escape cancels connecting. During a match, Esc/P opens Resume/Quit;
  confirming Quit returns to Multiplayer.

Keyboard arrows/Enter and mouse selection work throughout; typing replaces the
selected text field, with Left/Right, Home/End, Backspace and Delete for editing.
Host player and kill limits can also be typed. Enter or leaving the field clamps
them to1–16 players and1–100 kills; an empty value becomes1.
Clear Data also resets multiplayer preferences. Late joins are not supported.

The command-line path remains available and waits for the exact requested count:

```bat
play-native.cmd --host 2 --arena 0 --port 25600 --frag-limit 20 --name "Sam"
play-native.cmd --join 192.168.1.100 --port 25600 --name "Brian"
```

Replace the join address with the host's IPv4 address. `--host` accepts 1–16
players (`--host 1` starts solo arena practice). `--arena` selects a map, numbered
0–3. Play begins when
everyone has connected and loaded. For Internet play, forward **UDP 25600** to
the host PC and allow the game through its firewall; guests use the host's
public IPv4 address. Clients do not need forwarded ports.

**Host > Deathmatch > Settings** controls vertical aim, third-person view, jumping and
Enhanced weapons for everyone in the match. The defaults retain original
auto-aim and weapons, with jumping off and third-person available. Automap stays
disabled and is not offered. Matches fade to black before loading, then fade into
the arena once everyone is ready. Your selected Original or Classic HUD is used during multiplayer.
Campaign preferences and saves stay unchanged. Death automatically respawns you;
the first player to the frag limit wins. **Esc/P opens a local pause menu; the
match and music continue, and your player remains vulnerable.** A player
disconnect ends the match; joining an ongoing match and host migration are not
implemented.

Set your username in Player configuration or with `--name "Your name"` (up to24 printable ASCII characters).
CLI `--color 0..15` chooses the same colors as the menu.
Hold **Tab** or **N** for the live NETRICSA scoreboard: player color, username,
kills, deaths and ping. Release to close; gameplay continues while it is open.
At the kill limit, final standings open automatically with the winner's name.
Press **Enter** or **Esc** to return to Multiplayer.
Aim at another player to show their username in green above pickup messages.
Both texts can appear together, with either HUD style.
Living players also display their equipped weapon's original pickup sprite
above their character (the chainsaw uses its NETRICSA artwork).

Local tests cover separate Windows game processes and simulated packet loss.
Physical LAN and Internet/router tests still need manual validation.
When a session ends unexpectedly, the menu distinguishes a player departure,
connection timeout, stalled input and a game-state disagreement.
See [networking details and validation](analysis/multiplayer.md).

## Controls

Open **Options > Controls** to rebind keyboard/mouse inputs and Xbox or
PlayStation controllers. Each action supports two keyboard/mouse bindings and
one controller binding. Choose a row and press Enter or A/Cross to bind; Escape
cancels. Left/Right selects a keyboard binding slot. Delete clears a binding;
X/Square also clears controller bindings. Assigning an input moves it from its
previous action. Restore defaults is available for all controls or just the controller.

Controller settings include device selection, look sensitivity, dead zone,
inverted look, swapped sticks, and automatic or manual Xbox/PlayStation button
labels. Left stick moves and right stick looks by default. RT/R2 fires, LT/L2
uses, A/Cross jumps, X/Square reloads or respawns, LB/L1 and RB/R1 cycle weapons,
Y/Triangle recalls the last weapon, B/Circle changes view, and Menu/Options pauses.
View/Share opens NETRICSA or holds the multiplayer scoreboard; D-pad Up selects
Colts (including the single/dual toggle when available). In menus, D-pad/left
stick navigates, A/Cross confirms, and B/Circle goes back. At co-op team votes,
A/Cross accepts and B/Circle declines.

Bindings are local to each player and work in singleplayer, deathmatch and co-op.
Host rules still determine which gameplay features are enabled. Esc, F5 and F11
retain their fixed functions; Alt+F4 remains the window-close shortcut. Preferences
are stored separately in `controls.dat` (`<save-path>.controls` with `--save-file`).
Windows controller support uses the bundled SDL2 runtime. The portable input
layer is ready for a future PS Vita backend; a Vita port is not included yet.

Default keyboard/mouse controls:

| Control | Action |
| --- | --- |
| WASD | Move |
| Mouse / left-click | Look / fire |
| Space | Jump (enable in Extras) |
| H | Switch between first- and third-person view |
| E | Use doors and switches |
| 1–0 / mouse wheel | Choose a weapon (8: Time Strike, 9: cannon, 0: UMT) |
| Q | Return to the previous weapon |
| R | Reload Colts (Enhanced weapons) |
| Tab / N | Open or close NETRICSA |
| M | Open or close the automap (enable in Extras) |
| + / − / mouse wheel in automap | Zoom the map |
| Esc / P | Pause or resume |
| F11 | Toggle borderless fullscreen / windowed mode |

## Options

Open **Options → Graphics** for Display Mode, Renderer, Aspect Ratio, Mipmapping,
Surface decals, Water reflections, Godrays and Sprite shadows.
**Options → Settings** contains Language, Field of View,
Music Style, Music Volume and Sounds Volume. Set a volume to 0% to mute it.
Music Style cycles **Original / XM / SoundFont / MIDI** (available backends).
XM plays suitable installed local tracks, with Original fallback where a track
is unavailable. No XM soundtrack is bundled. Custom campaigns can play their
authored XM tracks.
See [XM mod music](analysis/xm-music.md) for the map music slot and format limits.
Default volumes are 80% music and 100% sounds; existing saved choices are retained.
**Renderer** offers **Software**, **GBA**, and **Vulkan** on supported hardware.
Choose it in **Options > Graphics** before hosting or joining deathmatch or
co-op. Players can use different renderers in the
same session; this choice does not change the host's game rules. Vulkan-disabled
builds offer Software and GBA. Custom-arena launches also retain the selected
renderer instead of forcing Software.
Vulkan draws world geometry and sprites on the GPU, with the existing HUD and
effects composition. Vulkan is the default, with automatic Software fallback
if unavailable; unavailable Vulkan is hidden from the choices. Existing saved
renderer choices are preserved. You can also
launch Vulkan with `play-native.cmd --vulkan`.
Below Renderer, **Aspect ratio** offers **Native** (fill the window, default)
or **3:2** (preserve the original GBA view with black bars). This choice applies
to Software and Vulkan; the GBA renderer always uses 3:2 and disables the row.
**VSync** synchronizes presentation on supported systems in all three renderers.
It defaults to On; existing saved On/Off choices are retained.
Vulkan also offers optional **Antialiasing**, **Anisotropic filtering**,
**Ambient occlusion** and **Motion blur**, all Off by default. Anisotropic filtering
keeps magnified textures sharp; ambient occlusion follows world texels. Motion blur
affects the scene while keeping weapons and HUD sharp.
**Mouse sensitivity** in **Options → Controls** adjusts horizontal and vertical aiming together from
**10% to 300%**, with **100%** preserving the previous PC control speed.
**Mipmapping** uses the original smaller texture and sprite images at distance.
It is enabled for fresh settings and always enabled in GBA mode.
**Field of view** adjusts native rendering from **60° to 120°**, defaulting to
**70°** (the existing view). This is the horizontal angle at 3:2; wider displays
show more to the sides. GBA rendering keeps its fixed view and disables this slider.

Additional music choices include **XM**, **SoundFont** and **MIDI** when available. SoundFont uses an
optional instrument file; MIDI uses the Windows GS synthesizer. You’ll only see choices
that work on your computer. See the
[SoundFont setup guide](soundfonts/README.md) if you want to try it.

Under **Options → Extras**, you can turn jumping, third-person view, in-game
NETRICSA and the automap on or off. **Weapon bobbing** moves first-person weapons
and their muzzle flashes together. **Jump**, **Enhanced weapons**, **Automap**
and **Weapon bobbing** are off by default.
Player-fired rockets, Prion shots and cannonballs use collision sizes derived
from their sprites, including height clearance. Their visible launch position
stays aligned with the view weapon in all renderers.
In Graphics, **Surface decals** adds connected stains and edge details on floors
and ceilings, plus animated glints, ripples and shoreline waves on water.
**Water reflections** adds scenery reflections with 50% alpha blending, at full
viewport resolution in native mode and 240×160 in GBA mode. **Godrays** adds
short textured light shafts beneath open skies. **Sprite shadows** adds
size-scaled shadows behind players, enemies and items. These four effects are
independent, off by default and available in all three renderers.
**Vertical aim** is on by default for vertical mouse aiming. Turn it off for
original GBA auto-aim and the target-following crosshair; GBA rendering always
retains original aiming.
Extras groups gameplay choices first, then HUD and convenience settings.
**Gameplay: Original / Classic** changes enemy behavior and difficulty rules
independently of **Weapons: Original / Enhanced** and the HUD. Classic offers
Tourist, Easy, Normal, Hard and Serious, with Mental unlocked after completing
the campaign on Serious. Difficulty affects damage, behavior and player health
regeneration as well as enemy health. Explosions and werebull attacks apply
horizontal knockback; shotgun knockback is limited to smaller enemies.
Classic doubles ordinary blood-spray size while keeping chainsaw sprays unchanged.

**Options > Extras > Achievements** contains 22 awards and their requirements,
progress and pixel-art icons. Eight hidden awards conceal their names and artwork
until unlocked. Campaign milestones, deathmatch results, weapon challenges and
secret discoveries have their own mode requirements. Eligible enemy-kill totals
count your own co-op kills. **I Am Speed** requires all twelve original levels
with bonus time left on Normal or higher; qualifying levels are saved across runs.
Classic gameplay also permits Prion boss infection. Infected bosses gain double
their current health once, run their AI and animations twice as fast, and fight
nearby enemies while their summoned groups remain alive. Their Prion drain is
30 HP per second: a full infected boss loses about 1% of its bar every two seconds.
They can still be killed normally. Original gameplay keeps boss immunity.
The Classic HUD turns the boss bar's fill red below 25% health.

Progress saves automatically in `achievements.dat`. Notifications appear one at
a time in menus and gameplay; **Achievement popups** in Extras can disable them
without stopping progress. **Clear Data in Settings also clears achievements.**
God-mode runs and automated smoke tests do not earn achievements.

The **HUD** row switches between **Original** (default) and **Classic**, a usable
green HUD built from the retained older artwork. Its custom crosshair changes
from green to yellow to red with the target enemy's remaining health. All graphics modes support it,
and the game saves your choice.
Classic also shows a centered weapon selector when switching weapons. The selected
weapon and its ammo highlight white immediately; the selector hides after three seconds or when firing.
Classic shows the high score at the top center, with the timer underneath.
Its message counter shows unread NETRICSA weapon/enemy dossiers. Enemy
dossiers unlock after a kill. Viewing an entry clears its unread status.
Opening NETRICSA during play selects the newest unread dossier automatically;
reopening it after reading advances to the next unread entry.
Every level's starting equipment is already familiar and does not add unread
messages. Weapons discovered during play still create new entries.
In Classic HUD, new entries play a notification cue twice with half a cue's duration of silence between them,
and blink the analyzing text in HUD green without a background, then move the
blinking message panel inward and back like TFE. Classic HUD follows Serious
Engine-style positioning in widescreen and4:3 windows.
Original HUD does not play the new-entry notification cue.
Its timer has a compact backing, usable buttons show the retained green Use
sprite, and Tommygun ammo uses a custom vertical-bullet badge distinct from Minigun rounds.
Low health/ammo counters and ammo bars turn red; low armor turns gray, using
TFE's alert thresholds. The white damage/ammo flashes still take priority.
Original HUD preserves the GBA layout and pixel padding: lives upper left,
weapon icon upper right, score/time top center, status bars lower left and ammo
lower right. GBA rendering keeps the original coordinates intact; PC rendering
anchors those same groups to the window edges without changing their padding.
Existing saved choices are retained. Turn Enhanced weapons on to use
single/dual Colts with reloads and a different double-shotgun spread. Once you
have both Colts, press **2** again to switch between one and two guns.

## Saves and problems

Beating a level unlocks the next one in **Select Level**. New Game keeps your
unlocks. Passwords start you with the original weapons, ammo and difficulty for
that level. The game saves your unlocks and settings, but not your place halfway through a level.
Select Level shows each level's highest completed difficulty on the right, with
separate records for Original and Classic gameplay. Singleplayer and co-op
completions count, including custom campaigns. A dash means no difficulty was
recorded; older saves retain known Mental completions, but other past results
cannot be recovered. These records are saved in `save.dat.difficulty` and reset
by Clear Data.
Finishing the campaign or quitting a run through Pause
offers name entry if your score qualifies. Type up to twelve characters and
press Enter to save it. Dying consumes a life and automatically retries the level
with its starting equipment and score. After the last life, Game Over plays
before returning to Main. No restart confirmation is required.

If the game closes with an error, the launcher shows it and saves a log in
`build/logs/`. If you report a problem, please include the level, what happened, your
graphics/music settings and the log if you have it.

**[Report a problem](https://github.com/ZynChroMaTiK/ss-advance-decomp/issues)**
· [See what is planned](https://zynchromatik.github.io/ss-advance-decomp/#features)

## Modding

Source mods require Python 3.10+ on PATH, or `SSA_PYTHON` pointing to its executable.
The Windows package includes runtime mod tools and schemas; the standalone editor
and example content described below are separate downloads/source tools.


Original multiplayer arenas can use an explicit replacement pack on every peer:
add `--arena-mod "C:\Mods\ArenaArtwork.gro"` to `--host` or `--join`.
The game checks the full package identity before play and rejects mismatches.
Custom arena previews now use `--arena-preview compiled.zip` with Host/Join,
including [original pickups and item pads](analysis/custom-arena-items.md).
Saved folders/GRO can launch with `--arena-source PATH --arena-id namespace:map/name`;
see [arena source launch](analysis/custom-arena-source.md).
Supported arena assets now use the existing [asset inspectors](analysis/arena-editor-validation.md)
with arena-specific validation before saving.
SLADE also provides [Arena Settings, Compile Arena Preview and Play Arena](analysis/arena-settings.md)
for saved folders/GRO; Play Arena starts solo practice and returns to editing on exit.
**Export Arena Mod** now delivers [single-arena runtime packages](analysis/arena-runtime-packages.md)
for explicit `--arena-mod` Host/Join. [Native arena catalogue discovery](analysis/arena-discovery.md)
feeds the Multiplayer menu's Arena selection page.
See [custom arena launching](analysis/custom-arena-network.md) and
[multiplayer mod compatibility](analysis/multiplayer-mod-compatibility.md).

The archive extension is now `.gro` (formerly `.ssm`). Existing `.ssm` files
remain readable and can be renamed directly: both contain the same editable ZIP
with root `mod.json` (`ssa.mod`). New editor saves and examples use `.gro`.
This does not make unrelated Serious Engine `.gro` archives compatible.

**`.gro` is the unified editable format for all modding.** Its intended scope
includes replacing existing content, adding new content, and combining both in
one mod: graphics, audio, maps, campaigns, enemies, weapons, items, gameplay and
presentation. The editor and game share the same archive and root `mod.json`.
Import commands are starting templates within this format.

Support is being implemented incrementally. The current compiler handles custom
campaigns and original-graphics replacements through separate internal consumers;
combining a campaign with original-asset replacements in one package is still an
implementation gap. See the [unified format design](analysis/modding-formats.md)
for the intended scope and the individual guides for working features.

**Original graphics mods** can now replace world sprites, weapon/HUD sprites,
both skies, menu graphics/fonts, NETRICSA artwork and story panels, as well as
walls. In SLADE SSA use **SSA > New Mod > Original asset replacements**, edit the imported
indexed PNGs, and save a `.gro`. Keep original dimensions and palettes; only
changed images are compiled. See the [graphics mod guide](analysis/modding-original-graphics.md)
for target names, mip handling, conflicts and current limits.
Texture-only packs use this same format: choose a walls-only import in the same
command. Existing texture mods still load automatically; **Convert Legacy Texture
Mod** optionally saves them with the unified manifest.

The local **[Heritage Graphics pack](assets/heritage-graphics/README.md)** is
`mods/heritage-graphics.gro`: higher-detail artwork at the original sizes and
palettes, covering both chapters, actors, weapons/original HUD, skies and presentation art.
Classic HUD stays original; wall materials retain original color directions and lighting variants.
It also replaces floor/ceiling stains and edges, water glints, ripples and shore
waves; turn on **Surface decals** in Graphics to see them.
Restart the game and enable it in **Options > Mods**. Its PNGs are directly
editable in SLADE SSA. Modified original runs retain the existing restriction on
writing original campaign progress and high scores.

**New Mod** offers a basic workspace or an original-asset replacement template.
**Import Original Assets** adds selected artwork to an existing mod folder or
saved `.gro`, preserving edits. Import as editing references for campaign work,
or register replacement targets in an original-asset replacement mod.

Put editable `.gro` files or plain project folders into `mods` beside the launcher.
For example, `mods/karnak-advance/mod.json` registers the folder and
`mods/karnak-advance/maps/karnak.udmf` holds the editable map. Keep the
original archive outside `mods` to avoid duplicate IDs. Save directly in the
folder and launch normally without repacking. See the [folder guide](mods/README.txt).

The animated **Loading mods** screen prepares changed
content. **Options → Mods** enables/disables installed mods; **Single Player →
Custom campaigns** lists enabled campaigns and their levels. Each campaign's
first level is unlocked; finishing a level unlocks the next. Preferences and
custom unlocks are saved separately in `save.dat.mods`. Restart after editing
installed sources. Clear Data is now in **Options → Settings** and clears these
preferences and unlocks too. [Details](analysis/mod-browser.md).

Save your mod in [SLADE SSA](editors/slade-ssa/README.md), then play it directly:

```powershell
.\play-native.cmd --mod "C:\Mods\MyCampaign.gro"
```

The same editable `.gro` archive works in the editor and game, with `mod.json`
inside. Mod folders and linked profile JSON also work. The game prepares saved
source automatically and caches it under `%LOCALAPPDATA%\SeriousSamAdvance\Cache\Mods`.
Every load checks source contents, dependencies and compiler changes; unchanged
mods reuse the cache, and missing or corrupt cached data is rebuilt.
Use `play-mod.cmd "C:\Mods\MyCampaign"` for a fresh isolated test session.
Source loading requires Python 3.10+ and a built game. Legacy `.ssaproj` and
`.ssamod` remain readable. See the [editable mod workflow](analysis/modding-source-mods.md)
and [supported content](analysis/modding-runtime-packages.md).

### Optional example · Copper Tide

In [Copper Tide](editors/slade-ssa/examples/copper-tide/README.md), work your way
upstream through three maps to restart the river. Enable `copper-tide.gro` under
**Options → Mods** and pick **Single Player → Custom campaigns → Copper Tide**.
Turn left, approach the red sun on the wall and press **E** to unlock the gate.
The pack also changes an original wall and selected sound and music slots.
Enable the separate `dry-dock.gro` to play **Dry Dock** in competitive multiplayer.

For co-op, enable the campaign on each PC; the host selects **Copper Tide**
under **Co-op > Map** and sets the player limits.
The portable bundle is `build/Copper-Tide-1.0.0.zip`.
The [project guide](editors/slade-ssa/examples/copper-tide/README.md)
maps all 18 roadmap features to assets and editing exercises. See the
[build and test notes](analysis/copper-tide.md) for reproducible checks.

### Earlier campaign

[The Asterion Signal](editors/slade-ssa/examples/asterion-signal/README.md) is a
six-map combat campaign with Egypt and Rome episodes, separate palettes and sky
artwork, branching rooms, terraces, props, fences and XM music. It includes original
enemies and pickups, encounter conditions, starting equipment, tactical/strategic
NETRICSA pages, moving doors/lifts and original-style introduction/chapter/ending screens.
Collect the final golden ankh after defeating its defenders to finish.
Its editable pack is `asterion-signal.gro`. Enemy and pickup definitions use
original controllers; arbitrary new AI and inventory effects are not supported.
See [gameplay authoring](analysis/modding-gameplay.md) and the
[campaign presentation format](analysis/modding-campaign-presentation.md).

## Building it yourself

Want to work on the code? Here’s how to build it.

Install Git and Visual Studio 2022 Build Tools with the **C++ desktop workload**
and **CMake tools**. Clone this repository, open PowerShell in its folder and run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build-windows.ps1
```

You can build without a ROM. To play afterwards, put your own **European ROM** at
`orig/SSA.gba` and run `play-native.cmd`.
Install the **Vulkan SDK** before building to include the optional hardware
renderer. The game only needs a Vulkan-capable graphics driver to run it.
Without the SDK, the build retains Software and GBA. See the
[Vulkan backend notes](analysis/vulkan-renderer.md) for implementation and checks.

Run focused regression checks with `scripts/test-focused.ps1` (add `-SkipBuild`
to reuse the build). These cover settings, saves, audio status, rendering and
frontend screens without running campaign playthroughs. See
[the technical refactor notes](analysis/technical-refactors.md) for details.

## Looking through the code

The game source is in `src/`, `include/ssa/` and `platform/`. The website is in
`site/`. Tests and research notes explain how the port compares with the original.

- [Build setup and earlier development notes](DEVELOPMENT.md)
- [Current porting notes](analysis/porting.md)
- [Code recovered from the GBA game](recovered/snapshot/README.md)
- [Website editing guide](site/README.md)

Serious Sam and its artwork belong to their original owners. ROMs, personal
saves and SoundFont files are not included in this repository.
