# Menu labels, list space and persistent enemy bodies

Extras now labels the balance choice **Enemies**, with **Original / Classic**.
The previously requested **Weapons: Original / Enhanced** presentation is also
included in the rebuilt game. German and French labels use the corresponding
short names and existing Classic translations. Stored settings and difficulty
behavior are unchanged.

The base single-player Select Level screen omits its Serious Sam Advance
subtitle. Custom campaign titles remain. All seven scrollbar indexes show seven
rows, with a 112-pixel bar starting at y=40; bars are hidden for seven or fewer
items. Drawing, pointer bounds, page movement and thumb calculations share the
viewport size. The original six-level chapter navigation and separate six-row
mod-ordering page remain intact. Bottom-row text ends before the y=144 status
line. Twelve offscreen menu captures are in the evidence directory.

## Corpse behavior

The disappearance bug was in `ssa_native_game_bind_audio`: binding, rebinding or
unbinding audio cleared `spawn.before_release`, which captures enemy bodies when
their simulation slots are released. Audio binding now preserves that observer.
Native teardown disables it before releasing actors and resources.

The local Keep corpses preference now applies without an arena-mode exclusion.
Only dead enemy types 0xcd through 0xd8 with a visible completed body are eligible;
player bodies are excluded. Per the user's clarification, deathmatch and co-op
player bodies still disappear on respawn. The respawn implementation is unchanged.

Retained bodies remain detached rendering snapshots. Live actor slots, collision,
AI, defeat notifications, canonical blink flags and peer state remain unchanged.
The existing limit is 1,024 enemy bodies per level; additional bodies are not
retained after that limit. Disabling the setting clears snapshots, and level
teardown resets them. Invisible/exploded enemies do not acquire artificial bodies.
All renderers and the fixed simulation schedule remain intact.

## Validation

- Main and no-Vulkan Release games and focused checkers rebuilt successfully.
- Native menu checker: 76,648 checks, 10,827 frames, three languages on each build.
- Shared list checker: seven pages, empty/short/full catalogs, seven/eight-item
  scrollbar threshold, pointer selection of the seventh row, keyboard/wheel/
  track navigation, unlocks, draw purity and unchanged committed host selections.
- Corpse checker: 10,086 main checks, 10,079 no-Vulkan checks. Exercises actual
  enemy death/release with the setting off/on in solo and an original co-op
  session, audio bind/unbind/rebind, 720 further persistence ticks, reusable live
  slots, Software/Vulkan image differences and GBA actor projection. Vulkan
  reported no validation errors. Arena player respawn leaves no retained body.
- Co-op respawn checker: 11,940 checks on each build. Opposite local corpse
  preferences preserve peer digests; respawn clears the player's dead state and
  retained snapshots contain only enemies. Existing unsafe-spawn cases remain.
- Seven focused main CTests pass: multiplayer_menu, native_corpses,
  coop_respawn_input, native_arena, native_settings, audio_cleanup and
  audio_cleanup_frontend. The no-Vulkan build has BUILD_TESTING disabled, so its
  three relevant checkers were run directly after CTest reported no tests.

Initial fixture failures are retained. The unlock test previously relied on a
six-row list scrolling its first visible index to six; it now asserts the new
maximum index five, then navigates down to the same locked level six. The first
co-op corpse fixture reused a solo-only enemy-type override, which failed strict
co-op validation at tick zero. Keeping that enemy's authored type fixes the
fixture without changing any production validator or weakening assertions.

Evidence: `build/menu-corpses-2026-12-26/`, including before sources/executable,
task-only diff, build/test logs, failed fixtures, captures and final hashes.
Historical audits remain unchanged. This focused validation makes no full
campaign, physical display/LAN/listening, sanitizer or new FPS claim.
