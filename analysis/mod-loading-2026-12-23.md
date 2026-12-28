# Heritage Graphics loading stall

The Windows mod worker has a five-minute Python preparation deadline. Heritage
Graphics contains 3,837 files, including 3,786 PNGs and 3,528 graphics mappings.
Image validation repeatedly filled and evicted a 1,024-entry artifact cache;
every cache access also enumerated that directory. Each small artifact ZIP was
written, verified and read through a temporary directory. The resulting disk
work left the loading screen on the first mod until preparation timed out.

Three backend files changed:

- `asset_cache.py` keeps a locked directory inventory, refreshes it after another
  publisher changes the directory, and updates it after its own publications and
  evictions. Artifact reads still validate their complete contents. Count, byte,
  age, ownership and path checks remain. The inventory is an eviction hint, not
  an admission shortcut. Nested compiler stages retain the existing lock order.
- `source_mod.py` opts into a compilation-local decoded image cache: at most
  8,192 entries and 64 MiB of payload, with LRU eviction. Returned dictionaries
  are independent; payloads are immutable bytes. Full source validation remains.
  Prepared packages and the other compiled stages remain persistent on disk.
- `ssa_tool.py` assembles and verifies deterministic stored ZIPs in memory.
  Metadata, member ordering, CRC checks and payload comparisons are retained.

The main executable is byte-for-byte unchanged. CMake's `ssa_mod_tools` target
deployed the updated backend beside it. No renderer, gameplay, menu production
code, timeout, pack, ROM, save or wire format changed.

## Evidence

See `analysis/mod-loading-validation.json` and `build/mod-loading-2026-12-23`.
The before executable and backend, diagnostic logs and temporary cache evidence
are retained. The initial Heritage probe completed in 592.7 seconds; the final
cold probe completed in 99.7 seconds. These diagnostic runs overlapped other
work, and one interrupted intermediate probe shared the initial artifact cache.
They are not a controlled paired benchmark. The final 10,049,214-byte runtime
package exactly matches the original output (SHA-256
`9e46ef9b6893b5da5d8cb0e5965a461ff51494b01c8aa292ae2fed704ed3b2a0`).

The hidden Windows frontend loaded the actual installed Heritage Graphics and
Karnak Advance, admitted 3,303 resources and rendered the title menu. Full process
times were 143.9 seconds cold and 8.2 seconds warm. The normal user cache was then
prepared, and a separate startup using that cache completed in 7.3 seconds.
These are local observations, not a universal startup-time guarantee. A future
source/compiler change still requires a cold compile; progress is still per mod.

The focused Python suite ran 63 tests: 62 passed and one Windows symlink test was
skipped because symlink creation was unavailable. The final six inventory,
bounded-image and ZIP-equivalence regressions pass on both Windows and Linux/WSL.
An initial Linux test counted a Python-version-dependent owner-directory scan;
the final regression measures zero repeated scans after initial setup on both
platforms. Its failed diagnostic is preserved.

The existing native mod-browser fixture passed 3,898 checks, including animated
loading, invalid/disabled sources, leases, campaign entry/exit, persistence,
pause/return and graphics activation. Its reports and captures used isolated
paths instead of overwriting historical evidence. All 524 protected ROM, mod and
save files are unchanged. The native catalogue check uses an isolated save and
muted audio; this is not a physical display or listening test.

## Recheck

Build `ssa_mod_tools` and `ssa_mod_browser_win32_check` in the main Release build,
then run:

```powershell
python scripts/verify-mod-loading.py --evidence-dir build/mod-loading-recheck
```

The evidence directory must be new. The script runs the focused Python suite,
then cold/warm catalogue startup with an isolated profile/cache, checks deployed
backend consistency and verifies protected inputs. Its `--mods` and `--native`
arguments allow another valid installed catalogue or build. Keep the dated
evidence and previous reports.
