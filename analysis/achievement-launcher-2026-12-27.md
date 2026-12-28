# Achievement 10 launcher and Tommygun — 2026-12-27

Achievement 10, Guns. Lots of Guns. (stable ID 15), now shows a rocket launcher
above a Tommygun. The handgun and shotgun are removed. The launcher has a broad
dark muzzle, shaded tube, red body band and grips; the Tommygun retains its drum
magazine and wooden stock. The existing palette and one-pixel frame are unchanged.

Both `src/achievement_icons.inc` and the editable source
`assets/achievements/icons/10-guns-lots-of-guns.png` are updated, along with the
working overview and new review explanation. The other 23 icons, all catalogue
text and unlock rules, palette and icon-rendering code are unchanged.

Main and Vulkan-disabled Release game/menu builds pass. Both menu checkers pass
5,248,266 checks, with exact equality across 85 captures. All 24 review exports
match native toast captures; editable icon 10 matches its export. The other
23 editable and exported icons are unchanged. Six root profiles retain their
before hashes.

Before/after sources and binaries, enlarged preview, build logs, captures and
review are in `build/achievement-launcher-2026-12-27`. Its review is
`review/achievements.html`. Machine-readable results are in
`analysis/achievement-launcher-validation.json`. Earlier evidence is preserved.
This artwork-only change makes no gameplay, physical-display or performance claim.
