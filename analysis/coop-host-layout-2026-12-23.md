# Host co-op menu layout — 2026-12-23

The host co-op setup now labels its campaign/level picker **Map** and shares
deathmatch's title position, row grid, large label/value fonts, left label
column, right value column, centered action buttons and editing cursor.
The campaign name remains below the controls for context. Map names use the
same small two-line value font as deathmatch; long custom names wrap and end
with an ellipsis within the value column.

Only `src/menu_multiplayer.inc` changes in production. The shared row grid
also positions pointer targets. The nested campaign/level picker, keyboard
entry for Min/Max players and UDP port, host-owned rules and lobby protocol
retain their existing behavior. All renderers and gameplay code are unchanged.

Captures from the actual menu renderer:

- [Host co-op](../build/coop-host-layout-2026-12-23/coop.png)
- [Host deathmatch](../build/coop-host-layout-2026-12-23/deathmatch.png)
- [Long custom map name](../build/coop-host-layout-2026-12-23/coop-long-name.png)
- [Native frontend capture](../build/coop-host-layout-2026-12-23/main-frontend/setup.bmp.host-coop.png)

Build, regression and preservation results are recorded in
[the validation report](coop-host-layout-validation.json), with fresh logs,
capture source and before snapshots under `build/coop-host-layout-2026-12-23`.
These are hidden-window/native capture checks, not physical-display or LAN
observations. This cosmetic change makes no new performance or sanitizer claim.
