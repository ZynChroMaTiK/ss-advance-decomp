# Achievement 10 composition — 2026-12-27

Achievement 10, Guns. Lots of Guns. (stable ID 15), now places a single weapon
rack on the left and a larger Sam on the right. The rack holds a long gun and
a smaller handgun. Sam has a larger face with sunglasses, an open dark coat,
a white bomb-emblem shirt, jeans and red shoes. The existing eight-color palette,
14×14 artwork area and one-pixel frame are retained.

Both the embedded artwork in `src/achievement_icons.inc` and the editable
`assets/achievements/icons/10-guns-lots-of-guns.png` are updated. The working
directory's overview is rebuilt from its PNGs, without modifying the other
23 icons. The prior skull design for 01 remains intact. The fresh review also
updates icon 10's explanation; titles, descriptions and unlock rules are unchanged.

Main and Vulkan-disabled Release games and menu checkers rebuilt successfully.
Each checker passed 5,248,266 checks with 85 captures, which match exactly between
the builds. All 24 exported icons match native toast captures; the editable PNG
for 10 matches its export, and the other 23 exports and editable PNGs are unchanged.
The palette, icon rendering, catalogue and all six root profiles remain unchanged.

Before/after files and binaries, enlarged preview, build logs, native captures,
profile hashes and the updated review are in `build/achievement-arsenal-2026-12-27`.
The review is `review/achievements.html` under that directory. Machine-readable
results are in `analysis/achievement-arsenal-validation.json`. Historical evidence
is preserved. This artwork-only change makes no gameplay, physical-display or
performance claim.
