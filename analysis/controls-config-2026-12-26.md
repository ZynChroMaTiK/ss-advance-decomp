# Configurable controls — 2026-12-26

Options now includes Controls. It provides keyboard/mouse bindings, controller
bindings, controller settings, mouse sensitivity/inversion, and reset actions.
The six Options rows retain the large centered font; the logo fits above them.
Binding lists use the existing seven-row viewport and conditional scrollbar.

Each of 27 actions has two keyboard/mouse slots and one controller binding.
Assigning an input removes its previous assignment. Escape cancels capture;
capture also expires after ten seconds. Controller capture waits for neutral
input first, so its opening confirmation cannot accidentally become the binding.
Delete clears either kind of binding; X/Square clears a controller binding when
not capturing. Menus retain fixed navigation so users can repair any gameplay
mapping. Esc, F5, F11 and Alt+F4 retain their safety/window functions.

Controller settings include enable, automatic/device 1–4 selection, independent
horizontal/vertical look sensitivity, dead zone, inverted look, swapped sticks,
and automatic/Xbox/PlayStation labels. Device names and connection status appear
on controller pages. No physical controller is required to edit keyboard controls.

## Shared input path

`src/controls.c` owns the portable action vocabulary, defaults, binding conflicts,
normalized pad state, dead zones, response curves, source aggregation and file
encoding. `platform/win32/game_controls.inc` translates physical input into the
existing canonical session events. Singleplayer and deathmatch retain their
native input runtime; co-op retains the checked owner's input admission. Weapon
cycling, single/dual Colt selection, reload/respawn and pause reuse those handlers.
Host rules still gate gameplay features. Bindings are always local preferences.

Keyboard, mouse and controller holds are combined before generating action
edges. Releasing one source does not cancel another source holding the same
gameplay action. Focus/overlay changes block held input until release and discard
partial wheel/analog accumulators. Hotplug instance changes similarly block
already-held controller buttons. Raw mouse inversion handles the signed minimum
without overflow. System key messages support Alt bindings while preserving
Alt+F4.

Controller polling runs before the singleplayer/deathmatch/co-op loop split,
at most once per four milliseconds using QPC, without sleeping or changing render
deadlines. A millisecond-clock fallback is retained if QPC is unavailable.
Analog look integrates elapsed time with fractional-count carry and compensates
for mouse sensitivity. A delayed poll is capped at 50 ms to avoid a large camera
jump. Stick movement feeds the existing digital movement commands; it does not
introduce analog movement fields or change the 60 Hz simulation/network formats.
All three renderers keep their existing aim restrictions and presentation paths.

## Platform and persistence

The Windows backend uses SDL 2.32.10's controller/joystick subsystems only. It does
not initialize SDL video or audio, pump the game's native message queue, or take
over presentation/audio ownership. It polls standardized controller buttons,
sticks and triggers, reports Xbox/PlayStation family labels, supports device
selection and disconnects, and drains its controller notifications.

The official VC development package is pinned by URL and SHA-256 in
`third_party/SDL2/REVISION`. Its headers, x64/x86 import libraries/runtime DLLs and
license are included. CMake copies the matching DLL beside affected executables;
the release allowlist includes the runtime, license and revision notice.

References: [SDL controller update](https://wiki.libsdl.org/SDL2/SDL_GameControllerUpdate),
[controller events](https://wiki.libsdl.org/SDL2/SDL_GameControllerEventState),
[subsystem initialization](https://wiki.libsdl.org/SDL2/SDL_Init), and
[virtual joystick fixtures](https://wiki.libsdl.org/SDL2/SDL_JoystickIsVirtual).

`controls.dat` is a separate, fixed 192-byte SSACTL01 record with explicit field
encoding, reserved-byte checks and CRC32. A custom `--save-file` uses
`<save-path>.controls`. Reads preserve the destination on malformed/truncated data;
writes use a unique temporary file, flush and atomic replacement. Existing
settings, profile, mod, campaign and network formats are unchanged.

The normalized pad/action layer is suitable for a future Vita backend. No Vita
executable, SDK integration, touch controls or physical Vita validation is included.

## Validation and limits

See `controls-config-validation.json` and `build/controls-config-2026-12-26` for
final build/check results, menu captures, before/after files and retained diagnostics.
New checks cover serialization/corruption, conflicts, combined holds, focus,
dead zones, inversion, capture/cancel/timeout, scrolling, atomic persistence,
virtual Xbox/PlayStation devices, and injected frontend input. Stick look is
compared at 30/60/120/240/1000 update rates. The real multiplayer fixtures also
exercise remapped deathmatch scoreboard holds and co-op weapon commands.

Physical Xbox/PlayStation hardware, USB/Bluetooth driver combinations and Vita
remain manual validation work. Hidden/injected windows and virtual devices are
not a physical display/input claim. Portable component sanitizers are not a
full-engine sanitizer claim. No FPS, LAN, listening or campaign acceptance claim
is made by this controls change.

Final checks pass: all 49 main CTests; seven direct no-Vulkan suites; both
controlled co-op frontends; 76,990 native menu checks per build; 6,201 portable
controls checks; 907 controls-menu checks; 117 virtual-device checks; and 89
frontend controls checks, including QPC polling with an unchanged coarse clock.
The no-Vulkan build has BUILD_TESTING disabled, so its empty CTest discovery was
not counted as acceptance; its suites were invoked directly.

The main complete build passed before the final QPC-only refinement. The game
and controls/deathmatch/co-op frontend targets were rebuilt after that refinement
in both configurations. The co-op test-only focus setup fix was then rebuilt and
validated in both. SDL's x64 DLL import table references Windows system libraries.
525 protected inputs and 121 prior sealed stationary-kamikaze artifacts match.

Initial diagnostics remain archived. They include an include-order compiler
error, a scroll-test expectation corrected to the existing viewport behavior,
and the first sanitizer invocation's repeated fatal-signal output. The latter
was stopped; a fresh non-PIE O1 ASan/UBSan/leak build passed all 6,201 component
checks, without establishing the initial runtime failure's cause. New multiplayer
probes also needed explicit neutral scoreboard state and restored focus after
an intentional F11 focus release. These are fixture setup repairs; their original
command/scoreboard assertions remain intact and final runs pass.
