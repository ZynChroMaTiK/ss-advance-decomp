# Saved-source arena launch

The 2026-11-08 source-launch milestone advances entry 16 while leaving it partial.
The Windows game can now prepare an explicitly selected arena from a saved source
folder or GRO archive before Host/Join. Runtime arena package registration,
browser discovery and SLADE Compile/Play Arena controls remain pending. The
roadmap remains 16/18 delivered, with co-op still pending.
The later [arena inspector milestone](arena-editor-validation.md) adds arena-aware
validation to six supported asset inspector modules. Arena settings and the
integrated launch workflow remain pending.

## Launching

```powershell
.\play-native.cmd --host 2 --arena-source "C:\Mods\MyArena" --arena-id myarena:map/first
.\play-native.cmd --join 192.168.1.20 --arena-source "C:\Mods\MyArena.gro" --arena-id myarena:map/first
```

The map ID is required and must name a registered `ssa.map`. An optional
`--cache-dir "C:\Mods\Cache"` selects a cache outside the source. Saved folder
and GRO forms with identical logical contents share compiled cache entries.
Existing legacy source archive readers are retained. Unsaved editor state is not
included. Map authors still use the existing arena starts, original pickup/item
pad bindings, geometry/scenery and single-palette contracts.

Peers may mix source launch and `--arena-preview compiled.zip` when their native
content descriptors agree. Each source launch selects one map; the installed
browser does not automatically register or select arenas. Linked build profiles,
dependencies, overrides and root original graphics/music/sound replacement banks
are rejected for this source mode. Ordinary campaign and original replacement
launch modes retain their existing support.

The arena source mode requires Host/Join and cannot combine with `--arena-preview`,
`--mod`, `--arena-mod`, campaign/map previews, original-map selection, installed
mod directories, campaign choices or save-file overrides. `--arena-id` without
`--arena-source` is also rejected. Existing capacity, frag-limit, renderer and
network controls apply after native admission.

## Compilation and lifetime

The launcher invokes the bundled compiler directly with quoted arguments, without
a shell. Existing frozen-source bounds, archive/path checks and pinned-ROM
validation apply. One immutable source snapshot supplies the map choice, input
hashes and compilation. The cache key binds all logical source bytes, compiler,
pinned ROM and explicit arena map ID; arena choices cannot collide with campaign
or replacement cache entries. The compiler emits the same four-member private
preview ZIP as `compile-arena`, not a new public runtime package.

Prepared content uses the existing `.prepared-v2` process/birth leases, root and
per-key locks, atomic payload/index publication and conservative cleanup. The
native reader PID is registered before compilation/use, alongside the compiler
lease. Active or unverifiable leases remain protected. Unleased Python API calls
retain the existing unmanaged layout and warm-cache no-write behavior.

Warm hits verify the cached content hash and kind. Corrupt cache records rebuild;
invalid edited source fails without falling back to older content. Native arena
admission then independently validates the exact resulting bytes before opening
networking, including warm hits with self-consistent forged cache metadata.
Compilation finishes before simulation/network timing begins.

The game owns sealed compiled bytes for its process lifetime. Cancel/rejoin and
subsequent matches use those bytes even if the saved source is changed or removed.
Relaunch to adopt edits. No arena live reload, automatic restart, campaign progress,
profile writes or mid-level saves are introduced.

## Private compiler receipt

The existing `SSASRC01` preparation receipt gains **kind 4, arena-preview**, with
level zero and the same bounded NUL-terminated UTF-16 cache path. This is a private
launcher receipt value, not a `SSA_MOD_*` runtime package kind. Only an explicit
arena-source request accepts it. The ordinary source-mod wrapper continues to
accept only receipt kinds 1..3 and its existing level values. Older readers reject
kind 4. The arena ZIP format, network descriptors and stock protocol are unchanged.

Python callers can use:

```python
source_mod.prepare(source, rom, cache, arena_id="myarena:map/first", lease_pid=reader_pid)
```

The CLI equivalent is `source_mod.py SOURCE --rom ROM --arena-id ID`, with the
existing `--cache-dir`, `--lease-pid` and `--receipt` options. Campaign and arena
choices are mutually exclusive.

## Validation

Run `python scripts/test-custom-arena-source.py`. The gate covers nine Python
source tests, real hidden Host/Join/cancel/rejoin using folder/GRO inputs, removal
of the guest's temporary source after admission, two/four-process 1,000-tick
matches, source/compiled interoperability, warm hits and live-lease cleanup
protection. It checks schedule disagreement, invalid edits without fallback,
forged cached bytes rejected natively, argument conflicts, unchanged sources and
absence of save files. Paths include spaces and Unicode. All three renderers are
used across the process matches. Evidence is in
[custom-arena-source-validation.json](custom-arena-source-validation.json).

These are local UDP automated tests. Existing source, prepared-cache, incremental
cache and browser Python regressions also pass; the symlink-creation case is
skipped where Windows does not permit creating symlinks.
The original replacement native consumer and source/GRO multiplayer launch gate
also pass; see [replacement evidence](multiplayer-content-validation.json).
