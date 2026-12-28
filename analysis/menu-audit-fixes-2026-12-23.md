Menu audit fixes — 2026-12-23

Completed the first stage of the [rendering/menu audit](render-menu-refactor-audit-2026-12-23.md): the two reproduced menu defects. Rendering and structural refactors remain separate work.

Deathmatch Host now validates its local port and game/player settings independently of the unused Join address. `ssa_multiplayer_host_valid` validates a temporary configuration with a local address; the existing complete validator and serialized configuration format are unchanged. Join still rejects invalid IPv4 addresses, and Host still rejects invalid ports and player limits.

The Windows frontend also commits the edited host rules, counts and port when the Join address is unfinished. It leaves that edit in the current menu and retains the previous valid saved address in the persisted configuration. If no valid prior address exists, the persistence copy uses loopback. This avoids accepting Host in the UI but silently launching with older host settings. The internal direct host path still supports its existing port-zero fixtures; ordinary menu validation continues to reject zero.

Removed the obsolete “This player's display only” footer condition. Selecting Player config now leaves the footer clear; selecting Arena selection preserves the selected arena title. Status text retains priority. [Before/after captures](../build/menu-audit-fixes-2026-12-23/footer-before-after.png) show the original on the left and corrected output on the right. Only pixels inside x65..173/y140..147 change in the two affected captures; the arena-title control capture is identical.

Four production files changed: `include/ssa/multiplayer_config.h`, `src/multiplayer_config.c`, `src/menu_multiplayer.inc` and `platform/win32/game_multiplayer.inc`. Two existing tests gained coverage. The game executable was rebuilt in `build/native-windows/Release/ssa_native_game.exe`; a fresh SSA_VULKAN=OFF build is retained under the dated evidence directory.

Validation completed:

- Main Release and fresh no-Vulkan game/menu/frontend/presentation builds pass.
- Menu regressions cover an unfinished address entered through Join, navigation to Host, successful hosting, invalid ports/counts, return to Join with rejection, and subsequent valid Join. The host-only validator also accepts an irrelevant unterminated address without changing the complete validator's rejection.
- Four footer comparisons cover catalogs absent/present and status text absent/present.
- Hidden native frontend tests pass in both builds, including edited host rules/port, saved-address persistence, invalid Join rejection, cancel/rejoin, 300 synchronized ticks, local pause, resize/resume/quit and disconnect. Main also passes 64 resident arena rendering checks.
- Native presentation tests pass 1,136 checks/6 cases/64 frames/24 CPU-to-Vulkan uploads; no-Vulkan passes 700 checks/4 cases/36 frames.
- Fresh custom-arena fixtures pass capacity rejection, cancel/rejoin, immutable map ownership and two 180-tick matches. The replacement-content frontend check passes, including the three renderers.
- All 38 current Release CTests pass. A copy of the generated test definitions changes only working/artifact directories, keeping binaries, assertions and timeouts intact. This preserves earlier captures and logs.

Two diagnostic failures are retained. The new menu test initially tried to initialize an already initialized menu; its independent fixture is now cleared before initialization. The first custom-arena run rejected an older package at initial admission; freshly compiled fixtures pass without changing admission code or assertions. The earlier audit's reproducer and reports remain untouched.

Protected assets, saves, ROM, GBA/Software/Vulkan rendering, fixed simulation timing, projectile repairs, audio cleanup ownership, static `App` and wire formats are preserved. No new FPS, physical display/LAN, listening, sanitizer or full campaign acceptance claim is made. Integrity counts and artifact hashes are in [the validation report](menu-audit-fixes-validation.json).

Next in the audit plan is multiplayer row/editor metadata and read-only list drawing, followed by explicit frame ownership and render requests. This patch does not perform those broader refactors.
