# The Asterion Signal

A six-level combat campaign across two ancient observatories. Egypt's three maps
lead into a Roman episode with new limestone, terracotta, bronze and mosaic walls.
Each episode preserves every index of its corresponding original world palette,
so the original weapon, player and enemy sprites retain their intended colors.
Open courts, colonnades, raised galleries and screened vaults alternate with
interior passages. Each episode has its own custom sky panorama.

## Play and edit

Revision 0.8.0 enlarges the main room/corridor footprints by about45%, with wider
pool promenades and lava walkways. Wall textures retain their original density;
columns, planters and16-unit stair risers keep their physical size. New Egypt
and Rome sky panoramas have layered clouds and distant terrain, horizontally
matching edges and uniform top/bottom tints for the extended background.

Each map includes a reflecting-pool court and a separate lava chamber, with dry
routes around the basins. Water is shallow and safe; touching the
lava floor is fatal, following the original game's lethal-floor policy. Stone
columns, gallery pilasters and seven raised planters per level are actual sector
geometry. Only the trunks and foliage are sprites, rooted on geometric soil tops.
The older urn, crystal, instrument and column billboards are no longer placed.
Floor inlays and ceiling bands use contrasting original-palette sector colors.
Three-tread exit staircases, recessed128x128 paintings, cornices and skirting
remain, along with the switches and moving lifts. Jumping is not required.

Place `asterion-signal.gro` directly in `mods/`, then restart the game. Enable it
in Options > Mods. Choose Single Player > Custom campaigns > The Asterion Signal.
The first map is unlocked; reaching the top of each exit staircase unlocks its successor.
In each entrance, face the red bronze wall switch and press **E** when the Use
prompt appears. It turns green, permanently unlocks the stone gate and activates
a delayed defender. The switch works once per level attempt.
The introduction plays before the first map, a chapter ending follows Lens of
Asterion, and the final ending follows Celestial Citadel. Defeat its defenders and
collect the golden ankh to finish. These stories use the original
campaign story screen: scrolling text on the left, a moving 128x128 image on the
right, the scrolling stone background, and original transition timing. There are
per-level tactical/strategic NETRICSA pages followed directly by the gameplay fade.
Every level ends with the original time/ammunition bonus count and Sam greeting
before the next map or chapter story. Earned bonus points carry forward. The
original par-time and greeting slot follows the custom map's index modulo 12.
Enter, Space, Escape, Tab or a click
skips the story. Up/W pauses text, Down/S accelerates it, and Right skips a hold.

Open the same installed `.gro` in SLADE SSA to edit its maps, indexed PNG graphics,
JSON definitions and XM tracks. Save and restart the game to recompile changed
content automatically. No runtime archive inside another archive is required.
The small ZIP entries under `maps/` are the editable map containers used by SLADE,
not compiled runtime mods. Structural authoring commands still require an unpacked
folder. Cache is disposable and separate from this source and campaign saves.

## Runnable capabilities demonstrated

| Feature | Editable source |
| --- | --- |
| Six-map, two-episode campaign, inventory carry and unlocks/checkpoints | `definitions/campaign/main.campaign.json` |
| Unequal rooms, octagonal halls, narrow connecting passages, branching routes and steps | `maps/*.udmf`, `LEVEL-DESIGN.json` |
| Original-compatible 256-color RGB555 world palette, every index preserved | `definitions/palette/main.palette.json` |
| New indexed walls, family aliases and compiler-generated mip levels | `images/`, `definitions/material/`, `definitions/family/` |
| Contrasting 64x64 walls and 32x32 cornices, risers, door jambs and friezes | `images/*trim.png`, `*step.png`, `*jamb.png`, `*frieze.png` |
| Floor-anchored short bronze railings, 128x32 masked artwork | `images/*lowfence.png`, masked middle with `dontpegbottom` |
| Static masked billboards with bottom-center pivots | `definitions/sprite/` |
| Decorative props and solid cylinder props | `definitions/object/` |
| Dedicated bronze fence artwork with transparent openings in the image itself | `images/fence.png`, map sidedefs |
| Six full-length, openly licensed Visions XM compositions by Tomasz Kucza | `music/`, `definitions/music/` |
| Original-style introduction, chapter ending and final ending | `definitions/cutscene/` |
| Original enemies, weapons, ammunition, health/armor and ankh pickups | Map things 101/102, `definitions/enemy/`, `definitions/pickup/` |
| Sector-entry, delay and kill-count encounter conditions | Map definition `gameplay.encounters`, map thing `user_ssa_group` |
| Per-level starting equipment and final-ankh exit | Map definition `gameplay.loadout` and `gameplay.exit` |
| Tactical/strategic NETRICSA followed directly by gameplay | `definitions/netricsa/` |
| Switch-operated doors and counterweight lifts with raised routes | Map definition `gameplay.movers` |
| Usable wall switches, door unlocks and delayed encounter triggers | `gameplay.switches`, encounter `afterSwitch`, `images/*swoff.png` / `*swon.png` |
| Outdoor ceilings and custom panoramas | Ceiling `SSA000`, `definitions/sky/`, `images/sky-*.png` |

