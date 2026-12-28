# PC port and modding follow-up audit

Date: 2026-10-27. Read-only review of production code after the earlier
[repairs](pc-port-audit-repairs.md) and
[Vulkan reflection work](vulkan-reflection-composition.md).
Only this report, its evidence and a temporary-fixture audit script were added.
The working tree already contains extensive unrelated development changes.

## Findings and repair order

### F1 — P1: native editor Save can report success after a failed write

**Code-confirmed; disk-full/failure injection not performed.** Direct editing
and saving a `.gro` uses SLADE's native ZIP writer, not the Python atomic writer.
`tools/slade-ssa/src/Archive/Formats/ZipArchive.cpp:270` opens the destination
directly. Calls to `PutNextEntry`, `Write` and `CopyEntry` are unchecked; entries
become unmodified before `zip.Close()` and `out.Close()`, whose results are also
ignored. The function returns true at line 382 and `Archive::save` clears the
archive's dirty flag at `tools/slade-ssa/src/Archive/Archive.cpp:705`.

A write failure after the output opens can therefore leave an incomplete archive
while the UI treats the edits as saved. Normal overwrite saves make a `.bak` by
default, which mitigates loss of the previous version, but that copy's result is
also ignored; Save As writes directly and new unsaved edits are not in the backup.
This finding concerns native archive Save, not the repaired Python authoring
transactions or import/export publication.

**Repair first:** write to a sibling temporary file; check every write, copy,
flush and close; reopen/validate the completed archive; atomically replace the
destination; only then update entry state and the backing copy. Retain dirty
state and the prior archive on any failure. Add fault-injection cases for entry
write, central-directory close, backup and final replacement, including Save As.
Maintain the fix in the tracked SLADE patch/overlay, not only its local checkout.

### F2 — P2: unsupported ZIP features still abort the entire mod catalogue

**Reproduced**, with a valid campaign alongside each 116-byte malformed archive:

| ZIP feature | Escaped exception |
| --- | --- |
| Flag bit 5 | `NotImplementedError: compressed patched data (flag bit 5)` |
| Flag bit 6 | `NotImplementedError: strong encryption (flag bit 6)` |
| Required version 9.9 | `NotImplementedError: zip file version 9.9` |

`editors/slade-ssa/backend/bounded_zip.py:47` normalizes BadZipFile, DEFLATE and
EOF errors, but not unsupported-feature errors. `package_resolver.py:93` checks
compression and encryption bit 0, leaving these cases to `zipfile`.
`mod_browser.py:61` does not catch their exception, so no catalogue is returned.
`platform/win32/game_mod_browser.inc:194` then clears the whole catalogue and
shows a generic failure. This is a local availability failure triggered by an
installed mod, not demonstrated native memory corruption or code execution.

**Repair:** explicitly admit supported ZIP flags/versions and normalize expected
archive-feature failures at the shared ZIP boundary. Preserve per-mod isolation.
Do not hide arbitrary programming errors behind a blanket exception catch.
Cover direct preparation, import and mixed valid/invalid discovery. Reproduce:

```powershell
python scripts/audit-pc-followup.py --output build/followup-probes.json
```

### F3 — P2: direct editor archive opening lacks the compiler's resource bounds

**Code-confirmed; no exhaustion attack run against the editor.**
`editors/slade-ssa/overlay/src/MainEditor/SSA/SSAIntegration.cpp:230` opens `.gro`
directly through ArchiveManager; it does not invoke the bounded Python reader.
`tools/slade-ssa/src/Archive/Formats/ZipArchive.cpp:91` copies the container to a
temporary file and iterates all entries without an aggregate expanded-byte or
entry-count limit. The native limit is a configurable **512 MiB per entry**
(`ArchiveEntry.cpp:51`), substantially above the source compiler's limits. Even
with the default lazy-retention setting, opening decompresses each entry for type
detection. Many small entries or highly compressed entries can thus consume
unbounded aggregate work and metadata; peak payload memory is not necessarily
the entire expanded archive when lazy retention is enabled.

The initial read at line 158 and lazy read at line 453 also do not check the
stream result/actual byte count before importing the buffer. A later compiler
rejection does not protect the editor while opening or inspecting that archive.

**Repair:** add bounded native ZIP admission before copying/allocating and an
incremental expansion budget during reads. Use explicit profiles for editable
mods and nested resources; reject unsupported flags and truncated/CRC-failed
entries, and repeat checks on lazy reload. Keep opening incomplete drafts
possible: structural safety need not require a playable campaign. Test 4097-entry
and oversized-expansion fixtures, bad CRC/truncation, metadata bounds and nested
resources without intentionally exhausting the machine.

### F4 — P2 performance: warm-cache mod loading still performs thousands of writes

**Measured on the installed packs, using a separate audit cache.** Unprofiled
cache-hit preparation, without native loading or a game launch:

