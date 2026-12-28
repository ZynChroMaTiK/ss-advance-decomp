# Mod decoder sanitizer campaign

The follow-up audit now has a repeatable, bounded coverage-guided test driver:
`scripts/fuzz-modding.py`, with the isolated native transport in
`tests/fuzz_mod_decoders.c`. It does not change game or mod formats and is not
linked into release binaries.

## Coverage and admission

Synthetic seeds exercise convex rooms, split maps, custom architecture with
water/lava metadata, masked fences with decorative sprites, XM music, stored and
deflated ZIP containers, and indexed PNGs with all five filter modes. No ROM,
installed mod or original artwork is read to create the corpus.

Native map, geometry, texture and XM decoder objects, including the vendored
libxmp lite source closure, are compiled with GCC AddressSanitizer,
UndefinedBehaviorSanitizer and `trace-pc`. The coverage callback/IPC harness is
excluded from coverage instrumentation to avoid recursive tracing. Native
feedback is a hashed 65,536-site bitmap, not a coverage percentage. Python ZIP
and PNG mutations use source-line feedback; Python/zlib are not ASan builds.

Inputs that reach new sites enter a bounded 256-input corpus per target. Some map
mutations rebuild ZIP CRCs and the WOD digest; some PNG mutations rebuild chunk
CRCs and deflate data. This lets the tests reach semantic validation without
bypassing production checks. Other mutations retain invalid envelopes to test
early rejection. Accepted map objects are freed, failed maps must not publish
ownership, and accepted XM modules render 2,048 samples before being freed.

Native cases have an 8 MiB input bound, ten-second watchdog and ASan's 512 MiB
RSS ceiling. The source PNG codec retains its own dimension/decompression limits.
ASan checks leaks at process shutdown. Logs, the current reproducer and retained
corpora live under `build/mod-fuzz`; files are never extracted into user folders.
The build cache hashes compiler flags/version, sources and included dependencies,
and checks the executable hash before reuse.

## Running and reproducing

Linux or WSL with GCC, its ASan/UBSan libraries and Python 3.10+:

```sh
python3 scripts/fuzz-modding.py --cases 5000 --seed 20261028
python3 scripts/fuzz-modding.py --replay build/mod-fuzz/last-input.bin --kind map
```

`last-kind.txt` identifies native map (0) or XM (1). Python failures instead use
`last-python.bin` and `last-python-target.txt` (`zip` or `png`). Select that target
with `--kind` when replaying. Rejection without a sanitizer/decoder failure is a
successful replay outcome. `--prepare-only` creates synthetic seeds on Windows
without requiring a native compiler. Runs write the main validation JSON and
retain a per-run record under `build/mod-fuzz/runs`.

The `Mod decoder sanitizers` GitHub workflow is configured for relevant pull
requests and manual dispatch, with a 20-minute job limit, read-only repository
permissions and seven-day report/reproducer artifacts. Checkout and artifact
actions are pinned to verified commits from their
[official checkout](https://github.com/actions/checkout) and
[upload-artifact](https://github.com/actions/upload-artifact) repositories.
The workflow has not been executed on GitHub in this session; it requires the
changes to be committed and pushed first.

## Evidence and limits

See [the first extended campaign](mod-decoder-fuzz-long-validation.json),
[the second extended campaign](mod-decoder-fuzz-long2-validation.json) and
[the latest smoke campaign](mod-decoder-fuzz-validation.json) for actual counts,
accept/reject totals, compiler and source hashes. The first campaign exercised
20,009 seed/mutation cases; the second exercised 20,013, for 40,022 cases without
sanitizer diagnostics or unexpected Python exceptions. The second and latest
campaigns seed all PNG filter modes. The latest smoke rerun verifies seed
generation after the editable map sources changed to plain UDMF.

This is a bounded smoke campaign, not exhaustive fuzzing or a declaration that
mods are secure. It does not cover the native SLADE wxWidgets PNG decoder,
complete campaign/runtime-package validation, graphics override application,
network inputs or gameplay execution. Broader sanitizer targets and longer
coverage campaigns remain useful follow-ups.

## Native entry-view review

The flat runtime adapter still reconstructs each map ZIP, then a campaign ZIP;
the campaign consumer owns a further copy because its map/music/panel pointers
outlive admission. Removing those copies safely requires one shared immutable
owner plus bounded views, with the same consumer validation and legacy identity
rules. Changing only the temporary ZIP builder would leave dangling pointers or
create a second validation path. No ownership shortcut or performance claim was
introduced in this pass. Full GPU residency and shared native entry views remain
separate refactors.
