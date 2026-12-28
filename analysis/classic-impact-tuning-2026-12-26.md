# Classic impact tuning - 2026-12-26

Revision 7 responds to the user's playtest feedback: werebull kicks were too weak, and kamikazes should keep their original health while damaging each other more strongly.

- Werebull external X/Y kick components are doubled before inverse-size scaling and the existing 96-unit component cap. Direction retains the SE1-derived contact-normal plus lateral pattern. A standard player's centred kick is about 26.66664 units/tick outward and 40 sideways, versus 13.33331 and 20 previously. No vertical component is added, including on lethal hits. Existing replacement rather than stacking, damage/hurt gates, anchored bosses, collision subdivision, damping and respawn clearing remain.
- Newly activated kamikazes have their original 30 HP again. The crosshair maximum is also 30. Normal weapon damage is unchanged; a 20-damage hit at Normal leaves 10 HP.
- A kamikaze explosion deals twice its attenuated damage to another non-player kamikaze only. The full inner blast therefore deals 60 rather than 30 before the existing difficulty-specific received-damage multiplier. Distance falloff, walls/portal visibility, vertical range, overlapping-hit handling and once-only death guards remain. Player and other-enemy explosion damage retain their previous values. The doubling saturates instead of overflowing.
- The existing explosion impulse formula consumes the applied damage, so the mutual blast bonus also produces the corresponding square-root increase in the struck kamikaze's impulse. Other explosion profiles and all projectile behavior remain unchanged.

These are deliberate gameplay adjustments to the prior horizontal SE1 adaptation, not claims of exact SE1 tuning. All six current Classic difficulties in singleplayer and host-controlled co-op use the changes.

## Compatibility

New descriptors SSACSP11/SSACOR09 bind revision 7. SSACSP10/SSACOR08 retain revision 6's weaker werebull kicks and 20-HP kamikazes; revision 5 and earlier meanings are also preserved. Shared predicates retain the revision-6 werebull path and the revision-5+ kamikaze blast shape, while the old health override is limited to revisions 5/6. Guest matching recognizes the preceding revision with a distinct identity. Existing blast fields remain in canonical digests; no entity, saved-setting, command or transport field was added. Co-op peers need the updated build for new sessions.

## Validation

The werebull fixture compares the new standard-player impulse directly with revision 6, checks inverse size, directional contacts, replacement rather than stacking, vertical-state preservation, lethal sprite movement, actual charge contact, all six difficulties, both co-op observers/FF settings and respawn clearing. Its live legacy cases still cover the prior revisions.

The kamikaze fixture checks 30-HP activation and crosshair maximum, unchanged ordinary direct-hit damage, doubled mutual falloff values, unchanged damage to a player and another enemy type, overlapping partial hits, blocked/partial portals, vertical range, once-only kill counts and four-body chains. Chains cover all six difficulties, both actor orders, singleplayer and co-op observers with both FF settings. Prior revision health and chain behavior remain control cases.

The blast regression covers the unchanged shared explosion momentum and original/custom co-op descriptor round-trips. Broader balance, corpse and native co-op frontend checks, final main/no-Vulkan builds, and Linux ASan/UBSan/leak results are recorded in the companion validation JSON. Before/after sources/executables and fresh logs are under build/classic-impact-tuning-2026-12-26; the preceding werebull archive is verified unchanged.

No renderer/audio/installed artwork/assets/save changes, new FPS, physical display/LAN/listening, whole-campaign acceptance or full-engine sanitizer claim is made.

Final results: main and no-Vulkan Release builds each pass 12,332 werebull, 15,837 chain and 7,899 blast checks. Main balance passes 4,378,353 checks, corpse regression passes 10,086, and the complete co-op frontend passes. Linux ASan/UBSan/leak runs pass all four suites. The no-Vulkan broader balance/corpse/frontend executables were rebuilt; those broader fixtures were run on the main build.
