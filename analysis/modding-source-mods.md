# Editable mods and automatic cache

2026-10-27 hardening: ZIP metadata is bounded before `ZipFile` allocation;
JSON nesting is limited to64, and malformed compression/nesting is reported per
mod without discarding valid neighbours. Discovery reuses one private frozen
snapshot for metadata and every campaign/cache choice, including linked inputs.
Content hashes and native validation remain mandatory. Since 2026-11-07, F5 can
apply compatible current-map artwork during custom gameplay; other edits are
picked up on the next session load. See [live reload](live-mod-reload.md). Warm hits retain a bounded,
immutable logical-file snapshot in memory and do not stage files on disk. A cache
miss materializes that same frozen snapshot privately for the compiler; linked
sources follow the same rule. Native consumer validation still runs on every load.
See [audit repairs](pc-port-audit-repairs.md) for limits and test evidence.
See [follow-up repairs](pc-port-followup-repairs.md) for native editor ZIP safety,
unsupported ZIP feature isolation, warm-cache measurements and cancellation.
Previously disabled mods now skip prepared-cache access and compilation during
menu discovery. Their source snapshots still undergo bounded structural checks.
Explicitly enabling a deferred mod runs the existing worker and native admission
before activation; see [the mod browser](mod-browser.md).

The archive extension is now `.gro` (formerly `.ssm`). Existing `.ssm` files
remain readable and can be renamed directly: both contain the same editable ZIP
with root `mod.json` (`ssa.mod`). New editor saves and examples use `.gro`.
This does not make unrelated Serious Engine `.gro` archives compatible.

Dependency packages use the same GRO source format. **Package Dependencies and
Overrides** edits their local declarations, while **New/Edit Build Profile**
selects packages, a campaign and explicit override winners. Save Mod Archive
supports flat dependency folders and source import restores these drafts without
requiring other packages. That authoring check is not runtime admission: validate
and play the build profile to resolve dependencies and compile the full campaign.
See [package resolution](modding-package-resolution.md).

The shared `.gro` archive/root `ssa.mod` manifest is intended for **all mods**:
replacement content, additional content and combinations of both. Graphics,
campaign and other authoring workflows are uses of this one format. See the
[unified scope and current implementation boundary](modding-formats.md).
The cache and validation workflow applies across those uses as their runtime
adapters are implemented.

Original graphics mods use this same cache and editable archive workflow.
Original soundtrack replacements now also use root `soundtrack` mappings to
registered XM definitions. A source can combine these with graphics and campaigns;
see [the current implementation contract](modding-implementation.md).
The new `graphics` mapping supplies indexed PNG replacements for original
sprites, skies, menu artwork and walls. Image bytes and compiler changes enter
the existing source identity; invalid images never use a stale prepared package.
See [original graphics](modding-original-graphics.md) for importing and editing.

Implemented 2026-10-25. The shared editable format is **`.gro`**, an ordinary
ZIP containing root **`mod.json`** (`ssa.mod`) and the authoring files. JSON
definitions keep `.json`; no ZIP is renamed to JSON. `.gro` does not contain
the immutable legacy `authoring-index.json`, so direct editor saves stay valid.
SLADE's Open Mod File and Save Mod Archive use this format. Existing entries,
indexed graphics and embedded maps can be edited and saved directly. Structural
commands such as creating assets, refreshing resources and migrating palettes
still operate on mod folders; Import Mod ZIP restores an archive into a folder.
**Import Original Assets** supports both saved `.gro` files and folders directly.
It preserves existing edits, offers references or replacement targets, and stages
validation before atomic archive publication or recoverable folder changes. The
single **New Mod** command offers basic-workspace and original-replacement templates.
Editable map sources are plain UTF-8 `maps/<name>.udmf` files. Generated editor
resources are loose `resources/PLAYPAL`, `resources/flats/*.png` and
`resources/textures/*.png` files. SLADE presents them through an in-memory resource
view; it does not write another archive inside the mod. New/exported `.gro` files
use this flat layout. Legacy map/resource ZIPs remain readable and export migrates
them automatically. The explicit backend `flatten` command upgrades a saved mod
with optional backup, source recheck and atomic publication. Runtime compilation
and native consumer validation are unchanged; cache keys refresh when source
paths change, while identical compiled content retains its progression identity.

For normal game menus, install sources in `mods` beside the launcher. Startup
prepares a catalogue under the animated grid, Options > Mods controls activation,
and Single Player > Custom campaigns provides campaign/level selection. See
[main-game mod loading](mod-browser.md). Restart after changing installed source;
the explicit CLI below prepares source each time it is launched.

```powershell
.\play-native.cmd --mod "C:\Mods\Example.gro"
.\play-native.cmd --mod "C:\Mods\Example"
.\play-native.cmd --mod "C:\Mods\linked.profile.json"
# Fresh temporary test session, reusing the same prepared cache:
.\play-mod.cmd "C:\Mods\Example.gro"
```

