# Achievement icon redraw

All 16 active badges retain their 16x16 footprint and now use a one-pixel bronze
rim around a 14x14 authored interior, replacing the former two-pixel inset and
12x12 objects. This gives artwork 196 pixels instead of 144. The eight RGB555
palette entries and locked-state mapping are byte-identical. Detail views still
scale the native sprite by two; list entries and notifications use native size.

The original weapon pickups and actor contact sheet supplied visual references.
New objects use upper-left highlights, dark recesses and material shading:
bone skulls, an illustrated bestiary, stone monuments, fighters, a gun sight,
metal trophies, dual revolvers, a weapon rack, boss portraits, an hourglass,
a ribbon medal and a party-hat portrait. The first candidate and refined
Colosseum/revolver versions are preserved. These are edited native C sprite
definitions, with no external texture files, loading, filtering or new palette.

Only `src/achievement_icons.inc` changes in production code. Existing menu tests
now check the one-pixel shaded frame, open interior boundary and exact shared
1x/2x artwork. The menu, achievement rules, timed-map progress, saved IDs,
profile formats, notifications and renderer scheduling otherwise remain intact.

Both Release games build. Three focused executables pass in each build:
achievement menu (3,171,445 checks and 53 captures), frontend (124,270 main /
85,858 without Vulkan), and native menu (77,018). The menu component passes
1,136,139 Linux ASan/UBSan/leak checks. Native frontend checks retain GBA,
Software and Vulkan overlay correctness and resident GPU/no-readback assertions.

All 55 common captures match between builds. All 56 main-build captures match
the previous images outside the badge rectangles. Every preview sprite matches
its compiled notification pixels. All 527 protected inputs and 1,848 artifacts
in six earlier sealed achievement archives are unchanged. No campaign, full
CTest/full-engine sanitizer, physical input/display or performance claim.

Evidence, before/after sources and games, previews, build logs and checks are in
`build/achievement-icon-redraw-2026-12-26`. `seal.py --check` is read-only.
