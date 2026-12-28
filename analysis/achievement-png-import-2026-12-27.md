# Import authored achievement PNGs — 2026-12-27

Imported all 22 active PNGs from `assets/achievements/icons` into the native
achievement artwork. Nineteen interiors differ from the previous build; the
other three already matched. This includes the user's latest `15-groovy.png`
save received during the task. Every in-game revealed icon matches the supplied
16×16 PNG pixel-for-pixel, including its existing frame. No resizing, palette
quantization, image generation or replacement artwork was applied. The source
PNGs remain byte-identical to the final input snapshots.

Added `scripts/import-achievement-icons.py` for this explicit import workflow.
It matches the manifest to active saved IDs, validates every input before writing,
and rejects dimensions other than 16×16, animation, off-palette colors, non-opaque
pixels and changes to the shared one-pixel frame. It embeds only changed pixel
rows and records their PNG provenance. `--check` compares without changing the
source; optional JSON reports record input hashes. Seven isolated cases verify
read-only checks, rejection of a bad last input before any source write, exact
valid import and preservation of the authored PNGs. There is no automatic import
at startup or during ordinary CMake builds.

Both main and Vulkan-disabled Release game/menu builds pass 4,882,685 menu checks
each. All 79 captures match cross-build. All 22 review icons match native toast
crops and the source PNGs exactly; the eight concealed detail captures remain
identical to the previous build. A final importer check reports no pending changes.
The catalogue, unlock logic, saved IDs, palette, frame, dimming and hidden-icon
rendering are unchanged. Six root profiles retain their initial hashes. The two
retired achievements remain retired.

The initial 18-icon import and builds are retained. Its final input-hash check
observed a concurrent update to `15-groovy.png`, which the user then confirmed.
That edit was imported in a fresh final pass, with the earlier sources, binaries,
test cases and diagnostic preserved. Final input snapshots, logs, binaries, exact
captures, a labeled overview and review are in
`build/achievement-png-import-2026-12-27`. The updated review is
`review/achievements.html`; machine-readable results are also in
`analysis/achievement-png-import-validation.json`.

This work changes embedded artwork and adds an authoring utility/documentation.
It makes no gameplay, audio, physical-display, sanitizer or performance claim.
