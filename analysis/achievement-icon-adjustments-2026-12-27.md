# Achievement icon adjustments

Updated menu icons 06, 10, 11, 12, 14, 16, 18, 19, 20 and 21. The user
confirmed that the alien recolor applies to 14, not 13. All fourteen other
active icons, including 09 and 23, remain byte-identical.

- 06: side-by-side double-barreled shotgun muzzle.
- 10: Sam's white bomb T-shirt and jeans between gun racks.
- 11: red running sneakers with white soles and speed streaks.
- 12: renamed **I'm Doing My Part!**, with a saluting Starship Troopers recruit.
  The zero-frag deathmatch requirement and saved ID 25 are unchanged.
- 14: charcoal/grey Collector body, yellow-white eyes.
- 16: handheld cannon alone, informed by the original HUD weapon sprite 75.
- 18: full gorilla portrait, replacing the small halo-framed face.
- 19: enlarged Prion biohazard symbol, using the public-domain geometry already
  present in `assets/classic-hud/biohazard-reference.svg`.
- 20: tracker rows, row numbers, note field and hex digits. This is a silent
  UI illustration, with no music data or audio changes.
- 21: an empty revolver with an open cylinder, replacing the upright cartridge.

The existing eight-color palette, 16×16 dimensions, one-pixel frame, hidden
placeholder, dimming and drawing code remain unchanged. Only
`src/achievement_icons.inc` and the single title in `src/achievements.c` change
production data. Gameplay, achievement unlock rules, IDs and persistence are
unchanged.

Both Release games rebuilt. Menu checks pass 5,248,266 assertions per build;
all 85 captures match across builds. All 24 review icons match their native
notification captures, and the review includes updated explanations. Six user
profiles remain unchanged. Before/after binaries, the initial preview and final
evidence are retained in `build/achievement-icon-adjustments-2026-12-27`.

Review: `build/achievement-icon-adjustments-2026-12-27/review/achievements.html`.
Validation: `analysis/achievement-icon-adjustments-validation.json`.
