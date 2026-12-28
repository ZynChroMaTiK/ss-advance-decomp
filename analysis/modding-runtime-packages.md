# Runtime mod packages

Current arena extension (2026-11-08): flat v2 kind `arena` contains one selected
map's four compiled files and the runtime manifest. **Export Arena Mod** and
`export-arena` support saved folders/GRO; explicit Host/Join uses `--arena-mod`.
ROM/payload/capability checks and full native arena admission remain mandatory.
Native catalogue discovery is available; multiplayer arena selection/launch
controls are still pending. See [discovery](arena-discovery.md) and the
[arena delivery contract](arena-runtime-packages.md).

The user-facing source format is one editable `.gro` for additions, replacements
and combinations of content; see the [unified format design](modding-formats.md).
The runtime kinds described here are internal validated consumers. Their current
separation is an implementation boundary: combined campaign/original-replacement
content still needs support, and must remain in the same source format when added.

## Current development workflow (2026-10-25)

Original-graphics replacements also use v2: kind `graphics`, exact capability
`original-graphics-v1`, with `content/graphics.bin` and `content/preview.json`.
They cover walls, original sprites, skies and presentation graphics; see the
[graphics contract](modding-original-graphics.md). Version 1 does not admit this
kind. Existing campaign and wall package compatibility remains unchanged.
Since 2026-10-26, loading or exporting a legacy texture **source** also creates
this graphics kind. Native `textures` v1/v2 decoding remains for existing compiled
packages; new `.gro` authoring uses the single `graphics` manifest mapping.

Use **Save Mod Archive** for the shared editable `.gro`, or work in a source
folder. The game loads either with `--mod`, prepares saved changes automatically
and reuses a content-addressed cache. Linked profile JSON is also accepted.
See [editable mods and cache invalidation](modding-source-mods.md) for commands,
cache location, compatibility and editor limitations. `play-mod.cmd` uses the
same persistent cache while keeping its test working directory and checkpoints
temporary. A failed preparation never launches an old cached mod.

The flat runtime v2 representation below is now internal prepared data in
`content.bin`, and remains available through the legacy command-line export
tool. Users do not need separate source/runtime packages. Existing v1/v2
`.ssamod` files remain readable with unchanged consumer validation and identity.
There is no nested runtime ZIP on disk. Source map/resource ZIPs remain SLADE
containers that the editor handles directly.

Typical internal/legacy runtime contents:

```text
MyCampaign.ssamod
  mod.json
  content/campaign.bin
  content/campaign.json
  content/maps/000/map.wod
  content/maps/000/preview.json
  content/maps/000/scene.bin
  content/maps/001/...
```

Linked campaigns also carry `content/content.lock.json` and
`content/resolution.bin`. Wall packages contain `content/overrides.bin` and
`content/preview.json`. Version 2 retains the ten manifest fields below, with
`version: 2` and `payload: "content/"`. Only these exact consumer paths are
admitted; 53 regular STORED files is the maximum (16 linked maps plus metadata).
The archive restrictions and package/consumer size limits below still apply.

`payloadSha256` hashes `SSAFILE2` followed by records sorted by full ASCII path.
Each record contains its path zero-padded to64 bytes, unsigned little-endian
32-bit byte length, and SHA256 of its file contents. `mod.json` is excluded.
Version 2 package identity hashes `SSAMOD02`, the manifest SHA256 and that
logical-file hash. ZIP order/timestamps/permissions do not change identity.
Renaming files, changing bytes or manifest metadata does. Version 1 checkpoints
are not migrated into the new version's namespace.

The native adapter temporarily assembles canonical consumer buffers **in memory**
and invokes all existing map, campaign, palette, sprite, portal and wall checks.
It never extracts files or bypasses consumer admission. Every file must be
consumed exactly once; missing, duplicate, unknown and nested-archive paths fail.
Loading remains atomic. Source folders are compiled through the preparation
layer; they are not passed to consumers as unchecked runtime files.

Recommended next steps, in order:

1. **Test Mod / F9 in SLADE:** save all modified entries, run this same pipeline,
   and remember game/ROM paths and the selected campaign per workspace.
2. **Playable New Mod template:** create a valid map, start, exit and campaign
   together, so a new mod runs immediately without filling JSON references.
3. **Clickable build errors:** select the offending map element or definition
   field in the editor; keep a persistent build panel rather than modal output.
4. **Incremental compilation and restart:** rebuild only changed assets/maps,
   then restart the test map. Add atomic texture reload later; avoid mutating
   live geometry or weakening validation for faster iteration.

These four editor features are recommendations, not implemented claims.

