# Campaign package resolution

Delivery update: [Export Runtime Mod](modding-runtime-packages.md) now compiles
this same build profile into a `.ssamod` for the native `--mod` loader. Resolution
still happens at build time. The legacy linked-preview workflow below remains.

Implemented 2026-10-24. **SSA > Link Campaign Profile** resolves selected source
packages and compiles their custom static campaign into a playable ZIP. It
supports exact dependencies, declared whole-asset replacements and explicit
conflict selection. This is build-time resolution for the existing preview
runtime, not general `.ssamod` loading, a package downloader or ROM replacement.

## Workflow

Keep source projects separate. Create/save their assets, then use **SSA > Package
Dependencies and Overrides** for exact dependencies, required capabilities and
declared custom replacements. Its local checks do not resolve external packages.
Use **New Build Profile / Edit Build Profile** to choose saved sources, a campaign
and explicit conflict winners. Scan lists declarations; Validate compiles the
complete linked campaign. Save all source maps and entries before linking.
The corresponding profile JSON is still available for text editing, for example:

```json
{
  "format": "ssa.build-profile",
  "version": 1,
  "packages": ["patch", "campaign"],
  "campaign": "campaign:campaign/main",
  "overrides": {}
}
```

Package paths are explicit local directories or `.gro` sources (legacy `.ssm`
and indexed `.ssaproj` ZIPs remain readable), relative
to the profile file (absolute paths are also allowed). They are local build
inputs, never filenames searched by the game. Keep the profile outside every
selected source package. Without needing an open project, choose
**Link Campaign Profile**, select this JSON, and write the output ZIP outside
all source projects. The CLI equivalents are:

```powershell
python editors/slade-ssa/backend/ssa_tool.py resolve-profile build/demo.profile.json
python editors/slade-ssa/backend/ssa_tool.py link-campaign build/demo.profile.json --output build/linked.zip
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --campaign-preview build/linked.zip
```

`resolve-profile` performs compilation/admission too and prints the lock without
writing an output package. `link-campaign` publishes a single ZIP atomically
only after the complete build succeeds. Source inputs are never modified.

Standalone Validate Project retains its self-contained validation rules. Once a
manifest declares dependencies/capabilities/custom-asset overrides, use profile
validation and compilation. **Save Mod Archive** exports flat dependency folders
as ordinary editable GRO drafts, and source import reopens them without resolving
dependencies. This path checks local declarations and definition shapes only;
it reports `dependency-authoring-draft` and never sets `runtimeReady` true. Flatten
legacy nested resources before adding declarations. Directly editing an existing
GRO also preserves its source assets. The profile editor binds reviewed package
contents and rejects source changes at Save; reopen after external profile edits.
See [declaration validation](declaration-editor-validation.json) and
[profile validation](profile-editor-validation.json).

The separate [original-wall preview](modding-texture-overrides.md) now admits
bounded `base:material/egypt/NNN` or `base:material/rome/NNN` overrides in standalone
authoring projects. These declarations are not accepted by this campaign linker.

Run `python scripts/test-package-resolver.py` to generate:

- `build/ssa-linked-campaign.zip`: playable two-map campaign with replacement
  wall artwork from a separate package.
- `build/ssa-link.profile.json`: a working profile using the two source ZIPs.
- `build/ssa-link-campaign.ssaproj` and `build/ssa-link-patch.ssaproj`: indexed
  source examples. These contain generated geometry/artwork, not extracted ROM
  content. The patch has graph declarations and is consumed through the profile.

## Dependency and override contract

A source package retains `ssa.mod` version 1 and an owned namespaced asset
registry. Its `release` is an exact numeric `major.minor.patch`, without leading
zeros, suffixes, wildcards or ranges; each component has at most six digits.
Dependencies use an exact package ID and release:

```json
"dependencies": [{"id": "campaign", "release": "0.1.0"}],
"requiredCapabilities": ["indexed-world-v1"],
"overrides": {"campaign:material/wall": "patch:material/wall"}
```

The profile selects exactly one release per package ID. Missing packages,
version mismatches, duplicate/self dependencies and cycles fail. Dependencies
are emitted before dependents. Depth-first ordering uses the profile's package
list to order both roots and dependency siblings; filesystem enumeration is
never a tie-breaker. Asset references may reach the owner or its transitive
dependencies only. Selecting a package does not implicitly declare a dependency
for another package.

Replacement IDs must be owned by the declaring package, and targets must exist
in its dependency closure (or the same package). Target and replacement types
must match. No target may also be a declared replacement: cycles and implicit
replacement chains are rejected, including unselected chains. Resolve references
once. Multiple declared replacements for a target require an explicit profile
winner, for example:

```json
"overrides": {"campaign:material/wall": "patch:material/wall"}
```

A winner must be one of the declarations; profile ordering never silently wins
a conflict. All definitions retain their owning package for payload resolution,
including after replacement. Two packages can both contain `images/wall.png`;
a missing replacement image cannot fall back to the original package's file.
The linked compiler validates references, texture aliases, palettes, geometry
and consumer constraints after selecting replacements.

