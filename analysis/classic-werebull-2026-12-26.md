# Classic werebull horizontal kick - 2026-12-26

Classic revision 6 applies an SE1-style horizontal contact kick on all six difficulties, in singleplayer and co-op. It uses the existing size-scaled body momentum integration, including lethal-hit sprites, collision substeps, decay and respawn clearing. The old player impulse event is suppressed for these hits to prevent a second shove.

## Reference and horizontal adaptation

Croteam's [Werebull.es](https://github.com/Croteam-official/Serious-Engine/blob/master/Sources/EntitiesMP/Werebull.es) applies a front-contact kick consisting of 10 m/s along the contact normal, an additional 15 m/s toward the corresponding local side, and a vertical launch. Its [KickEntity helper](https://github.com/Croteam-official/Serious-Engine/blob/master/Sources/EntitiesMP/Common/Common.cpp) multiplies that vector by 100/target mass and replaces the target's velocity. These are separate from the explosion square-root damage curve. The local source references are archived, and the upstream versions were checked as well.

The user explicitly requested horizontal-only knockback. The new werebull path therefore omits the vertical component entirely, including for fatal hits. It approximates SE1's model collision plane with the circle contact normal from the two bodies' centres, and uses the werebull's current facing to choose the local side. Rear contacts do not add kick. A centred contact selects the positive local side as SE1 does.

With the existing mapping of 64 world units per metre at 60 Hz:

`horizontal velocity = (10 * contact_normal + 15 * local_side) * 64/60 * 100/estimated_mass`

The estimated mass uses the established collision-radius times height proxy: a radius-32/height-120 enemy has mass 100; a radius-32/height-100 player has mass 80. Cosmetic sprites do not define this mass. Fixed-point arithmetic and a 96-unit component cap keep the result deterministic and bounded. A standard player at a centred contact receives approximately 13.333313 units/tick away from the werebull and 20 sideways. Doubling a collision dimension halves those components.

The new kick replaces the existing external X/Y momentum instead of adding it again. It shares eligibility and damage application with explosion momentum: pending-dead bodies are excluded, eligibility is captured before the lethal hit, and bosses remain anchored. Converted werebull-to-enemy contact uses the same scoped melee path. Player and enemy hurt/damage gates and Prion allegiance exclusions retain their prior behavior.

This is a horizontal adaptation of SE1's contact kick, not a full werebull AI or physics port. Existing Advance contact damage (20 before difficulty/armor), attack scheduling, hurt immunity, steering and difficulty movement rules remain. The separate SE1 horn animation/vertical toss and its contact cooldown/mass-based charge termination are not introduced. Ordinary gravity still runs; no new vertical velocity or displacement comes from the kick. Existing 7/8 damping and wall-safe four-unit substeps remain.

## Shared code and compatibility

The inverse collision-size scale is now shared by explosions and werebull kicks. Existing explosion coefficients are algebraically unchanged, and the measured explosion cases remain identical. Kamikaze health/blast rules continue for revisions 5 and 6.

New Classic custom/base campaign descriptors use SSACSP10/SSACOR08. SSACSP09/SSACOR07 preserve revision 5, including its former werebull shove, and earlier versions retain their meanings. Guest matching probes both old and new rules. The existing momentum fields are digested for revisions 3 through 6. No entity, saved-setting, command or transport field is added. New physics requires updated co-op peers.

## Validation and diagnostics

The focused test checks the SE1-derived magnitude, front/left/right/rear contacts, inverse size, replacement rather than stacking, unchanged vertical state, lethal enemy/player momentum, anchored bosses, all six difficulties, actual contact versus pursuit victim, both co-op observers and friendly-fire choices, matching digests and respawn clearing. Actual singleplayer and co-op controllers supply the live contact hits; direct scoped hits separately measure the vector.

The initial legacy knockback ZIP was rejected by current admission. It was left untouched, and a fresh admitted source fixture was generated using the current compiler. Initial test diagnostics also exposed a test body placed on top of the player, a singleplayer check made before startup updates settled, and an incorrect assumption that grounded vertical velocity is zero. The test now separates the bodies, warms up the singleplayer controller, and verifies unchanged height with no upward velocity after integration. Direct kick checks still require exact preservation of the pre-hit vertical position and velocity. All failed logs and intermediate test copies are retained. The first Linux build also rejected two implicit zero initializers under its warning-as-error policy; both now explicitly initialize the added kick discriminator to zero. Windows semantics were already zero-initialized. The broader native fixtures ran before this explicit-initializer-only correction; final executables and focused suites were rebuilt afterward.

Final main/no-Vulkan builds, focused/regression, broader native and component sanitizer results are recorded in the companion validation JSON. The previous kamikaze-chain archive is verified unchanged. No renderer, audio, installed artwork/assets/saves change, FPS claim, physical display/LAN/listening, whole-campaign acceptance or full-engine sanitizer claim is made.

Final results: main and no-Vulkan Release builds each pass 11,026 werebull, 13,531 chain and 6,898 blast checks. Main balance passes 4,378,353 checks, corpse regression passes 10,086, and the complete co-op frontend passes. Linux ASan/UBSan/leak runs pass all four werebull/chain/blast/balance suites. The no-Vulkan broader balance/corpse/frontend executables were rebuilt; those broader fixtures were run on the main build.
