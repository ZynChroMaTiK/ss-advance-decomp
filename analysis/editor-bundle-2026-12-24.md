# SLADE backend refresh — 2026-12-24

The generated editor backend was stale because game builds update `mod-tools`,
while the editor bundle was refreshed only during full SLADE packaging. This
caused the prior co-op exporter/distribution check to fail after its native
advancement checks had already passed. That failure remains preserved.

## Change

`package.py --backend-only` now updates backend Python, compressed data and JSON
schemas without the C++ checkout/build or resource repack. Both repository
launchers run it before opening the editor and stop on refresh failure. Normal
full packaging remains supported. The two packaging/launch production files are
the packager and PowerShell launcher. Documentation and focused packaging tests
are added. A separately discovered native self-test defect is also corrected.

Files are compared by bytes; identical files retain their timestamps and caches.
Changed files are replaced individually through a temporary file. Only the
changed Python module's bytecode variants are invalidated, including same-size,
same-second edits. Unknown files remain. Redirected bytecode directories are
rejected. This is per-file atomic replacement, not a transaction across the bundle.

Ten stale files were replaced and the missing `loading_progress.py` was added.
Eight old bytecode files were invalidated. All 66 deployed backend/schema files
match source. Resource archives, config and licenses remain unchanged. Direct
executable launches bypass the repository launcher hook.

The unchanged old executable failed its self-test with both the old and refreshed
bundles. Its test expected seven placement types, while the shipped configuration
already had eight (including trigger marker 104). The test now requires exactly
IDs 1, 2, 3, 100, 101, 102, 103 and 104. Both tracked overlay and generated C++ source
receive only this test correction. The editor was incrementally rebuilt; no game
executable changed. Old/current failure controls and the before executable remain.

## Validation

- Windows packaging tests: four passed, one symlink case skipped; Linux: all five passed.
- Full old/new packaging produces 98 byte-identical files, including the resource ZIP.
- A second refresh updates zero files; all 66 file bytes and timestamps remain exact.
- Existing cache/progress/source/campaign/co-op Python suites: 50 tests, 1 skipped, successful.
- Native editor self-test, integration test and ZIP safety pass in a fresh hidden
  portable copy. Both PNG fixtures retain exact palette indices and mask behavior.
  The first integration run also passed before the self-test-only rebuild.
- The fresh co-op export/distribution replay now passes: 44 observer/campaign,
  inventory baseline, advance, retry and completion cases; 220 cancellations,
  six construction failures, two unsupported destinations, 44 friendly-fire
  lifecycle cases and 176 policy cancellations. Both deployed backend copies
  match source. Existing native predicates and timeouts are unchanged.
- Preservation: all 478 game executables and 524 protected inputs match; all 3,832
  prior sealed files matched before this milestone was appended to `AGENTS.md`.
  The 2,154-file source/report baseline changes only at the intended launcher.
  Prior instructions are backed up and the new seal binds the updated instructions.

## Evidence and scope

See `analysis/editor-bundle-validation.json` and
`build/editor-bundle-2026-12-24/`. The first package comparison diagnostic is
preserved: its bookkeeping omitted newly added files and included intentionally
invalidated bytecode. The corrected inventory separately verifies additions,
replacements and invalidations; resource equivalence had already passed.

An overly broad initial backup included a large historical self-test tree and was
interrupted before source/deployed edits. It is retained. The replacement scoped
backup verifies 148 deployed files plus four source/instruction files. Installed
historical self-test files are not touched. The seal excludes the unverified broad
copy and generated native fixture tree, while retaining native result text, PNGs,
runner logs and all verified inputs. `seal.py --check` only reads sealed files.

Game code, all renderers (including GBA/Software), 60 Hz simulation, projectile
repairs, audio ownership, assets, saves and network formats are unchanged. No new
FPS, physical display/LAN/listening, full-engine sanitizer or full campaign
acceptance claim is made. Full twelve-level original co-op input-only acceptance
remains pending; see `analysis/coop-playthrough-2026-12-24.md`.