| Mod | Files staged | Logical bytes | Staging | Whole preparation |
| --- | ---: | ---: | ---: | ---: |
| Heritage 0.11.1 | 3,581 | 7,398,631 | 6.18 s | 8.61 s |
| Asterion Signal | 244 | 9,706,600 | 0.45 s | 1.11 s |

`source_mod.py:94` stages all files before calculating the key and checking the
cache. `package_resolver.py:101` writes each file atomically to a private temporary
directory. A separate profiled run attributes most staging cost to those writes
and Windows path resolution; its 30.06 s total includes profiling/filesystem
variation and is **not** the unprofiled latency above.

Additionally, `mod_browser.py:28` prepares every installed source. Native
`browser_parse` validates all packages before `browser_preferences` applies saved
enable flags (`game_mod_browser.inc:195`). Disabled mods therefore still cost
startup time; their incremental cost was established by code, not a separate
disabled-mod timing experiment.

**Repair:** keep one bounded immutable logical-file snapshot in memory, calculate
the same full-content key and validate metadata through an entry-view interface.
Materialize files only on compilation misses or for adapters that require paths.
Never replace content hashing with mtime-only reuse or reuse stale data after an
error. Then consider metadata-only discovery for disabled sources with background
preparation on enable. Native admission remains mandatory before use. Preserve
the unified `.gro` format, source-change invalidation and atomic cache publication.

### F5 — P2 performance: Vulkan still synchronizes large CPU readbacks

**Existing measured bottleneck confirmed in current code; not a regression.**
`platform/win32/vulkan_renderer.c:427` copies main color/auxiliary attachments to
host-visible memory and line 436 waits for the fence. The recent reflection
compute path reduces traffic but leaves CPU mask/height grouping and final
presentation dependencies. The fast reflection branch is disabled whenever
Godrays is enabled (`src/pc_scene.c:463`), even in a view with no visible shaft.

The preceding alternating-order 1920x1080 benchmark remains the relevant baseline:
43.790 MiB/frame scene readback plus 16.389 MiB/frame scene upload with accelerated
reflections. That is about 2.57 GiB/s of readback at 60 FPS, before other traffic.
Those timings were not rebenchmarked during this audit; the current Vulkan parity
and validation suite was rerun successfully.

**Repair after F1–F4:** make main attachments, reflection masks and postprocessing
GPU-resident, then port godray composition or introduce a proven no-visible-ray
fast path. Keep the CPU/GBA adapters and explicit fallback contract. Do not remove
fences while CPU consumers still read the buffers. Compare visual parity and
alternating-order frame-time/traffic measurements, not FPS alone.

## Additional reliability and maintenance work

* Native validation cancellation is only checked between packages
  (`game_mod_browser.inc:114`); close waits indefinitely for the worker at line
  200. The five-minute timeout covers Python, not native decoding. Add cooperative
  cancellation/budgets at map and track boundaries and test cancellation during
  native validation. No infinite decoder hang was reproduced.
* `campaign_preview.c:89` owns a full payload copy, validates each map and fully
  loads/scans XM tracks before freeing validation objects. The flat runtime
  adapter reconstructs nested archives for legacy consumers. A shared immutable
  entry-view interface would reduce copies and simplify validation reuse without
  weakening consumer checks. Profile this separately before claiming a gain.
* Consolidate supported capabilities, size profiles and archive errors into one
  documented contract consumed by editor/compiler/runtime tests. Keep separate
  native validation; a shared declaration is not permission to trust Python.
* Add bounded archive/PNG/XM/scene mutation tests and native sanitizer jobs.
  Existing deterministic suites do not replace coverage-guided fuzzing.

## Validation and scope

Fresh results are recorded in
[pc-port-followup-audit-validation.json](pc-port-followup-audit-validation.json).

* 19 Python tests passed: input limits (3), source/cache (10), mod browser (6).
* UDP admission, transport and 1/4/16-player arena tests passed, including pending
  handshake pressure, forged/expired READY, loss, ordering and desynchronization.
* Vulkan passed 8,842,776 checks / 34 draws / 18 sprite-order cases, with zero
  validation errors on the RTX 4060 Laptop GPU. Accelerated reflection parity and
  fallback cases passed. General Vulkan/software comparisons retain their
  recorded small rasterization differences; this is not universal pixel identity.
* The vendored libxmp 4.7.4 revision was checked against the
  [official tag](https://github.com/libxmp/libxmp/tree/libxmp-4.7.4), which resolves
  to `5d4f6aa2c7dcdf8e9cd8129fe579d45b36a302da`. This is provenance verification,
  not a complete dependency vulnerability assessment.
* ROM and installed Heritage/Asterion SHA-256 hashes match the preceding repair
  report. Production files, editor/game executables, installed mods and normal
  saves were not edited. Temporary attack fixtures were removed automatically.

This pass does not establish absence of security defects. No full campaign
playthrough, hostile editor memory-exhaustion run, disk-failure injection, complete
dependency CVE review or Internet multiplayer penetration test was performed.