Fence extension: map-preview/3 requires `masked-portals-v1`, independently of
`static-sprites-v1`. Both capabilities must match admitted nested content.

Static sprite extension: campaign packages containing map-preview/2 require
`static-sprites-v1` in addition to the three campaign capabilities. The loader
requires an exact match between that declaration and nested map content. See
[static sprites](modding-static-sprites.md) for current authoring/runtime limits.

Legacy runtime delivery (2026-10-24): the CLI exporter produces `.ssamod` files,
and the native game's **`--mod`** option loads them through a versioned manifest
and the existing validated consumers. Supported content is currently:

- Static custom campaigns with linear exits and map-entry checkpoints, compiled
  from one mod or a resolved build profile, including bounded static sprite
  objects with optional cylindrical movement collision and [masked portal
  fences](modding-masked-portals.md).
- Original Egypt or Rome wall replacements, using one original palette and the
  original dimensions, in an isolated single-level session.

This is runtime delivery profile 2, with profile 1 compatibility. It does not freeze the broader draft mod
contract or implement arbitrary asset registries at runtime. Campaign and original
graphics consumers remain separate; custom campaign gameplay, XM, presentation
and NETRICSA adapters are documented in their later consumer contracts. Arbitrary
runtime package stacking remains future work. The [main-game mod browser](mod-browser.md)
now discovers sources at startup, toggles mods and selects unlocked custom levels.
Source-package dependencies and override conflicts resolve
at build time with the existing campaign linker.

## Legacy runtime export commands

These developer commands remain for compatibility and validation. The normal
editor/game workflow now uses `.gro` or a folder directly, as described above.
Export never changes the original ROM.

```powershell
# Standalone campaign mod
python editors/slade-ssa/backend/ssa_tool.py export-mod build/mycampaign --campaign-id mycampaign:campaign/main --output build/mycampaign.ssamod

# Resolve selected source packages before export
python editors/slade-ssa/backend/ssa_tool.py export-mod build/ssa-link.profile.json --output build/linked.ssamod

# Original-wall mod, after painting
python editors/slade-ssa/backend/ssa_tool.py export-mod build/mytextures --rom orig/SSA.gba --output build/mytextures.ssamod

# Play a custom campaign; resume uses separate content-bound checkpoints
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --mod build/linked.ssamod

# Preview Egypt replacements on original level 0
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --mod build/mytextures.ssamod --level 0
```

Campaign mods accept `--campaign-save-dir` and `--campaign-new`; they choose their
own entry map and reject `--level`. The default checkpoint directory remains
`campaign-checkpoints`. Texture mods require an explicit matching original level
(Egypt 0..5, Rome 6..11), reject campaign checkpoint options, and end on Escape,
death or level completion. Both disable original saves, scores and preferences.
`--mod` is exclusive with legacy preview options, original story/startup tests,
explicit original save paths and arenas. Multiple `--mod` arguments fail.

Legacy `--map-preview`, `--campaign-preview` and `--texture-overrides` remain
available. Their previous container formats and checkpoint identities do not
change. There is no automatic migration between legacy and `.ssamod` checkpoints.

## Legacy version 1 package contract

A runtime `.ssamod` is a ZIP with exactly two regular files: `mod.json` and
`content.zip`. Either entry order is admitted; local and central directory order
must agree. No extraction occurs. Profile 1 uses **STORED** entries only and
rejects encryption, data descriptors, ZIP64, directory entries, links, duplicate
or unknown paths, extra fields, comments, mismatched headers and trailing bytes.
Allowed timestamps and regular-file permissions are not content identity.

The total package limit is 65 MiB, the manifest limit 4 KiB, and the content limit
64 MiB for campaigns or 8 MiB for texture replacements. Inner ZIPs retain the
stricter canonical layouts of their respective consumers. Their raw bytes are
payload data for this outer format; repacking an inner ZIP changes the package
identity even if its decoded geometry is identical.

`mod.json` uses the distinct `ssa.runtime-mod` format; authoring `ssa.mod`
manifests cannot be renamed and loaded as runtime packages. All ten fields are
required, with no unknown or duplicate fields:

```json
{
  "format": "ssa.runtime-mod",
  "version": 1,
  "id": "mycampaign",
  "release": "0.1.0",
  "title": "My campaign",
  "kind": "campaign",
  "requiredCapabilities": ["indexed-world-v1", "static-maps-v1", "linear-campaign-v1"],
  "baseRomSha256": "f3eafb3cb3a7e19d4a0daad87a6d60e9250b2a4e1075779aca8af1b1e3981258",
  "payload": "content.zip",
  "payloadSha256": "<64 hexadecimal digits computed from content.zip>"
}
```

