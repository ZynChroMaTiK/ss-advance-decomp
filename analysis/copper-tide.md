# Copper Tide and Dry Dock

Copper Tide is the featured mod for the [18 retained features](modding-roadmap.md).
It follows a drained river from The Sunken Quay through The Red Spillway to
Heart of the Kiln. Dry Dock is a companion competitive arena. The
[authoring guide](../editors/slade-ssa/examples/copper-tide/README.md) has
route notes, an export table, the co-op rebuild procedure and an exercise or
asset for each feature. The earlier Asterion Signal campaign remains installed.

## Play or edit

The portable bundle is `build/Copper-Tide-1.0.0.zip`. Extract it outside
`mods` and follow `START-HERE.txt`. It includes the editable GROs, the
co-op source variant and spawn plans, nine exports in total, a guide and
SHA-256 checksums. The ROM and local import study stay out of the bundle.

The local install uses just `mods/copper-tide.gro` and `mods/dry-dock.gro`.
The launcher enables newly discovered mods by default. Copper Tide replaces
Egypt wall 000 at mip 0, music 111 and 131 and sound 007. Use **Options → Mods**
to change precedence or disable these replacements along with the campaign.
To try the source campaign directly, select its ID explicitly. Omitting
the ID on a source pack with replacements selects its original-game content.

```powershell
.\play-native.cmd --mod mods/copper-tide.gro --mod-campaign coppertide:campaign/main
.\edit-ssa.cmd mods/copper-tide.gro
```

For an isolated artwork exercise, launch a working copy of the GRO with the
same campaign ID. Edit `images/sky-quay.png` on the first map, save both the
entry and the archive, and press **F5** during gameplay. Keep dimensions
and palette unchanged. See [live artwork reload](live-mod-reload.md) for limits.

For [co-op](coop-frontend.md), choose the matching team ZIP under
`build/copper-tide/exports` on every PC. The ZIPs include the two original
audio banks and the same campaign content as `campaign.zip`. The replacement
wall stays out of the co-op root. The campaign's own artwork still loads.
Keep the original-map conversion study local and outside the game catalogue.

## Reproduce

Use a Windows build of the game, your own supported ROM in `orig/SSA.gba`,
Python 3.10+ with Pillow, Visual Studio 2022 C++ and CMake. Run from the
repository root. Skip the first command when the default project already
exists. The generator refuses to overwrite edits.

```powershell
python -B editors/slade-ssa/examples/copper-tide/create.py
cmake -S editors/slade-ssa/examples/copper-tide -B build/tide-check -A x64
cmake --build build/tide-check --config Release --target copper_tide_check --parallel 8
python -B editors/slade-ssa/examples/copper-tide/verify.py
```

The verifier uses a private temporary cache and local profile directory.
It writes logs and an opening screenshot under `build/copper-tide`. The
[validation report](copper-tide-validation.json) binds the results to the
authoring scripts, native executable, route test and exported packages.

- The single-player route uses native movement, turning, Use, weapon selection
  and firing, drawing periodically. Each map requires the switch and rush
  triggers. The final route also requires boss defeat and the golden Ankh.
- Each team size first runs a local session. The test records host commands
  and exit digests, then replays the commands through a separate checked
  owner per slot over UDP loopback. Each guest submits neutral input. Each
  peer must match the reference exit digest, vote at all three exits and
  reach completion. Friendly fire is off. The test uses accelerated time
  and one process. The [launcher acceptance suite](coop-acceptance.md)
  uses a separate campaign fixture and covers both Friendly fire settings.
- A 130-frame launch exercises the combined runtime pack. This exposed a
  Windows stack overflow in the launcher. The single process-wide `App` now
  uses static storage, leaving stack space for nested mod loading.
  A separate launch of the installed source with the explicit campaign ID
  produced the same 640×480 opening snapshot as the runtime pack.
- Two processes play 120 synchronized ticks on Dry Dock and again on an
  original arena with the replacement pack.
- The source compiler must reproduce the compiled campaign byte for byte.
  The browser must list three choices across the two GROs. A temporary
  sky substitution must rebuild exactly one map and reuse the other two.
  The report records the cleanup pass. No cache pressure is simulated here.

These checks use scripted inputs and local networking. Manual navigation,
live painting, listening, physical LAN and Internet play remain untested on
this particular mod.
