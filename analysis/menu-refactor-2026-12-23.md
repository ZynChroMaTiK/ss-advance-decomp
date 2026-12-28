Multiplayer menu and list refactor — 2026-12-23

Completed the next two items from the [rendering/menu audit](render-menu-refactor-audit-2026-12-23.md): shared multiplayer row/editor definitions and separation of list drawing from navigation updates. The game keeps its current menu layout, controls, host ownership and renderer behavior.

`src/menu_multiplayer_rows.inc` now defines stable row identities, labels, positions, value fonts, numeric limits, rule masks, destination pages and page layout metadata. Drawing, hit testing, numeric/text editing, rule toggles, disabled lobby actions and navigation use those definitions. The optional Arena selection row remains conditional. Co-op and deathmatch retain their distinct controls and shared visual grid; Friendly fire remains co-op-only.

The editor stores an explicit page and stable field identity instead of encoding `page * 16 + row`. A pending numeric edit is committed to its original owner before editing another field. Changing pages starts a fresh text edit even when both pages expose the same port field. Player names accept printable text, addresses accept digits/dots, and numeric fields keep their existing digit limits, clamping and arrow behavior. The earlier unfinished-Join-address host fix and removed renderer tooltip remain intact.

`list_first` is now a pure viewport calculation. `list_sync` applies that calculation during input updates, including page transitions. List text and scrollbars derive the same viewport without changing selection or scroll state. This applies to original levels, custom campaigns/levels, co-op campaigns/levels, host maps and arena selection. Canvas/font drawing still updates its rendering scratch data; this is specifically a separation of navigation state from drawing, not a claim that the entire menu object is immutable.

Host-map selection lookup now scans enabled arenas once instead of repeatedly scanning the catalog for each candidate row. There is no new persistent index cache to invalidate. Catalog filtering, locked levels, Back/cancel behavior and the distinction between browsed and committed campaign choices are preserved.

Seven existing production files changed: `include/ssa/menu.h`, `src/menu.c`, `src/menu_multiplayer.inc`, `src/menu_list_scroll.inc`, `src/menu_host_lists.inc`, `src/menu_mods.inc` and the co-op frontend's editor-reset line in `platform/win32/game_coop.inc`. The row-definition include is new. Two existing test files gained regression coverage. No renderer, simulation, asset or serialized-format implementation changed.

Validation evidence:

- **565 before/after captures match exactly: 21,696,000 RGB555 pixels.** The matrix covers three languages, selected/editing fields, lobby host/readiness states, rule values, status text, all seven list pages and page transitions. Six intentionally stale-view cases changed scroll state during the old draw; none changes navigation state with the new implementation. The rendered pixels remain identical.
- Public menu tests now verify repeated drawing leaves list navigation unchanged across empty, short and full catalogs. Input subsequently commits the expected viewport. Existing pointer, wheel, scrollbar, locks and committed-choice assertions remain. Additional editor tests cross deathmatch/co-op owner boundaries and switch between shared port fields on different pages.
- Main and fresh SSA_VULKAN=OFF Release builds pass. Each runs the multiplayer menu, arena selector and native menu suite; the latter passes 76,648 checks over 10,827 frames, three languages, three difficulties and two music modes.
- Native deathmatch frontend checks pass in both builds, including host/join/cancel, saved settings, synchronized local pause, resume/quit/disconnect and renderer isolation. Main retains 64 resident rendering checks.
- Native menu presentation passes 1,136 checks/6 cases/64 frames/24 CPU uploads through Vulkan; no-Vulkan passes 700 checks/4 cases/36 frames.
- Native co-op frontend checks pass in both builds: host-only settings, matching/cancel/leave, retry/advance/completion, four solo capacity/friendly-fire cases, disabled campaign handling and a loaded 2-of-4 roster completing 120 synchronized ticks. Main exercises 24 renderer and 32 resident cases; no-Vulkan exercises 16 renderer cases. These are controlled frontend fixtures, including hazard/position injection, not fresh input-only full-campaign acceptance.
- All 38 current Release CTests pass, with unchanged predicates/timeouts and fresh artifact directories. Linux menu and arena-selector component checks pass under ASan, UBSan and leak checking. Final verification follows cleanup of three new enum/unsigned comparison warnings; prior logs are retained.

The before executable/source copies, capture utility/binaries/raw pixels, build logs, first and final native gates, and sanitizer runs are under [the dated evidence directory](../build/menu-refactor-2026-12-23/). Exact source, binary and evidence hashes and preservation counts are in [the validation report](menu-refactor-validation.json). Historical audit/fix reports remain unchanged and describe their sealed snapshots.

GBA/Original, Software, Vulkan and no-Vulkan behavior remain supported. Fixed 60 Hz gameplay, projectile repairs, host-only rules, one-player co-op, static `App`, audio cleanup ownership, protected assets/saves and wire formats are preserved. This refactor makes no new FPS, physical-display/LAN, listening or full-engine sanitizer claim.

The next audit work is explicit CPU/GPU frame ownership, followed by explicit co-op render requests and shared presentation scheduling. Geometry-validation and HUD caching remain unmeasured performance candidates.