Supported source definition kinds are `palette`, `material`, `family`, `map`
and `campaign`, bounded by the existing static-map/linear-campaign rules.
Capabilities are `indexed-world-v1`, `static-maps-v1`, `linear-campaign-v1`.
Unsupported capabilities or registered definition kinds fail explicitly. World
materials must still be opaque indexed images; every map uses one family and
the same shared world palette. This does not expand the earlier preview's base
HUD/weapon palette behavior. Base ROM IDs and overrides are rejected until the
ROM provider and original-consumer compatibility checks exist.

Schemas are provided in `editors/slade-ssa/schemas/` and copied beside the editor
backend: `build-profile.schema.json`, `link-source-manifest.schema.json` and
`content-lock.schema.json`. They describe JSON shape; graph, path ownership,
image compatibility and geometry constraints additionally require the linker.
The existing asset schemas remain bounded editor drafts, not frozen full v1
runtime schemas.

## Limits and source containers

At most 16 source packages, 4,096 files per package, 32 MiB per source file and
256 MiB combined uncompressed source bytes. Generated resources/schemas still
count toward input budgets, although they do not enter runtime identity.
The build uses temporary owned snapshots and an internal merged registry;
ordinary project validation does not permit foreign namespaces.

Directories and indexed source ZIPs resolve the same logical bytes. Source ZIPs
admit STORED and DEFLATE entries, verify the complete `authoring-index.json` file
set and hashes, and reject encryption, traversal, case-fold aliases, links,
directory entries, unsupported compression and oversized expansion. Directory
links/reparse points and incomplete transaction directories are rejected too.
The source archive's order, compression and timestamp metadata are irrelevant
to the linked result. Unregistered notes, generated editor resources and source
ZIP index metadata do not affect the lock. Raw bytes of a registered payload
are significant, including plain `.udmf` source-map bytes (or legacy source-map ZIP bytes).

## Lock and native identity

The linked output is `ssa.campaign-preview` version **2**, retaining the same
compiled map limits, binary campaign records, progression and checkpoint
payload. Version 1 previews remain supported unchanged.

Version 2's canonical stored ZIP entries are `campaign.bin`, `campaign.json`,
`content.lock.json`, `maps/000.zip` through the last map, and `resolution.bin`.
The overall 64 MiB and per-map 8 MiB limits remain; the lock is at most 1 MiB.
`resolution.bin` is exactly eight bytes `SSALINK1` followed by SHA256 of the
exact lock bytes. Runtime ZIP admission still rejects noncanonical entry order,
compression, extras, duplicate entries, comments and trailing data.

The lock records the linker profile, supported ROM SHA-1, requested/resolved
campaign, resolved package order, releases, chosen overrides, source file hashes
and hashes of compiled campaign/map entries (excluding lock/resolution to avoid
self-reference). Source hashes cover each manifest, every registered definition
and all owned payloads of those definitions. JSON is hashed as bytes; editor
fields within a registered definition are conservatively significant. Local
source paths are excluded from the lock.

Canonical lock JSON sorts keys, uses ASCII JSON escaping, compact separators
and one terminal LF. Each compiled entry's runtime identity record is 68 bytes:
its ASCII filename NUL-padded to 32 bytes, u32 little-endian uncompressed length,
and SHA256 of its uncompressed bytes. Concatenate these records in canonical
entry order and hash the result. Include the lock and resolution records.
This makes allowed outer ZIP timestamp/permission changes irrelevant while
binding source releases, override choices and actual compiled data. The existing
checkpoint path uses this identity. Version 1 retains its original whole-ZIP
hash; no silent migration of old checkpoints occurs.

The native loader independently validates every compiled map and the campaign
route/palette. It checks the lock's byte limit and digest, then binds its actual
bytes into identity. The JSON lock is **opaque provenance at runtime**: the game
does not parse it, resolve source dependencies, execute its contents or trust it
as proof of valid gameplay. JSON/graph validation belongs to the build linker.
Hashes detect changes and corruption; they are not signatures or authenticity
claims.

## Validation and next work

The resolver tests cover real texture replacement, deterministic ordering,
missing/incompatible/cyclic dependencies, explicit conflict winners, chain/type
rejection, required dependency declarations, owning-package payloads, palette
mismatch, invalid formats, ZIP traversal/links/case aliases, source index
tampering, duplicate releases, output preservation and directory/archive
equivalence. Native tests exercise linked campaign movement, handoff, checkpoint
identity, malformed lock records and resume after changing outer ZIP metadata.
Changing a package release produces separate progress even with identical maps.

See [recorded results](modding-package-resolution-validation.json) and the
[editor integration results](slade-ssa-validation.json). No original campaign
playthrough or manual editing session is claimed.

The completed pass built the native game and SLADE variant, passed all 78
authoring tests (15 resolver tests), the real SLADE link-command bridge, native
linked campaign playback/resume tests and all 16 focused native regressions.
The unchanged version 1 campaign suite also passed. The modified native loader
compiled under GCC C11 with `-Wall -Wextra -Wpedantic -Werror`. Five malformed
linked bundles were rejected. JSON schema files were parsed and their release
pattern checked; no third-party JSON Schema validator was installed or run.

Next work is the base ROM asset provider and original-consumer replacement
checks, then a general `.ssamod` package adapter. Tracker playback, cutscenes,
NETRICSA, custom actors/collision, scripts and masked walls remain separate
pending runtime adapters.
