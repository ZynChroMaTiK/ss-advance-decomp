# Achievement popups in menus ? 2026-12-27

Menu frames now compose the same cached achievement layer as gameplay after RGB conversion. Main, Options, Settings, player setup, multiplayer lobbies and achievement lists use the existing foreground, animated background, 3500 ms lifetime and FIFO. Moving between a menu and gameplay does not restart the active notification or duplicate pending awards. Modal intermission/leave confirmations retain their previous suppression.

Only platform/win32/game.c and platform/win32/game_achievements.inc change production behavior. No changes to unlock conditions, icons, save formats, simulation, clocks, audio or renderers. Original menu RGB555 data and draw state remain intact. The completed frame stays DISPLAY_NATIVE for menus, including after Vulkan gameplay.

Validation: tracker 17,810, storage 62 and menu 4,882,685 checks per build. Frontend passes 11,959,473 checks with Vulkan and 6,600,961 without. Seven menu pages at two animation phases have exact captures across GBA/Software/Vulkan. Tests cover popup bounds, unchanged menu pixels/state, queue advancement, expiry, menu/gameplay continuity and no extra GPU materialization/readback. All 79 prior menu captures remain exact; 79 menu and 86 frontend captures match across builds. A Settings popup capture was visually inspected.

Both frontend checkers and the no-Vulkan game are rebuilt. The main game link is currently blocked by the running executable; initial and retry linker logs are preserved. Finish that link after the game closes. No physical-display/manual-input, FPS, network or full-engine sanitizer claim.

Evidence and before/after files: build/achievement-menu-popup-2026-12-27. The root achievements.dat changed during the running user session and was retained; five other profiles and all achievement authoring assets match. Storage tests use a temporary path, while frontend tests keep persistence disabled. Historical evidence is untouched.

Final link completion: the main game was successfully rebuilt after closure during the subsequent achievement-list cleanup. Both changes are included. See build/achievement-list-cleanup-2026-12-27/main-game-build.log and its archived executable. The earlier lock diagnostics remain preserved.
