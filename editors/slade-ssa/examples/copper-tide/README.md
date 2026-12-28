# Copper Tide

A river has gone missing. Follow a chain of bronze locks upstream, cut through
the cooling channels and bring the water back before the next ferry leaves.

**Three campaign maps · Dry Dock arena · 2, 4 or 16 player co-op · Four original XM tracks**

## Play

Use the current Windows build and your own supported ROM. For normal menu play,
install just `copper-tide.gro` and `dry-dock.gro` in `mods`. Enable the desired
packs in **Options → Mods**. Pick **Single Player → Custom campaigns → Copper Tide**
or **Multiplayer → Arena selection → Dry Dock**. Changes to the original wall,
sound and music slots are active while the campaign pack is enabled. Other
replacement packs later in the load order can take precedence.

The expandable project lives under `build/copper-tide` by default. Use the
following files inside its `exports` directory.

| File | Use |
| --- | --- |
| `copper-tide.gro` | Editable combined campaign and replacements. Open in SLADE SSA. |
| `dry-dock.gro` | Editable competitive arena. Choose a capacity up to 16. |
| `copper-tide.ssamod` | Compiled single-player campaign with the original replacements. |
| `campaign.zip` | Campaign-only preview, including stories and level audio. |
| `copper-tide-2p.zip`, `copper-tide-4p.zip`, `copper-tide-16p.zip` | Choose one in **Multiplayer → Co-op campaigns** on every PC. |
| `dry-dock.ssamod` | Matched custom arena runtime package for Host and Join. |
| `copper-tide-originals.ssamod` | Matched graphics, sound and XM replacements for the original competitive arenas. |

Do not install multiple copies of one ID. The authoring folders and
`coop-source.gro` stay outside `mods`. The co-op source shares the campaign ID.
It omits the root graphic override because co-op accepts only the campaign,
team starts and optional original audio banks. The custom arena owns its
geometry and artwork separately. No assets are transferred between PCs.

### Route notes

**Use E at the red sun on the north wall of the starting room.** Turn left
from the starting view, walk right up to the wall and face it. The sun turns
blue and a chime sounds. Cross the causeway to the east. The gate opens on
approach once unlocked. The bronze screens beside water are barriers. The
hanging screen inside the gate lets you walk through it.

1. **The Sunken Quay** — Cross the central bridge or flank the guards on
   dry ground. Keep going east. Two shallow steps lead to the exit marked
   with blue suns and gold arrows.
2. **The Red Spillway** — Turn north after the gate, then east into the open
   court. Or take the bright shortcut tile beside the southern pool. Walk
   south along the west side of the hot channel and turn east. The central
   path leads south again to the exit stairs. Avoid standing on lava.
3. **Heart of the Kiln** — Follow the central causeway. Take cover around
   the stone piers. Keep the boss at range and watch the two reinforcement
   bays. The first kill releases the golden Ankh on the stairs behind the
   kiln guard. Collect it to finish.
4. **Dry Dock** — The four corners have groups of four starts. The outside
   circuit links item pads, the inner ring has supplies, and the screened
   crossing in the middle gives a short route across the arena.

The story panels, checkpoint progression and tactical/strategic NETRICSA
pages are part of single-player presentation. In co-op, match the exact ZIP,
port and Friendly fire setting. The host takes slot 0 and guests take unique
remaining slots. Fill every slot. Use R after the death wait to return with
current weapons and ammunition. Everyone must vote with Enter to retry a
wipe, advance or finish. N declines. Esc opens the leave prompt.

## Build and launch from the repository root

Use Python 3.10 or later with Pillow and the repository's SLADE SSA backend.
The generator refuses to overwrite an existing project. Use a new output path
when rebuilding so that an edited copy stays intact.

```powershell
python editors/slade-ssa/examples/copper-tide/create.py --output build/copper-tide
.\play-native.cmd --mod build/copper-tide/exports/copper-tide.ssamod
```

For command-line competitive play, the host and guest use the same package.
Replace the loopback address with the host's IPv4 address for other machines.

