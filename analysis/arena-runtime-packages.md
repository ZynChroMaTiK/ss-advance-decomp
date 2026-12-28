# Single-arena runtime packages

The 2026-11-08 milestone adds runtime arena export and explicit packaged Host/Join.
The subsequent [discovery milestone](arena-discovery.md) adds native catalogue
admission, and [arena selection](arena-selection.md) completes the menu workflow.
Entry 16 is delivered at 17/18 retained features. Co-op and the later replacement
showcase remain separate work.

Use **SSA > Export Arena Mod...** from a saved mod folder or GRO. Select one arena
and save a `.ssamod` outside the authoring source. The compiler freezes the source,
compiles the selected arena, checks metadata and rechecks the source before atomic
publication. Folder and GRO exports have identical bytes. Existing Compile Arena
Preview and Play Arena retain their development/source workflows.

```powershell
python editors/slade-ssa/backend/ssa_tool.py export-arena C:\Mods\Example.gro --map-id example:map/arena --output C:\Previews\arena.ssamod
play-native.cmd --host 2 --arena-mod C:\Previews\arena.ssamod --port 25600
play-native.cmd --join 127.0.0.1 --arena-mod C:\Previews\arena.ssamod --port 25600
```

All peers explicitly select the same package. `--host 1` permits solo practice.
Player count cannot exceed the authored start count. `--mod` single-player launch,
original-map selection and browser arguments reject arena packages. Saved folder/
GRO sources continue using `--arena-source PATH --arena-id ID`; their existing
private source receipt and prepared-preview representation do not change.

## Delivery contract

This extends flat `ssa.runtime-mod` version 2 with kind `arena` (native kind 4).
It does not add a new archive format or change existing kinds. The ZIP contains
exactly five regular STORED members, without nested archives:

```text
mod.json
content/map.wod
content/preview.json
content/scene.bin
content/starts.bin
```

The manifest uses existing ID/release/title bounds, the pinned ROM digest,
`payload: "content/"` and the sorted logical `SSAFILE2` payload digest. Required
capabilities are exactly `indexed-world-v1` and `custom-arena-v1`, plus
`arena-items-v1` for the existing `SSAAST02` original-item profile. Geometry-only
`SSAAST01` packages omit the item capability. Native admission verifies that
declaration against content. Version 1 and unrelated/unknown capabilities reject.
The runtime schema documents these restrictions.

Native ZIP admission retains its 65 MiB outer bound, 4096-byte manifest bound,
regular-file/unique-member/CRC checks and strict directory records. The four arena
members must reconstruct an at-most-8-MiB canonical preview in memory. Nothing is
extracted. Existing arena admission checks topology, starts, clearance, pickups,
pads, original schedules and scenery/material profiles. The loader independently
checks ROM and payload hashes, owns the admitted bytes and commits output only
after validation and final cancellation checks.

Package identity uses the existing `SSAMOD02` manifest-plus-logical-payload hash.
Outer ZIP timestamps/order do not matter; changed manifest bytes, release or
content change identity. The existing mode-2 descriptor retains its capacity and
map/item capability bits but carries this package identity. Packaged sessions
require matching packages; raw preview/source sessions use their separate preview
identity and cannot join packaged sessions. No transport version or gameplay
packet layout changes.

The frontend transfers admitted arena bytes into the existing sealed custom-map
session. Menu cancel/rejoin and retries keep those bytes after the package file
disappears. Simulation initializes from them each time. Original saves/preferences
stay disabled, as does arena live reload. Original-arena replacement packs still
use `--arena-mod` with their existing mode-1 agreement.

Each export contains one selected arena. Dependencies, overrides and root original
graphics/XM/SFX banks are rejected rather than silently included or discarded.
Unused ordinary definitions may remain in the editable source but are not copied
into delivery. This does not enable new enemies, mechanics, scripting, palettes,
campaign progression or other scrapped features.

## Evidence

`python scripts/test-arena-package.py` runs six source tests, native admission,
12 malformed packages, cancellation/ownership checks, hidden Host/Join menus and
two/four-process matches. Matches complete 360 synchronized ticks; release and
preview/package mismatches reject before play. Hidden menus complete two 180-tick
matches after removing the guest's temporary package, including cancel/rejoin,
fixed map selection and capacity rejection. Original, Software and Vulkan are
exercised across these checks.

Run `python scripts/test-arena-settings.py`, then
`python scripts/test-arena-package.py --slade-evidence` to verify real SLADE
folder/GRO runtime exports against their preview payloads and native admission.
Evidence includes executable hashes and all 54 matching backend files in both
distributions. Existing arena settings, runtime-package, browser and arena-source
Python regressions pass 33 tests. See
[arena-package-validation.json](arena-package-validation.json).

Existing runtime checks pass campaign progression/checkpoints, legacy v1 walls,
flat v2 packages, source launches and unchanged profile sentinels. Original-arena
graphics/XM/SFX checks also pass source/GRO multiplayer, repacking and release/PCM
mismatch rejection. Local UDP checks do not claim a physical LAN/Internet
playthrough. Co-op and the later showcase remain unfinished; Asterion, installed
packs, the ROM and user saves stay intact.