Gameplay actors are visible, editable placements in the same map that contains
the scenery. Enemy/pickup definitions bind `baseType` to an original WOD type;
enemy `health: 0` inherits original health. They reuse original art, AI, attacks,
weapons and pickup effects. New arbitrary AI, weapon behavior, actor animation
sets, and custom item effects are not implemented. Encounter conditions schedule
the original controllers rather than executing arbitrary scripts.

Starting equipment is used for fresh/selected entries and when carry is disabled.
Normal progression carries the inventory already earned. Weapons use engine
numbers 1..10 (chainsaw, Colts, shotgun, Tommygun, minigun, rocket launcher,
Prion, UMT, Time Strike, cannon). Infinite-ammo weapons need no ammo entry.

The intro references unused ROM song `0x72`, chapter ending `0x80`, and final ending
`0x79`. Their audio stays in the player's legally obtained ROM; it is not included
in this archive. These are unmodified original songs, not newly composed music.
Level music uses six full-length Visions tracker compositions by Tomasz Kucza,
released under CC BY 4.0. Their developing arrangements replace the short generated
loops. Samples remain embedded; no external sound bank or copied ROM samples are
included. See the music credits below and `music/README.txt`.

Fence transparency is authored in the dedicated fence image, not cut from a wall
texture. The native renderer uses its index-0 openings directly. Bronze screens
block movement; enclosed display rooms are intentionally view-only. Routes around
the screens lead to the bronze-star exit thresholds. Courts and passages are 37.5% wider than the previous revision. Each map has a
switch-operated stone door and a counterweight lift serving a raised route.
Lifts pause at both ends, carry stationary passengers and need no jumping.
Palms, cypresses, papyrus and olive trees use solid trunk cylinders; shots pass
through their billboards, while their stone planter bases and the masonry columns
block shots normally. Sprite roots sit on the planter's real raised floor.
Low railings enclose raised garden displays without repeating vertically through the opening.
Their movement collision remains a whole-line barrier, like the tall fences;
they are not jump-over obstacles. Egyptian and Roman materials both retain their
complete original palette while using stronger light/dark contrast and vivid accents.

Version 0.5.0 aligns XY architecture to a 64-world-unit grid, matching a full
32-pixel detail tile. Main walls repeat every 128 units, with horizontal phase
continuous across split cardinal walls and vertical masonry aligned to a shared
grid. Most ceiling spans use whole 128-unit repeats; doors retain their original
224-unit travel, while walkable steps and lift endpoints retain gameplay heights.
Each switch occupies exactly one 128x256-unit wall segment for its 64x128 texture,
so it neither stretches nor repeats. Chamfered corners retain undistorted world
texel scale, rather than stretching a tile to fit a diagonal.

Story text begins with the original spacing: three empty rows for intro and two
for chapter/final endings. The first heading remains white and body text yellow.

Package linking and custom-asset overrides are build workflows, not extra gameplay
features. The separate modding-showcase kit demonstrates those and original Egypt
wall replacements. Original-wall replacements cannot be combined with a custom
campaign's palettes. General movers, arbitrary script actions, entirely new
weapon controllers and fonts remain outside this bounded gameplay adapter.

## Music credits

Visions, parts I-VI (1998), by **Tomasz Kucza / magory.net/music** (Magnesus).
Available under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) from
[Retro 16-bit music tracks](https://opengameart.org/content/retro-16-bit-music-tracks).
The embedded sample amplitudes are reduced by 6.02 dB to prevent mixer clipping;
8-bit samples are first promoted to 16-bit to retain their precision, and
unused legacy header bytes are normalized to zero. The compositions, patterns,
timing and original instrument credits are preserved.
See `music/README.txt`, `music/sources.json` and `music/CC-BY-4.0.txt` in the mod.
Unmodified source modules and their hashes are retained in `music-source/` beside
the generator. The installed XM files can also be edited directly in a tracker.

## Artwork and rebuilding

New artwork was generated with the built-in imagegen tool specifically for this
example, then cropped, resized and quantized to the shared game palette. It was
not extracted from the original game. `ART-PROMPTS.json` records the prompts.
The fence's separate generation prompt is `FENCE-PROMPT.txt`; the additional sky
and Roman wall atlas prompt is `EPISODE-ART-PROMPT.txt`. The repository retains
full-resolution art in this example's `art-source/` folder.
`ARCHITECTURE-PROMPTS.json` records the new wall/detail atlas and short railing
prompts, also produced with built-in imagegen.
`SWITCH-PROMPTS.json` records the matching Egyptian/Roman off/on panel atlas.
`GALLERY-PROMPTS.json` records the framed paintings and trimmed wall atlas,
generated with built-in imagegen and mapped to the unchanged original palettes.
`GARDEN-PROMPTS.json` records the tree-only edit and pillar/basalt wall atlas.
The initial potted atlas is retained only as an art source; it is not used by
the installed plants. Planters, columns and pilasters are editable map geometry.
Only the final editable indexed images are needed in the installed mod.

From the repository, with Pillow installed and the supported ROM at `orig/SSA.gba`
(or supply `--rom PATH`, used to derive the palette without changing the ROM):

```
python editors/slade-ssa/examples/asterion-signal/create.py --output build/asterion-new
```

Use a fresh output path. The generator refuses to overwrite source edits. To
install on first creation, add `--install mods/asterion-signal.gro`.
The final archive is editable without Pillow or the generator.
