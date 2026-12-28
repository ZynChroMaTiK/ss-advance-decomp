# Achievement 10 Matrix composition — 2026-12-27

Achievement 10, Guns. Lots of Guns. (stable ID 15), restores the Matrix-inspired
composition. A larger Sam occupies the left side, wearing sunglasses and an open
dark coat over his white bomb-emblem shirt, jeans and red shoes. A single weapon
rack occupies the right side. The earlier detailed Sam/rack artwork is reused
with its two subjects repositioned; the standalone launcher/Tommygun composition
is replaced. The native dimensions, palette and one-pixel frame are unchanged.

Updated `src/achievement_icons.inc`, the editable
`assets/achievements/icons/10-guns-lots-of-guns.png`, the working overview and a
fresh review with an updated icon explanation. All other 23 icons, catalogue
strings, IDs, unlock rules and rendering code are unchanged.

Both Release game/menu builds pass, with 5,248,266 menu checks each. All 85 captures
match between the main and Vulkan-disabled builds. All 24 review icons match
native toast crops, and editable icon 10 matches its export. The other 23 embedded
and review icons are unchanged. Six root profiles retain their before hashes.

The initial asset comparison detected an external edit to editable icon 21 during
the task. Its PNG is preserved unchanged from that observed edit, snapshotted and
recorded in `external-edits.json`; it is neither imported into this build nor
reverted. The other 22 editable PNGs match their before hashes. The first validation
failure and report are retained alongside the corrected validation.

Evidence, before/after sources and binaries, captures, enlarged preview and review
are in `build/achievement-matrix-right-2026-12-27`. The review is
`review/achievements.html` beneath that directory. Machine-readable results are
in `analysis/achievement-matrix-right-validation.json`. Historical evidence is
preserved. This artwork-only change makes no gameplay or performance claim.
