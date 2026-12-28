# Classic HUD NETRICSA count offset ? 2026-12-27

Moved only the unread-entry digits two native HUD pixels right: the shared number origin changes from left+10 to left+12. The inbox sprite, backing plate, vertical position, spacing, blink phases and animation positions are unchanged. Only src/classic_hud.c changes in production.

Both Release game executables and Classic HUD checkers rebuilt. The existing checker, invoked with ROM and capture directory, passes394,368 checks and409 draws in both builds and in the preserved before executable. All58 captures match between builds. Against the baseline,21 images are identical and37 differ only at the count digits; no frame or other HUD pixels move. All seven protected profile/ROM hashes match.

Before/after source and executables, logs, captures, scoped patch and detailed comparison bounds are retained in build/classic-netricsa-count-offset-2026-12-27. No tests were changed. The earlier no-capture invocation failure remains historical; this task uses the checker's capture path. No physical-display, full CTest, sanitizer or FPS claim.
