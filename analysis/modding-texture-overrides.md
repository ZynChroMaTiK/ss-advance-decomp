# Original wall texture overrides

**Legacy contract, superseded for new authoring on 2026-10-26.** Use
[Original Graphics Mods](modding-original-graphics.md) for walls, sprites, skies
and menus in one editable `.gro`. The editor has one import command with all/wall
selections, followed by Save Mod Archive and direct play. Existing texture sources
compile through the graphics loader automatically; an optional converter writes
a new canonical source archive. Existing compiled texture previews/packages keep
the consumer described below. The authoring menu names below are historical.

Delivery update: [runtime packages](modding-runtime-packages.md) now export this
consumer as `.ssamod` and load it with `--mod ... --level N`. The legacy preview
workflow below remains supported; its single-level restrictions are unchanged.

Implemented 2026-10-24 as a bounded development preview. SLADE imports original
wall artwork into an editable indexed-PNG project, compiles changed textures,
and the native game previews them on an original campaign level. This does not
implement general `.ssamod` loading or original sprite/HUD/audio replacement.

## Authoring workflow

1. In SLADE SSA choose **SSA > New Original Texture Project**. Select Egypt or
   Rome, your original ROM, a package ID and an empty project directory.
2. Paint the PNGs under `images/` using SLADE's graphics editor. Material JSON
   identifies each original target in `editor.baseTexture` and records its exact
   original eight name bytes in `editor.originalNameHex`. The manifest's
   `overrides` declarations are authoritative. Generated `T000`-style aliases
   provide safe editor names without renaming original runtime resources.
3. Save all changes, then choose **Compile Original Texture Overrides**. Select
   the ROM and an output `.zip` outside the source project. Only changed original
   textures are emitted; an unchanged project reports that there is nothing to
   compile. Normal `.ssaproj` source export/import works for these projects.
4. Run the game with `--texture-overrides textures.zip --level N`. Egypt uses
   levels 0..5; Rome uses 6..11. A family mismatch fails explicitly. Escape exits.
   Death or level completion ends the preview. Original saves, scores and
   preferences are disabled; this preview does not advance campaign progress.

Legacy diagnostics for an existing texture source tree:

```powershell
python editors/slade-ssa/backend/ssa_tool.py base-texture-catalog orig/SSA.gba --base-family egypt
python editors/slade-ssa/backend/ssa_tool.py compile-texture-overrides build/mytextures --rom orig/SSA.gba --output build/mytextures.zip
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --texture-overrides build/mytextures.zip --level 0
```

The catalog lists 101 Egypt and 121 Rome original wall textures, including their
dimensions and exact names. It reads the pinned, unchanged 8 MiB ROM whose SHA256
is `f3eafb3cb3a7e19d4a0daad87a6d60e9250b2a4e1075779aca8af1b1e3981258`.
No ROM or extracted original artwork is bundled with the editor.

## Source contract

Canonical artwork remains `indexed-png-v1`: non-interlaced 8-bit indexed PNG,
256 RGB555 palette entries, preserved pixel indices. For original walls:

- The project uses exactly one original family palette. Every palette entry,
  including index zero, must match the ROM family. The original runtime still
  applies its normal palette effects and separate OBJ/HUD palette behavior.
- Target IDs are `base:material/egypt/000` through `/100`, or
  `base:material/rome/000` through `/120`. The numeric suffix is the original
  highest-resolution archive index. IDs from both families cannot be combined.
- Each target maps to an owned, registered `ssa.material` ID in `mod.json`.
  Dependencies and required capabilities are empty in this standalone profile.
  The source manifest schema is
  [base-texture-manifest.schema.json](../editors/slade-ssa/schemas/base-texture-manifest.schema.json).
  Ownership, original metadata and exact palette checks are semantic compiler
  checks beyond the JSON schema.
- Dimensions stay exactly original, with opaque pixels, repeat wrapping and
  `worldUnitsPerTexel: 2`. Masked fences and resized original walls are rejected.
- `mips` is empty or contains exactly two indexed PNG paths, half and quarter
  size, sharing the exact palette and opacity policy. With no authored mips,
  unchanged base pixels retain all original mips. Changed base pixels generate
  half/quarter mips by deterministic top-left nearest sampling. Authors can
  supply their own mips, including mip-only edits.
- This compiler admits palette, family and material definitions only. Custom
  map/campaign compilers reject base override declarations instead of ignoring
  them. The existing campaign profile linker still rejects base targets; mixing
  these previews with linked custom campaigns remains future integration work.

Imported originals are local authoring references. The compiled preview omits
unchanged textures; it is not a delta codec for individual changed pixels.

## Development binary profile

The output is an SSA ZIP with exactly two entries, sorted as `overrides.bin`,
`preview.json`. Both use STORED compression, regular-file attributes, CRC32,
matching local/central headers, and no extras, comments or trailing bytes. The
archive is bounded to 8 MiB. It is a private preview cache, not `.ssamod` v1.

`preview.json` is exactly UTF-8
`{"format":"ssa.texture-overrides","version":1}` followed by LF.
All binary integers are little endian. `overrides.bin` contains:

| Offset | Content |
| --- | --- |
| 0 | Eight ASCII bytes `SSATEX01` |
| 8 | u16 family: 0 Egypt, 1 Rome |
| 10 | u16 record count: 1..101 or 1..121 |
| 12 | u32 reserved zero |
| 16 | 32 bytes of the pinned ROM SHA256 |
| 48 | 256 original u16 RGB555 palette entries |
| 560 | Ordered variable-length texture records |

Each record contains u16 original base index, eight exact original name bytes,
u16 base width, u16 base height, u32 combined mip byte count, then base/half/quarter
pixels. Each mip uses column-major order (`x * height + y`). Records are strictly
increasing by original index. No record padding or trailing payload is allowed.

The native loader validates the full ROM hash, palette, exact original base names,
dimensions, all mip spans and ZIP integrity before publishing owned package
storage. Lower mip names follow the original case-insensitive lookup; Egypt's
`wall07g` uses uppercase names in its lower mip archives. Application must occur before first simulation/draw, outside updates
and queries. It preflights every record before copying any pixels into existing
owned texture buffers. Texture indices, names, dimensions, pixel addresses,
map bindings and gameplay state remain stable. The package can be freed after
application. Arena and custom-map instances reject this API.

## Validation and remaining work

`python scripts/test-texture-overrides.py` builds generated checkerboard
replacements for both families, runs paired original/patched native instances,
checks gameplay hashes and palette equality, all mip copies, stable descriptors,
visible output changes, unchanged ROM, malformed packages and atomic failure.
It also exercises the Windows frontend and existing profile-file sentinels.
Evidence is recorded in `modding-texture-overrides-validation.json`.

Validation on 2026-10-24 passed: 120 paired native frames across the two families,
36 malformed-package cases, and two-frame Windows previews in Software,
original-style and Vulkan (RTX 4060 Laptop GPU). The source/catalog tests form
part of 87 passing authoring tests; native SLADE integration, all 16 focused
CTest regressions, and existing v1/linked campaign preview checks also passed.
The portable C source passes GCC's warning-as-error compilation.

`scripts/test-slade-ssa.ps1` covers authoring import/export, original catalog,
no-op and changed-only compilation, palette/dimension/mask/mip restrictions,
wrong targets, ROM identity and the native SLADE compilation bridge. This is
automated integration evidence, not a manual painting session or a full original
campaign playthrough.

Next integration work is a common runtime package/provider layer for `.ssamod`,
followed by other original asset consumers. New objects/collision, masked walls,
tracker playback, cutscenes and NETRICSA runtime adapters remain pending.