A sole campaign is selected automatically. With several, use
`--mod-campaign package:campaign/name` (shortcut: `--campaign-id`). Source wall
mods select level 0 for Egypt or 6 for Rome; `--level` can select another level
in that family. Legacy indexed `.ssaproj` source and `.ssamod` runtime files
remain supported; runtime v1/v2 validation and checkpoint identity are unchanged.
Original wall/graphics replacements and campaigns use the same `.gro` source
format. Their current runtime consumers remain separate, so mixed campaign plus
original-asset replacements in one package still need implementation. The
[graphics guide](modding-original-graphics.md) documents that adapter. Legacy
texture sources prepare through the graphics compiler; old compiled texture
consumers remain readable. Graphics mods can
target either original chapter; `--level` selects the test level. These remain
validated consumers, not arbitrary runtime asset registries.

## Cache ownership and refresh

Default Windows location:

```text
%LOCALAPPDATA%\SeriousSamAdvance\Cache\Mods\<mod-id>\<content-key>\
  content.bin
  cache.json
  prepare.lock
```

`--cache-dir` overrides the root for both launch paths. Cache is separate from
source, ROM, saves and normal profiles; a cache inside its source is rejected.
Microsoft Store Python may redirect AppData under its package's `LocalCache`;
the loader resolves the actual file path before handing it to the native game.
It is disposable: missing content is prepared on the next load. New native and
Play Mod preparations use an owned `.prepared-v2` namespace with process-lifetime
reader/compiler leases. Eligible inactive generations are cleaned on later
preparation (2 GiB, 128 generations, 30 days; 60-second fresh grace). Active or
unverifiable leases and unknown contents override those targets. Older unmanaged
cache folders remain untouched. See [cleanup ownership and limits](modding-implementation.md#automatic-cache-cleanup).
Do not use a private managed `content.bin` path after its launching reader exits;
launch the editable source again to acquire a new lease.

Every launch/load snapshots bounded source files and hashes their logical names
and bytes with SHA256. Linked profiles include all selected packages, not just
the root mod. The key also binds the selected campaign, bundled compiler code
and pinned original ROM. Timestamps are not used: changing bytes while keeping
the same timestamp still invalidates the cache. Repacking an identical `.gro`
or switching between equivalent archive/folder sources reuses prepared content.
ZIP directory metadata is validated but does not contribute to the content key.

Each hit checks the prepared file's size/hash and cache metadata. Missing or
corrupt data is rebuilt. A changed source is compiled under a new key; invalid
source changes produce an error and **never launch a previous cached build**.
Concurrent preparations use a per-key OS file lock; files are published with
atomic replacement. The runtime still performs all native package/consumer
validation before admitting content. Cache hashes never bypass that validation.

Save SLADE buffers first. F5 recompiles saved custom-campaign sources and applies
only compatible current-map artwork; incompatible edits require a session restart.
The game keeps the source locator, campaign choice and native reader lease.
Per-asset incremental stages reuse compiled maps, material images,
authored image decoding, graphics layouts, sprite frames, presentation images
and audio parsing; see [the implementation contract](modding-implementation.md#per-asset-incremental-compilation).
There is no filesystem watcher, F9 integration or live geometry reload yet.
Changed packages are reassembled and always pass native admission.

## Implementation and checks

The Windows frontend invokes its bundled `mod-tools/source_mod.py` through an
argument vector, without a shell. Python 3.10+ must be installed; `SSA_PYTHON`
can select its executable. Only game-owned compiler code runs; mod files are
data. The cache holds flat runtime v2 bytes internally in `content.bin`; users
do not need to create or manage a second distribution format. Native loading
keeps normal profiles disabled. `play-mod.cmd` additionally uses a fresh private
working directory and temporary campaign checkpoints, removed after exit.

Coverage includes content edits with preserved timestamps, equivalent sources,
linked dependency/compiler changes, concurrent requests, missing/corrupt cache,
invalid edits, archive path rejection, real SLADE open/map-save/archive-save/
reopen, and Windows game launches for campaigns and both original wall families.
See [runtime evidence](modding-source-validation.json) and
[editor evidence](modding-source-editor-validation.json).

## GRO extension migration (2026-10-26)

`.gro` is now the default extension in game scanning, direct `--mod` loading,
SLADE open/save/import dialogs, archive format filters, generators and examples.
`.ssm` remains a readable/editable compatibility alias and `.ssaproj` keeps its
legacy checksum-index checks. No manifest/schema or native consumer changes.
A renamed archive has the same logical source/cache identity; uppercase `.GRO`
and validated directory entries are accepted. Unrelated ZIP/GRO content is not
admitted without the existing source and native validators.

The three installed packs were renamed, and their embedded readmes now say GRO.
Every other archive entry, including `mod.json`, maps and assets, was preserved.
Both playable packs compile to byte-identical runtime packages before/after the
rename/readme update, so campaign progress identity and mod IDs remain stable.
Documentation changes can cause a one-time cache preparation, as usual.

Validation:144 Python toolkit tests, native SLADE open/edit/save/reopen/import,
and1,704 Windows mod-browser checks passed. See `gro-migration-validation.json`.
