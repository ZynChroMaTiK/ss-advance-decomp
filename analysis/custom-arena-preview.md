# Custom arena preview: native milestone

Entry 16 is **partial**, as of 2026-11-07. The compiler and native game now admit
authored geometry/scenery with 1..16 arena starts, initialize canonical competitive
players and run the existing combat, death, respawn and frag-limit controllers.
The subsequent [network milestone](custom-arena-network.md) adds explicit compiled
preview Host/Join and menu re-entry. The roadmap remains **16/18 delivered**;
runtime mod packaging and the finished editor
workflow remain pending.

The subsequent [item milestone](custom-arena-items.md) adds placed original
pickups and original item-pad schedules through `SSAAST02`. The v1 foundation
and its regression gate remain documented below.

## Authoring and compiling

Use an existing editable SSA mod and `ssa.map` definition. SLADE already exposes
thing type **2, Arena respawn start**. Replace the campaign start with 1..16 of
these markers; their saved order determines initial player placement. The number
of authored starts is the preview's maximum player count. Existing sprite-object
placements (type 100) are supported. The original source geometry and artwork
remain editable in folders/GRO archives.

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-arena C:\Mods\MyArena --map-id myarena:map/first --output C:\Mods\arena-preview.zip
```

The `.zip` output must be outside the source folder. It is a **private development
preview**, consumed by `ssa_arena_preview_load` and
`ssa_native_game_init_arena_preview`, now exposed through `--arena-preview` with
Host/Join. Neither `--map-preview`, `--mod` nor `--arena-mod` accepts it. Runtime
package registration and editor integration remain pending.
The later [source launcher](custom-arena-source.md)
now prepares saved folder/GRO maps explicitly. The ordinary map compiler still rejects
arena starts, and the ordinary native map reader still requires three members.
This prevents silently loading an arena as a campaign or vice versa.

Current admission includes BSP/convex geometry, single-palette textures,
binary-mask fences, scenery and the existing material/scenery imagery readers.
The native milestone gate specifically exercises BSP scenery and convex maps with
animated wall materials. Authored skies retain their existing map contract.
No mixed texture sets, independent palettes or new gameplay mechanics are added.

The initial v1 arena subset requires solid floors and permits only `title` in
`gameplay`. It rejects campaign starts, actors/pickups, encounters, movers,
switches, events, teleports, authored loadouts, exits, NETRICSA, campaign audio and
presentation bindings. These are restrictions of this partial arena milestone;
existing single-player support and retained scope are unchanged. Unsupported data
is rejected rather than discarded. The native reader independently rejects the
decoded gameplay fields, even when a forged ZIP bypasses source compilation.

## Starts and native ownership

Starts are floor-relative at authored height zero, strictly inside one sector,
with 48 units of boundary clearance. Every pair must differ by at least 96 units
on one horizontal axis. Every marker must clear solid scenery, including markers
not needed by a smaller match. Existing map headroom/geometry checks remain
authoritative. Heading uses the original eight-bit arena marker precision.

All markers remain in the spawn plan for deterministic respawn selection. Initial
custom-arena spawning uses admitted authored positions only; it does not synthesize
ring offsets or append generated markers. Ordinary arenas retain their existing
fallback placement algorithm. Player count must be 1..the admitted limit,
local player must be within that count and frag limit remains 1..100.

Initialization owns copied map, texture, scenery and start data; callers may
release the ZIP afterward. Use a zero-initialized game and free it normally even
after initialization failure, as with the existing native initializers. The game
sets both `room_preview` and `arena_mode`, retains no live-reload baseline and does
not enable campaign progress. Multiplayer content agreement now has a separate
mode 2 for these previews; mode 1 remains original replacement packs only.

## Private ZIP format

The same bounded STORED-ZIP validation as map previews applies: at most 8 MiB,
regular files, exact names/order/lengths, checked CRCs and matching central/local
records; no extra members, descriptors, ZIP64, compression or trailing bytes.

The members are `map.wod`, `preview.json`, `scene.bin`, `starts.bin`, in that order.
The first three retain their existing map-preview versions and validation. In
`starts.bin`:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | `SSAAST01` |
| 8 | 2 | Little-endian maximum players, 1..16 |
| 10 | 2 | Little-endian marker count, maximum players..16 |
| 12 | 4 | Reserved zero |
| 16 | 8 each | Signed 16-bit X/Y, unsigned 16-bit heading (0..255), reserved zero |

Length is exactly `16 + 8 * count`. Floor Z is derived from admitted geometry.
The first marker must match the primary map-preview start and its quantized
heading. Mode 2 is assigned for preview sessions; no runtime `.ssamod` package kind
is assigned yet.
Arena compilation bypasses the single-player map artifact cache, preventing reuse
under an incompatible cache key. Per-asset reuse can be integrated with the final
arena package contract later.

## Evidence and remaining work

Build `ssa_custom_arena_check`, then run
`python scripts/test-custom-arena-preview.py`. The
[validation report](custom-arena-preview-validation.json) records:

- Seven Python test methods covering deterministic compilation, marker bounds,
  overlap/scenery clearance, source restrictions, ordinary-map byte preservation
  and convex material animation.
- Native 1/4/16-player simulations with separate local viewpoints and matching
  checksums, exact initial starts, death/respawn, actual Colt kills and frag-limit
  completion. Material phases and pixels keep advancing while player zero is dead.
- Original, Software and Vulkan drawing; 16 malformed/cross-mode cases plus player
  limit/argument checks. Failed admission does not publish a loaded preview/game.
- BSP and convex source GRO round trips with byte-identical compilation, identical
  CLI exports and unchanged authoring files.

Existing original-arena, map-preview and animated-material native regressions and
the five existing map-compiler test methods pass. This foundation gate tests
native simulations. Networked matches and hidden frontend controls are covered
by the [separate network gate](custom-arena-network-validation.json).

Next work is runtime mod packaging, direct editable-source preparation, supported
arena gameplay placements and SLADE compile/play integration. Logical content
identity, a distinct agreement mode, frontend launch/lobby/re-entry ownership and
local peer-to-peer preview validation are now implemented.
Co-op remains a separate unfinished entry. Keep all 33 exclusions and preserve
Asterion, installed packs, ROM and saves until the later showcase exists.