```powershell
.\play-native.cmd --host 2 --arena-mod build/copper-tide/exports/dry-dock.ssamod
.\play-native.cmd --join 127.0.0.1 --arena-mod build/copper-tide/exports/dry-dock.ssamod
```

Use `copper-tide-originals.ssamod` on both machines instead to play a
stock arena with the replacement pack. Switches, bosses and campaign
progression belong to the campaign maps.

## Rebuild the co-op variants after editing

Make a working copy of the edited campaign folder outside `mods`. Remove
only its root `graphics` mapping from the copied manifest. Leave the wall PNG
in place because it is also an ordinary campaign material. The generated
`coop-source.gro` already has this adjustment. For the two-player version run

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-coop build/copper-tide/coop-source.gro --campaign-id coppertide:campaign/main --source build/copper-tide/starts-2.json --output build/my-tide-2p.zip
```

Use the 4 or 16 start plan for other sizes. If you move the start or change
geometry, edit the affected spawn plans and keep slot 0 at the single-player
start. Reload the ZIP through the co-op picker after rebuilding.

## All 18 retained features

| # | Where to look or what to try |
| --- | --- |
| 1 | The **PUMP** wall cycles four rotor images every nine ticks per frame. |
| 2 | The **FENCE** grille pulses over four masked frames. Index 0 makes holes. |
| 3 | Root soundtrack slots 111 and 131 play the Harbour and Breach XM modules. |
| 4 | Crossing the marked court fires `rush`, switching to Breach. The `ebb` event restores the map track 1,440 ticks later. |
| 5 | A custom chime signals the valve. Original sound slot 007 uses the new strike sample. |
| 6 | The valve starts a looping water emitter in the court with a 1,280-unit radius. |
| 7 | Open the GRO in SLADE SSA. Use the Material, Family, Sprite, Object, Encounter, Audio, Story and Campaign inspectors on the corresponding definitions. |
| 8 | The solid brazier uses eight views, four flame frames, bottom-centre pivots and a four-step idle timeline. Reeds have no collision. |
| 9 | The generator migrates numeric mover and teleport sectors to stable room IDs. Inspect the valve and room references after a sector split in SLADE. |
| 10 | The separate local `import-study` folder contains an adapted original map 0 and its conversion report. Review `import/original-map.json`. It does not reproduce scripts or progression. |
| 11 | The pump combines the animated rotor base with the stationary masked `sun-disc.png` overlay at (36,36). |
| 12 | The campaign GRO also binds `images/exit.png` to original Egypt wall 000 mip 0 and supplies original audio replacements. |
| 13 | In a single-player source launch, repaint a pixel on the current map's sky with SLADE, save the entry and archive, then press F5 in gameplay. Keep its dimensions and palette. Structural changes require restart. |
| 14 | Edit just `sky-quay.png` in a working copy and prepare the campaign again. The incremental compiler can reuse the other maps. |
| 15 | The game prunes eligible owned cache artifacts automatically. Keep editable GROs, saves and the local import study outside cache folders. |
| 16 | Dry Dock uses the original item-pad schedule 12 and up to 16 competitive starts. |
| 17 | Three co-op ZIPs use the campaign maps and explicit starts. They preserve carry between maps and restore the accepted map entry on team retry. |
| 18 | Launch the matching originals package on a stock arena, or the same Dry Dock package on all peers. The protocol checks package identity. |

## Source notes

`levels.py` holds the editable floor plans and placements. `art.py` draws
new indexed tiles, panoramic skies, story panels and sprites using the
original Egypt palette. All playable scenes use one family and a shared
palette. `score.py` creates six-channel XM 1.04 modules with embedded mono
samples, plus signed 16-bit PCM WAVs. The music, sound design, illustrations,
maps and story were created for this project. No original sprite layout,
AI, weapon behavior or general gameplay scripting is added.

The optional local import study uses the supplied ROM read-only. Keep that
study local. Use `--skip-study` for a build without the separate adaptation.
The study is excluded from all playable exports.
