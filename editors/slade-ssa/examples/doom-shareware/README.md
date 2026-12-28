# Doom: Knee-Deep in Serious Sam

A local adaptation of all nine Doom1.9 shareware maps for Serious Sam Advance.
The editable GRO contains loose UDMF, JSON and indexed PNG files. The WAD is not
embedded. Source level/artwork credits: id Software, Doom shareware1.9.

Layouts use the original boundary vertices at twice the world scale, decomposed
into convex cells. SSA enemies, pickups and weapons replace Doom actors. The
original100-entity engine pool limits each map to64 authored actors: enemies and
supplies are distributed across the full layout. Green nukage becomes safe green
water; floors/ceilings use representative flat colors. Wall textures and SKY1
come from the shareware assets, mapped to RGB555. Wide walls are reduced to the
current128-texel profile. All226 unique original Egypt palette colors remain;
duplicate slots supply additional Doom colors, with exact-color actor remapping.

Engine adaptations: up to16 doors/lifts per map, with supported switch panels,
masked grilles and sector-entry teleports. Opened proximity doors stay open;
doors beyond the mover budget are open from entry. Critical unsupported floor
actions become automatic lifts, retaining their geometry and upper floor stops.
Phobos Anomaly's Doom-specific lowering barriers start lowered. Key pickups
become supply packs. Colored key locks, scrolling walls, sector light animations,
Doom-specific traps and monster AI are not reproduced. The
existing linear campaign includes Military Base after Toxin Refinery. The golden
ankh replaces each exit switch; Phobos Anomaly's ankh requires defeating its
adapted enemies. Original SSA intermissions and inventory carry remain active.

Revision0.3.0 imports all378 medium-difficulty decoration placements across the
nine maps, including barrels. The295 solid objects retain Doom's scaled radius
and collision height; corpses and loose candles remain pass-through. Convex-map
scenery has a separate64-prop budget, preserving all64 gameplay actor slots.
Props may straddle internal cell cuts/walls just as in Doom; their centers and
sizes remain validated. One barrel rides its adapted lift. Source palette
colors and patch pivots are retained. Flames remain single-frame billboards;
barrels currently block movement but do not explode or block shots.
Two-sided middle textures also survive within a single
original sector; partial-height fences use the existing masked portal adapter.
Paired faces currently share one texture; unsupported directional variations
are represented by the selected source face. Door faces rise while their inner
jamb textures stay fixed. Sky markings follow the original F_SKY1 sectors.

Build with Pillow, NumPy and Shapely2.1+ installed, using the exact shareware WAD.
Build the offline `ssa_doom_music_render` CMake target first; music conversion
uses `soundfonts/SC-55.sf2` by default (override with `--soundfont`). Neither the
SoundFont nor this conversion executable is needed to play the finished pack:

```
python create.py --wad /path/doom1.wad --output /path/doom-shareware.gro --compile
```

The builder refuses to overwrite an existing mod. See PORT-REPORT.json for per-map
counts and the pinned input hash. The generated mod is intended for local use;
no release/distribution is performed by this tool.

The builder also includes all nine original MUS scores as self-contained looping
XM tracks, assigned by map ID. `music.py --wad ... --pack existing.gro --output
updated.gro` adds or updates music while preserving existing maps and artwork.
XM instruments contain sampled stereo phrases rather than editable individual
notes; see the generated music/README.txt for quality settings and credits.

Install in `mods/doom-shareware.gro`, enable it in Options > Mods, then select
Single Player > Custom campaigns > Doom: Knee-Deep in Serious Sam. This needs
the PC build with `convex-cells-v1` and `sector-teleports-v1` support. Original,
Software and Vulkan display modes are supported; the larger maps do not fit the
original GBA hardware's map workspace. A sector-route check is not a complete
manual campaign playthrough. Optional secrets and combat balance need playtesting.

The source WAD is Doom 1.9 shareware (id Software), SHA256
`1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771`.
Local source: Doom-Utils/shareware-collection, `Doom 1.9/doom1.wad`.
This fan conversion does not claim ownership of the original maps or artwork.
