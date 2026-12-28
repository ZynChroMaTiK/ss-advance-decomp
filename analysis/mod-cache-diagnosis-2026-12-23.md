# Repeated mod loading diagnosis, 2026-12-23

The prepared cache works on unchanged launches. The largest measured warm-start
cost is native validation of Karnak Advance, specifically an unnecessary sector
reachability calculation for its sector-tree map. This investigation changes no
production source, installed assets, saves or main executable. Diagnostic source
copies and executables are isolated in `build/mod-cache-diagnosis-2026-12-23`.

## Evidence

Two unprofiled Python discovery runs against the real default cache took 0.6833 s
and 0.6354 s. Both Heritage Graphics and Karnak Advance reported `cacheHit=True`,
with identical keys and receipts. Neither run evicted a prepared generation.
See `warm-diagnosis.json`. The separate cProfile run is for attribution only;
its 1.98 s elapsed time includes substantial profiler overhead.

The native catalogue fixture was copied and instrumented without changing its
completion assertions. It uses the current deployed backend, actual installed
mods and ROM, the normal cache, an isolated save, and a hidden window with muted
audio. Both runs reached and rendered the title with two available/enabled mods
and 3,303 resources. `native-warm-0.log` and `native-warm-1.log` record:

| Work | Run 1 | Run 2 |
| --- | ---: | ---: |
| Native Heritage catalogue load | 0.186 s | 0.186 s |
| Native Karnak catalogue load | 3.338 s | 3.344 s |
| Native Heritage activation reload | 0.185 s | 0.186 s |
| Catalogue interval through rendered title | 5.375 s | 4.656 s |
| Entire diagnostic process | 6.596 s | 5.651 s |

These nested times must not be added together. Discovery process startup,
polling, activation, rendering and fixture setup/cleanup also contribute. They
are local hidden-fixture observations, not timings of the user's last launch.

Progressively narrower diagnostic builds also passed the unchanged catalogue
assertions. `deep-warm.log` attributes 2.924 s to the campaign's map loader,
versus 0.0021 s to XM validation. `room-warm.log` attributes 2.562 s to
`geometry_map`. In the final `geometry-warm.log` run, geometry took 3.232 s,
of which **2.662 s was reachability**. Absolute timings vary between runs.
The map has 3,012 vertices, 4,835 lines, 1,834 sectors and 8,677 segments;
`sector_tree` is enabled.

## Causes in the code

1. `src/map_preview_geometry.inc:158` executes repeated adjacency propagation
   with three sector loops, worst-case O(S^3), on every native map admission.
   At 1,834 sectors this permits about 6.17 billion innermost checks. The next
   line consumes the result only when `!m->sector_tree`; Karnak therefore pays
   for a calculation whose result is unused. Vertex/line pair comparisons,
   sector reconstruction and overlap checks add smaller costs.
2. `platform/win32/game_mod_browser.inc:180` fully loads each prepared package
   for catalogue validation. `ssa_campaign_preview_load_controlled` admits
   every map, constructs native objects and frees the temporary map objects.
   Cached compiled bytes do not cache this process-local validation/decoding.
   The catalogue later frees the package too. Campaign selection loads it again.
3. `platform/win32/game_mod_browser.inc:318` loads enabled graphics packages
   again for activation after catalogue validation, then deep-merges them into
   the active graphics object. Heritage thus has two native loads at startup.
   This is measurable but much smaller than Karnak's geometry validation.
4. `editors/slade-ssa/backend/source_mod.py:32` hashes every backend `*.py` and
   `*.bin.z` file into the compiler identity. Consequently even a status-only
   backend change invalidates prepared packages and causes a genuine rebuild
   once. The recent loading-status update changed this identity. Copying
   unchanged tools during a build does not invalidate it: mtimes are not keys.
5. Discovery still snapshots/hashes source files and validates cached package
   content every launch. This detects edits and corruption; it currently costs
   about 0.65 s for the installed pair. `--reload-sources` records source paths
   and choices for reload support; it does not force a prepared-cache miss.

The Store Python interpreter redirects the logical AppData cache. The actual
resolved cache used here is:

`C:\Users\brian\AppData\Local\Packages\PythonSoftwareFoundation.Python.3.13_qbz5n2kfra8p0\LocalCache\Local\SeriousSamAdvance\Cache\Mods`

Active packages are under `.prepared-v2/<mod-id>/<key>/content.bin`. Looking at
another interpreter's cache can be misleading, but no wrong-cache or eviction
failure was observed in these runs.

## Recommended follow-up

First avoid computing reachability where its result is deliberately unused;
for modes that require connectivity, replace repeated propagation with a bounded
graph traversal preserving the existing acceptance predicate. Keep all geometry,
content-integrity and malformed-input checks. Next consider transferring already
admitted graphics objects into activation instead of loading them twice. A
narrower compiler identity needs an explicit dependency/version policy so actual
compiler changes still invalidate every affected artifact.

No optimization or new launch-time guarantee is claimed by this diagnosis.
All timing instrumentation lives in the dated build directory; existing native
libraries and current backend files were reused. No broad regression gate was
necessary because production code was not changed.
