# Achievement 01 skulls — 2026-12-27

Achievement 01, I See Dead People (stable ID 2), now shows three skulls: two
small rear skulls and one larger foreground skull. The native 14×14 interior
uses the existing ivory, grey and dark colors within the unchanged one-pixel
frame. Both `src/achievement_icons.inc` and the editable source
`assets/achievements/icons/01-i-see-dead-people.png` contain the new design.
The editable-directory overview and the fresh review also reflect it.

The other 23 current icons are unchanged, including any editable PNG bytes.
Names, descriptions, IDs, unlock rules, palette, frame, locked presentation
and icon-rendering code remain unchanged. All six root profiles retain their
before hashes. Historical icon exports and reviews were preserved.

Main and Vulkan-disabled Release games and menu checkers rebuilt successfully.
Each checker passed 5,248,266 checks and produced 85 captures, with exact
cross-build equality. All 24 review exports match in-game toast crops; the
new editable PNG also matches exactly. The prior 23 exported icons match.

Before/after files and binaries, initial design, enlarged preview, build logs,
native captures and validation are in `build/achievement-skulls-2026-12-27`.
The full updated review is `review/achievements.html` beneath that directory.
Machine-readable results are in `analysis/achievement-skulls-validation.json`.
This was an artwork-only change; no gameplay, physical-display or performance
claim is made.
