# Faster native mod admission — 2026-12-23

`src/map_preview_geometry.inc` now runs portal reachability propagation only for
non-sector-tree maps, which already require every sector to be connected. The
previous code did this work for every map, although sector-tree maps deliberately
did not use its result. Karnak has 1,834 sectors, making that unused cubic loop
expensive on every native admission, including warm-cache launches.

The existing connectivity algorithm and rejection condition remain intact for
maps that require them. Sector outlines, overlaps, spawn clearance, tree ownership,
bounding boxes, segments and all other validation remain unchanged. This changes
one production file; it does not bypass package or cache integrity checks, alter
compiled packages, change cache identity, or modify gameplay or rendering.

Three alternating before/after warm runs used instrumented copies of the native
catalogue fixture, both installed mods, the existing cache and separate profiles.
All six loaded 3,303 resources and rendered the title. These runs were separate
from other task tests. Mean timings in seconds:

| Measurement | Before | After |
| --- | ---: | ---: |
| Karnak native admission | 3.304 | 1.316 |
| Catalogue interval through rendered title | 6.036 | 4.458 |
| Whole diagnostic process | 7.611 | 5.595 |

The stable admission measurement improves by about 60%, saving 1.99 seconds.
Total startup is noisier: title intervals ranged from 4.625–8.734 seconds before
and 2.687–5.859 seconds after. These are local hidden-window measurements, not
a universal launch-time guarantee. Measurements and all individual logs are in
`build/mod-admission-2026-12-23/paired.json` and its adjacent logs.

Main Release, the Vulkan-disabled game/browser and isolated co-op acceptance
builds succeeded. All 38 CTests passed. Separate room/map suites passed native
movement, collision, palette and Software/GBA capture checks, plus 8 and 12
malformed packages respectively. Karnak rejected 29 malformed packages and passed
13,718 geometry/collision checks, door/switch/route/gameplay checks and 30 views
in Software, Original and Vulkan.
The Vulkan-disabled catalogue also loaded both mods and rendered the title.

The first concurrent validation batch timed out in the standalone room smoke
test, both 16-player campaign runs and the unchanged Python cache suite. Logs
and reports are retained. The standalone room and map suites subsequently passed
separately without changing their assertions or deadlines. The old Karnak runner
expected `mods/karnak-advance.gro`; its successful run instead used a read-only
ZIP snapshot of the installed editable folder and its existing cached runtime.
The serial Python cache/graphics suite completed 67 tests in 461.158 seconds:
66 passed and one Windows symlink-availability case skipped. The complete loading
gate then passed cold and warm catalogue startup (112.259 and 6.510 seconds for
the whole diagnostic processes) and confirmed all 524 protected inputs unchanged.
These separate cache-gate timings are not the paired performance comparison.
All six current-build 2/4/16-player campaign teams completed in 3,208 ticks with
matching peers, both Friendly fire settings and the original packet-fault checks.
The successful initial 2/4-player logs were reparsed without changes; the two
16-player failures were rerun serially and passed. Deadlines, input fixtures and
completion assertions were not changed. The companion validation JSON records
each team's provenance. Run resource-heavy validation serially on this machine.

This is scoped loader, renderer and loopback coverage. It is not a physical
display/LAN, listening or full-engine sanitizer claim. The duplicate Heritage
activation load and broader compiler-identity policy remain separate follow-ups.
