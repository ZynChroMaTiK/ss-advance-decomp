# SSA modding showcase

This is the reproducible source of a documented SLADE SSA starter kit. Generate
the editable mods and compiled mods from the repository root:

```powershell
python editors/slade-ssa/examples/modding-showcase/create.py
```

The default destination is `build/ssa-modding-showcase`. An existing destination
is never overwritten; use `--output build/my-showcase` for another copy.
Add `--rom orig/SSA.gba` to include a separate original Egypt wall-replacement
mod. That optional authoring mod contains locally extracted artwork.

Open `build/ssa-modding-showcase/README.md` for instructions, or open
`exports/showcase.gro` in SLADE SSA. The package includes the same guide and
the complete asset catalogue. The `campaign` directory is also directly editable.

The kit contains:

- A three-map playable campaign: decorative and solid sprites, sector heights,
  passable fences, a blocked side enclosure, named exits and checkpoint support.
- A linked variant with explicit material, sprite and object replacements.
- A separate editor catalogue containing every current definition kind, indexed
  images, a small generated XM tune, PCM WAV and text/image cutscene examples.
- An optional original-wall replacement mod, separate from the campaign.
- Format, capability, authoring, packaging, replacement and roadmap documentation.

The draft catalogue is an authoring reference, not a playable mod. Its cutscenes, NETRICSA and gameplay examples require future engine adapters.
The playable campaign now includes an original XM melody. The
generator never enables these features in the playable campaign.

No original archives, mixed texture families, independent material palettes or
RGB texture payloads are introduced. Each mod uses one shared palette.
Generated artwork and audio are simple original examples. The optional ROM
import remains local and the ROM is read-only.