The displayed hash placeholder must be replaced by the exporter; it is not valid
input. The published schema is
[runtime-mod.schema.json](../editors/slade-ssa/schemas/runtime-mod.schema.json).
IDs are 1..48 lowercase ASCII letters/digits/underscore/hyphen, start with a
letter and cannot be `base`. Releases are exact `major.minor.patch` with one to
six digits per component and no leading zeros. Titles are 1..127 printable ASCII
characters. The version token is the integer spelling `1`, not a float/exponent.
JSON whitespace, field order and printable-ASCII escapes are accepted; BOM,
non-ASCII/control strings, malformed escapes and non-finite numbers are rejected.

The engine-owned capability combinations are exact sets (order is irrelevant):

| Kind | Required capabilities | Payload |
| --- | --- | --- |
| `campaign` | `indexed-world-v1`, `static-maps-v1`, `linear-campaign-v1`; also `static-sprites-v1` iff used | Existing campaign preview v1 or linked v2 ZIP |
| `textures` | `original-walls-v1` | Existing original-wall override ZIP v1 |

Missing, duplicate, extra or unknown capabilities fail admission. Declarations
cannot grant features or bypass payload validation. The engine verifies the full
pinned 8 MiB ROM SHA256, outer CRCs and payload SHA256, then independently checks
all maps/routes/palettes or original wall descriptors/mips using the existing
consumer. Hashes are integrity checks, not authenticity signatures.

## Legacy version 1 identity and shared ownership rules

The package identity is SHA256 of exactly 72 bytes:

1. Eight ASCII bytes `SSAMOD01`.
2. SHA256 of the exact `mod.json` bytes (32 bytes).
3. SHA256 of the exact `content.zip` bytes (32 bytes).

Outer ZIP order, timestamps and permissions do not affect identity. Manifest
formatting, ID, title, release, capabilities, ROM pin or payload changes do.
Linked payloads retain their content lock, binding resolved package releases and
override choices. Direct campaign packages bind their compiled output and outer
metadata, without claiming unused authoring notes as runtime inputs.

For campaigns this identity replaces the nested preview's identity before any
checkpoint is read. Editing the release or any bound content starts a separate
checkpoint namespace. Repacking only the outer container resumes the same one.
Checkpoint validation, exclusive locks and atomic writes are unchanged.

`SsaRuntimeMod` owns its validated consumer storage; it does not retain the input
ZIP buffer. Loading is atomic on failure and rejects replacement of a live
package. The frontend transfers ownership of the selected consumer before its
first frame, zeroes the source ownership and frees it through the existing
teardown. No recovered gameplay routine or arena protocol changes.

## Verification

Version 2 follow-up (2026-10-25): the Windows Release build,105 authoring tests,
native SLADE campaign/texture export bridges and all16 focused native checks
pass. Runtime tests cover56 malformed packages, the53-entry/16-map maximum,
legacy v1 campaigns and both wall families, metadata-independent checkpoints,
and five real compile-and-play launches (folder, packed source, linked profile,
Egypt walls and Rome walls). Fences and static sprites pass in Software,
Original and Vulkan. All three consumers also pass ASan+UBSan with leak detection
and malformed-header/truncation checks. The loader compiles with strict GCC C11
warnings as errors. See `modding-workflow-validation.json` and the updated
runtime-package report. This does not claim a manual editor session or an
original campaign playthrough.

`python scripts/test-runtime-mod.py` exports linked campaigns and both wall
families, verifies native admission/ownership/identity, walks a custom campaign,
resumes after repacking and checks release isolation. It exercises JSON/capability,
hash, archive and inner-consumer rejection, valid escaped/reordered JSON, CLI mode
constraints and original profile-file sentinels. It records actual results in
`modding-runtime-package-validation.json`; it performs no original campaign
playthrough.

The editor suite also exercises deterministic exports, source/output guards,
failed-export preservation and the real SLADE runtime-export command bridge.
Manual editing and release distribution are not claimed by these automated tests.

The implementation pass built the Windows game and SLADE variant, passed 92
authoring tests, native SLADE campaign/texture export bridges, all 16 focused
native regressions, and the runtime end-to-end suite with 46 malformed packages.
The native loader also compiles under GCC C11 with
`-Wall -Wextra -Wpedantic -Werror`. No third-party JSON Schema validator was used;
schema shape is supplemented by the exporter and native admission tests.
Legacy campaign checkpoint tests and both original texture-preview suites also
passed after the frontend integration, including the three renderer backends.

Generated local examples are `build/ssa-linked-campaign.ssamod`,
`build/ssa-egypt-textures.ssamod` and `build/ssa-rome-textures.ssamod`.
The texture examples replace one wall each with generated checkerboard artwork.
