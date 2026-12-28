# Achievement icon polish — 2026-12-27

Updated exactly the ten requested native pixel icons in `src/achievement_icons.inc`:

- 06: a larger Sam portrait and thinner twin shotgun barrels.
- 08: a gold trophy cup.
- 10: an open dark coat over Sam's white shirt and jeans.
- 11: a single red sneaker in side profile.
- 14: Sam in shadow with two glowing eyes.
- 16: the cannon alone, with shaded metal, bands and a thick muzzle rim.
- 18: a more detailed three-quarter gorilla face.
- 20: a small isometric chip with metal pins.
- 21: a pistol with a drooping, downward-curving barrel.
- 24: a larger clock overlapping the trash can's front rim.

The icons retain the existing eight-color palette and native 14×14 interiors with
one-pixel frames. The frame, scaling, hidden placeholder and dimming code is
byte-identical to the before snapshot. The other fourteen active icons, including
09 and 23, are unchanged. Achievement names, descriptions, IDs, progress rules
and triggers are unchanged; no production file other than the icon include changed
in this pass. This task makes no gameplay, audio or renderer behavior changes.

Both Release game executables and achievement menu checkers rebuilt successfully.
Each menu checker passed 5,248,266 checks, producing 85 captures, all 24 shared
icons and eight identical hidden placeholders. The 85 captures match exactly
between the main and Vulkan-disabled builds. Every exported native review icon
matches its in-game toast crop, and the fourteen unaffected exported icons match
the previous review byte-for-byte. All six root profile files retain their
pre-task SHA-256 values.

The updated review includes all 24 icons, including revealed secrets, and revised
explanations for the ten changed designs:
`build/achievement-icon-polish-2026-12-27/review/achievements.html`.

Before/after sources and binaries, initial designs, the revised contact sheet,
build logs, captures, profile hashes and validation are preserved in
`build/achievement-icon-polish-2026-12-27`. Machine-readable results are also in
`analysis/achievement-icon-polish-validation.json`. Verification covers the native
menu fixtures and exported artwork; no physical-display or performance claim is
made.
