# Arena settings and editor launch

The 2026-11-08 milestone adds three SLADE actions for saved mod folders and GRO
archives. It advances entry 16; the retained roadmap remains 16/18 delivered.

| Action | Behavior |
| --- | --- |
| SSA > Arena Settings | Select a registered map definition, inspect its start/pad counts and choose the original item schedule |
| SSA > Compile Arena Preview | Select an arena and save its canonical development ZIP outside the authoring source |
| SSA > Export Arena Mod | Export a single-arena runtime `.ssamod` for explicit Host/Join |
| SSA > Play Arena | Select an arena and run solo practice in the native game; close the game to return to editing |

Place type-2 player starts and optional type-3 item pads in the map editor first.
Counts and map identity are read-only in Arena Settings. A map with pads requires
an original schedule numbered 12, 13, 14 or 15. Without pads, choose 0. Missing
schedule bindings can be repaired through this inspector. Apply validates the
whole arena, including geometry, clearance, pickup/scenery bindings and profile
limits. It never changes placements, start/pad order or geometry. Original pickup
effects and schedules remain unchanged. Campaign controls, loadouts, enemies,
Ankh objectives and the other excluded gameplay extensions remain rejected.

The private `SSAARE01` request contains a full logical-source digest and four
two-column settings rows. It is bounded to 64 KiB and 1024-byte strings. Validate
is read-only; Apply rechecks the source and publishes only the selected map JSON
through the existing recoverable folder transaction or atomic GRO replacement.
Unchanged settings preserve exact source bytes. Other definition fields remain
intact and are checked by the arena compiler rather than silently removed.

Compile Arena Preview snapshots either source form, compiles a temporary physical
copy, rechecks the source and atomically writes the existing four-member preview
ZIP. Invalid input or a source change leaves an existing output intact. These are
development previews, not a new public runtime package format.

Play Arena locates the repository's native executable and pinned original ROM,
or asks for their paths when installed elsewhere. It starts `--host 1` on a local
available UDP port using `--arena-source` and an explicit `--arena-id`. The waiting
wrapper and native game hold their own PID/birth cache leases. Frozen source
compilation and independent native admission precede play, including warm-cache
launches. The chosen port is revalidated by the native bind; a collision reports
failure rather than falling back to another mode. The editor waits until game
exit. The session uses a temporary working directory, no saves and no arena live
reload. Host/Join multiplayer remains available through the existing native CLI.

Backend equivalents:

```powershell
python editors/slade-ssa/backend/ssa_tool.py arena-maps C:\Mods\Example.gro
python editors/slade-ssa/backend/ssa_tool.py compile-arena C:\Mods\Example.gro --map-id example:map/arena --output C:\Previews\arena.zip
python editors/slade-ssa/backend/ssa_tool.py arena-play C:\Mods\Example.gro --map-id example:map/arena --game build/native-windows/Release/ssa_native_game.exe --rom orig/SSA.gba
```

`--cache-dir` optionally selects a cache outside the source. The bounded `--frames`
argument is for automated playtests; ordinary Play Arena waits for the user to
close the game.

## Verification and remaining scope

`python scripts/test-arena-settings.py` runs nine focused tests and real SLADE
controls for folder/GRO validation, save/reopen, stale rejection, compilation and
two native source playtests of 360 ticks. It checks that only the selected JSON
changes and that both forms produce identical ZIP bytes. Both exports also pass
native admission, exact starts, 360-tick two-view agreement and all three renderers.
The gate checks all 54 backend files against both distributions and records
executable hashes in [arena-settings-validation.json](arena-settings-validation.json).
The existing arena preview, item, source-launch and inspector suites also pass
31 tests (`build/arena-settings-regression.log`), for 40 Python tests in this batch.
No manual playthrough or interactive multiplayer lobby UI is claimed.

The subsequent [runtime package milestone](arena-runtime-packages.md) delivers
single-arena `.ssamod` export and explicit Host/Join. [Native catalogue discovery](arena-discovery.md)
is also available. Multiplayer arena selection/launch controls remain unfinished,
as do co-op campaigns and the later replacement
showcase. Asterion, installed packs, the ROM,
saves, implemented features and all 33 scrapped exclusions remain intact.
