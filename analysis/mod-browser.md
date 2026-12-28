# Main-game mod loading and selection

Arena discovery update (2026-11-08): arena-only folders/GRO and exported arena
`.ssamod` packages now appear as owners in Options > Mods and enter a separately
validated native catalogue. **Multiplayer arena selection/launch controls remain
unfinished**; use explicit Host/Join commands meanwhile. Existing campaign and
replacement choices retain their discovery behavior. See [arena discovery](arena-discovery.md).

Enabled mods load in the numbered order shown in Options > Mods. Use Left/Right
or the row's up/down arrows to move a source earlier/later. Each row places
up, down, then the enable checkbox on adjacent grid tiles. Later entries win for
each matching graphics target and original soundtrack song; unrelated targets
from earlier packs remain. Music-only mods share the same owner/order controls.
Custom campaign tracks and event music take priority over original replacements.
Checkboxes still enable/disable each source independently. The order and toggles
persist in save.dat.mods; Clear Data restores filename discovery order.

Since 2026-10-27, previously disabled sources are discovered and structurally
checked but are not compiled, read from the prepared cache or admitted by native
runtime consumers at startup. Their rows remain selectable and unchecked. Enabling
a deferred row opens the animated loading screen, rescans current sources and
performs normal compilation/cache and native validation before returning to Mods.
Saved ordering and content-bound campaign progress survive that reload. Clear
Data also loads deferred sources before enabling them. An already admitted mod
can still be toggled immediately within the same session. This catalogue refresh
is distinct from the F5 [current-map artwork reload](live-mod-reload.md) delivered
on 2026-11-07. Other edits require restarting the session.

The private SSADIS01 handoff contains at most 128 disabled identity hashes. The
SSAMENU2 receipt adds one bounded deferred flag per mod row. The native browser
now requests SSAMENU3, adding a 2048-code-unit source locator and 128-byte UTF-8
campaign choice per playable entry for F5 recompilation. SSAMENU1/2 remain
readable, and callers not requesting source locators retain their old receipt.
Native parsing accepts a deferred flag only for a matching local
disabled preference, with no error or package entries for that row. Deferred
rows own no runtime paths/campaigns/resources and never become active until normal
admission succeeds. Progress and the catalogue remain worker-owned during reload;
the UI sees only its copied progress snapshot. No source/cache/save/wire format
changed. See [deferred-loading validation](mod-deferred-loading-validation.json).

Graphics stacks also apply to custom campaigns regardless of campaign position.
For example, enable Asterion Signal and Heritage Graphics in either order to use
Heritage weapons, enemies, shared HUD artwork and decals. A campaign with no
replacement graphics does not mask graphics packs. Only explicit matching
replacement targets participate in last-wins ordering. Custom
walls, skies, palettes, props, maps, music and story panels stay campaign-owned.
Original-wall/sky targets have no matching original target in a custom world and
are skipped. Only one selected campaign supplies gameplay/maps; this does not
merge multiple campaigns or arbitrary gameplay definitions. Arenas stay isolated.
Original modified runs retain score/progression suppression. See
[original graphics](modding-original-graphics.md) for formats and limits.

Implemented 2026-10-25. Normal startup discovers `.gro`, legacy `.ssm`/`.ssaproj`, source
folders containing `mod.json`, and linked profile JSON in `mods` beside the
launcher. `--mods-dir` can select another directory. The existing `--mod` and
preview command-line paths retain their isolated behavior.

An animated grid screen runs while a worker prepares the catalogue. Window
events and drawing continue; no game simulation runs. With no installed source
mods, Python is not launched. Otherwise Python 3.10+ or `SSA_PYTHON` is required.
The installed compiler rechecks source/cache content at startup; unchanged
content reuses the cache. Restart after editing installed source. Files are
never executed as mod scripts. The UI thread receives the catalogue only after
the worker finishes. Every prepared package also passes the existing native
runtime and consumer validators. An invalid mod is listed with its error and
cannot be enabled; it does not prevent valid mods from loading.

The loading screen shows a progress bar, percentage and current mod name/number.
Resource counts are internal diagnostics and are not displayed. Preparation occupies0..75% by completed source count; native validation
occupies75..100% by completed runtime package count. It reports completed work,
not an estimated time remaining. Cached sources follow the same visible stages.
Resources count only after native validation succeeds: graphics target records,
legacy texture mip images, campaign map bundles, presentation panels and per-map
music modules. Rejected mods do not increase that count. Ready displays briefly
at100%; an empty directory reports no installed mods.

Python publishes optional bounded SSAPRG01 snapshots atomically to a temporary
sidecar. The worker polls these during preparation, validates their size/ranges/
text, and publishes a locked native snapshot. The UI copies that snapshot only;
it never reads the worker's in-progress catalogue. Telemetry is not admission
authority, does not change cache identity rules, and is removed on completion
or cancellation. File-write failures cannot invalidate otherwise usable mods.

Options now contains Settings, Graphics, Extras, Mods and Credits. Clear Data
moves into Settings after sound volume; Field of View and all rows below it move
up eight pixels. Graphics and Extras boolean values use a seven-pixel square
with a central dot when checked; disabled settings are grey. Named choices such
as renderer, display mode and HUD style retain their text. Mods use the same
checkboxes, keyboard selection and mouse hover/click support.

Single Player adds Custom campaigns. Enabled campaigns appear in a paged list;
each opens its own paged level list. The first level is always selectable.
Completing a level unlocks its successor; locked rows reject both keyboard and
mouse confirmation. Custom maps start with their initial inventory when selected
directly, and retain the existing campaign carry/reset rules during progression.
Pause Quit, exhausting lives and campaign completion return to the main menu;
retries use the custom map's entry snapshot. Original scores/unlocks are not
written by custom campaigns.

The catalogue supports up to 32 installed mods, 64 campaign/replacement entries,
and the existing 16-map campaign limit. Names come from campaign titles and map
asset names (or titles when present). Unsupported draft-only content is not made
playable by appearing in a source archive. Dependencies/custom replacements use
the existing explicit linked profiles. Runtime ordering layers validated original
graphics targets; it does not replace the custom dependency linker.

Enabled graphics and legacy original-wall mods compose before constructing a
fresh level. Each package passes its existing native validator, then a bounded
owned composite resolves targets in order (4096 targets,64MiB). Disabling a layer
reveals the next matching layer or original asset; no fallback to stale packages.
Menu artwork refreshes immediately; world changes apply on fresh entry/retry or
level transitions. Campaign completion identity is unchanged by cosmetic layers.
A run that used replacements does not update original campaign unlocks/scores.

Mod preferences and completed-level bits are stored atomically with a checksum
in `save.dat.mods` (or `<explicit save path>.mods`). SSAMODS2 retains SSAMODS1 reads, adding bounded order records. Toggle/order keys use mod identity;
progress keys use the validated runtime campaign identity, so changed playable
content receives fresh unlocks. Records for absent mods are retained, bounded to
128 records. This file is separate from source and disposable compiler caches.
Clear Data resets both toggles and custom progression along with normal data.

Validation: `scripts/test-mod-browser.py` creates a campaign, an original-wall
mod and a broken archive, then exercises the real hidden Windows frontend.
It verifies animated loading without simulation, enable/disable filtering,
locked selection, an actual generated-map exit, progression persistence, retry,
pause/return, checkbox/layout rendering and wall application. Four Python tests
cover discovery, invalid-mod isolation, duplicate IDs and multiple campaigns.
See [recorded results](mod-browser-validation.json). Original campaign
playthroughs and release deployment were not performed.
