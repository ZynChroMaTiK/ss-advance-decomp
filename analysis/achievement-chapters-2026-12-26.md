Chapter and individual boss achievements (2026-12-26)

Replaced Groovy!, Sam I Am, You May Be Big, But I'm Serious and Another Serious Encounter with four specific awards. The catalogue still contains 16 entries:

- Sand, Sweat and Shells: complete all six original Egypt levels.
- When in Rome...: complete all six original Rome levels.
- No More Riddles: defeat the Syrian Sphinx.
- Bad Dog!: defeat Wolfiator.

Chapter awards work in singleplayer and original-campaign co-op. They use separate six-bit subsets of the existing base-level mask; custom levels and repeatedly completing one map cannot fill a chapter. Boss awards use enemy-type bits 10 and 11, independently, and retain shared co-op kill credit. Chapter completion never substitutes for a boss kill and vice versa. The boss names were verified against original ROM NETRICSA labels 112/113; the chapter split matches the original story transitions at levels 0/6/12.

New IDs 28?31 are appended; retired IDs 4/5/22/24 stay reserved. Existing achievement files retain their SSACHV01 64-byte layout, old bits and dormant counters. Opening a valid profile refreshes milestones from its recorded achievement progress, so previously recorded chapter completions and specific boss kills credit the appropriate new awards. Generic old award flags alone are insufficient. This does not import old campaign-save progress, and opening a profile does not write it. Changes are saved later through the existing atomic, nonblocking, delta-merged path. The now-unused total-level counter no longer increments; its old serialized slot is preserved.

Four new badges extend the native code icon set: pyramid, Roman arch, sphinx headdress and armored wolf. Each retains the 16?16 bronze frame, shared eight-color palette and existing 1?/2? rendering. No external bitmap or game asset was replaced. The five-row list, transparent NETRICSA notifications and device overlay path are unchanged.

Both Release games and all ten focused Windows checks pass. Core coverage includes all 16 unlocks, both chapter masks, custom/deathmatch exclusions, replay boundaries, separate boss credit, old profile bytes, new bit 31, stale generic flags and merged progress. Native frontend fixtures use controlled base co-op completions and boss counter injections through the real read-only observer, and check GBA/Software/Vulkan notification rendering without forced GPU readback. Storage checks verify that profile opening credits recorded progress without writing and subsequent atomic saves preserve old data. Linux ASan/UBSan/leak tracker and menu component checks pass.

All 53 current image triplets match across Linux/main/no-Vulkan. All 36 detail/toast images for the other 12 achievements match their prior versions. All 527 protected inputs and 1,428 prior sealed evidence files are unchanged. See build/achievement-chapters-2026-12-26 for before/after sources, executables, logs and captures. The icon-only preview avoids the existing forced-unlocked fixture's artificial zero counters. seal.py --check is read-only. This is focused achievement/UI/storage/render/component validation, not a full suite, campaign playthrough, physical display/input or FPS claim.
