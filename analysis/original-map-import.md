# Original SSA map importer

The importer reads the supported, unchanged 8 MiB AENP ROM supplied by the user.
It creates a new editable mod folder. It does not modify the ROM, existing mods,
saves or installed packs, and does not restore original-archive editing to SLADE.

Use **SSA > Import Original Map...**, select resource 0..15, then choose a mode:

| Mode | Result | Intended use |
| --- | --- | --- |
| Geometry draft | Original sector layout, wall art, palette and one start | Review and manually adapt the original structure |
| Map preview adaptation | Convex cells and supported untriggered enemies/pickups; compilation must pass before publication | Edit and test an admitted custom-map subset |

Both modes produce `IMPORT-README.txt` and `import/original-map.json`. Read them
before using the result. Neither reproduces the original campaign behavior.

```powershell
python editors/slade-ssa/backend/ssa_tool.py import-original-map NEW_FOLDER --name mymod --rom orig/SSA.gba --original-map 0 --map-conversion adapted
```

Omit `--map-conversion` or use `draft` for the previous geometry-draft behavior.
The destination must not exist. Import stages and validates the whole project,
rechecks the ROM digest and destination, then publishes the new folder. Links,
reparse destinations and occupied targets are rejected.

For the adaptation, use **Compile Map Preview...** and select `mymod:map/original`.
Run the resulting ZIP with the native game's `--map-preview` option. A map preview
does not supply a campaign: author its exit, campaign and desired controls with
the existing editors before using Play Mod or exporting a campaign. Saving an
editable GRO preserves the source and import report.

## Retained content and explicit changes

Both modes preserve original wall image dimensions, indexed pixels and the full
selected Egypt or Rome palette. No RGB materials, mixed sets or palette remapping
are introduced. Wall aliases use deterministic `Tnnn` names. The custom compiler
generates its normal mips; original mip images are not imported.

The draft retains wall vertices, line/side layout and offsets, supported flags,
flat-color/sky selectors and stable identities. Detached compiled vertices are
excluded from UDMF and retained in the report. Closed sectors open to 128 units
of clearance because editable interchange requires positive clearance. Original
heights and raw records remain in the report. Draft validation is not native
admission.

The adaptation subdivides sectors into convex cells without moving wall
boundaries. It preserves source-sector ownership in `cellOriginalSectors` and
reports every material fallback, floor-selector change, start adjustment,
unsupported line policy and omitted actor. Specifically:

- Sector clearance is at least 128 units. Closed doors are static openings;
  original mover schedules, locks and switches are not inferred.
- Floor selectors unavailable in the preview profile use the closest permitted
  color in the same original palette. The report records whether the RGB555
  color is identical. Original floor hazards are not translated.
- Portal middles and unsupported pegging/blocking policies are reported and
  omitted. Surfaces exposed by adaptations use reported existing wall artwork.
- A start that falls on an artificial cell boundary can move to a nearby clear
  position within the same original sector, at most 256 units on either axis.
  Both positions are recorded. Walls never move to accommodate it.
- Supported untriggered original enemies and pickups become ordinary editable
  enemy/pickup definitions and UDMF placements. Health zero retains original
  enemy defaults. Original headings and positions are preserved. Unsupported
  types, trigger-bound records, placements on cell seams and actors exceeding
  headroom or the 64-actor limit remain in the omission report.
- Scripts and their spawn lists, original mover records and special line records
  are retained as reference data. They are never executed by the importer.
  Story, music, exits, multiplayer starts and progression require authoring.

Original map 1 has a source ownership defect: the front side of line 560 names
sector 84, leaving an orphan edge there and an open boundary in sector 85.
Adaptation assigns that side to sector 85. Both sectors have identical heights
and flat selectors; the wall endpoints and its sector-87 back side stay fixed.
`topologyRepairs` records this repair. The draft retains the original assignment.

## Geometry recipes and validation

`original-map-cells.bin.z` contains sector/vertex indices, per-map decoded hashes
and the explicit ownership repair. It contains no map coordinates, artwork or
ROM streams. The backend resolves indices only against the pinned ROM and checks
recipe sizes, hashes, indices and convexity. Existing source/native limits remain
authoritative. The importer adds no engine format, renderer or network protocol.

Developers can reproduce the recipe with `scripts/build-original-map-cells.py`
and Shapely 2.1.2. That development dependency is isolated from the distributed
standard-library backend. Ordinary imports require no Shapely installation.

The delivery gate is `scripts/test-original-map-adaptation.py`, with evidence in
`original-map-adaptation-validation.json`. It covers original decoded hashes,
area and wall-boundary conservation, all 16 map compilations and native loads,
cell lookup, simulation and all three renderers, malformed native previews,
and Egypt/Rome folder/GRO map editing with byte-identical runtime recompilation.
The earlier draft tests remain in `scripts/test-original-map-import.py`.

`compiledPreviewReady` records successful custom compilation. `runtimeReady`
stays false for the authoring report: native admission still runs when loading
the compiled result. No lossless behavioral conversion or full manual
playthrough is claimed. The 33 scrapped features remain excluded.
