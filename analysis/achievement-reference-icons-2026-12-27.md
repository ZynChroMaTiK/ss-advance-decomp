# Achievement reference icons

Redrew 22 active achievement icons around their existing title references.
Menu icons 09 (Double the Gun, Double the Fun) and 23 (Pencil Erasers) remain
byte-identical. Retired icon entries are unchanged. Only
`src/achievement_icons.inc` changes production code/data.

The artwork stays in the existing native 14×14 interior format, with the same
eight-color palette and one-pixel frame. The drawing function, dimming, shared
hidden question-mark placeholder, scaling, title text, descriptions, IDs,
unlock logic, persistence and gameplay are unchanged.

The redesign includes the collecting ball, Egyptian dance pose, Maximus's
outstretched arms, buddy detectives, crowned Duke, Matrix gun racks, red racer,
hitchhiking thumb, shutter shades/white jacket, four-eyed Collector, chainsaw
arm, ruined Statue of Liberty, Gandalf, Harambe memorial, hooded lightning
caster, tracker CRT, blank cartridge, shop window and clock in a wastebasket.
All 22 individual concepts and exact native rows are recorded in
`build/achievement-reference-icons-2026-12-27/icon-designs.json`.

Both Release games rebuilt. Each native menu checker passes 5,248,266 checks
and produces 85 captures; all captures match between the main and no-Vulkan
builds. The review's 24 icon exports match their in-game notification pixels.
The two protected notification captures and all eight concealed detail captures
also match the previous build exactly. Six user profile hashes are unchanged.

The full review is
`build/achievement-reference-icons-2026-12-27/review/achievements.html`.
Keep its before/after binaries, original pixel grids, initial preview and
final-pass evidence. Validation is recorded in
`analysis/achievement-reference-icons-validation.json`. This was an asset
change; no new gameplay, FPS, physical-display or LAN claim is made.
