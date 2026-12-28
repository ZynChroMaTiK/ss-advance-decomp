# Size-scaled Classic explosion knockback - 2026-12-26

Classic revision 4 strengthens explosion motion and replaces the old radius-50 cutoff with inverse size scaling for every ordinary enemy. Players and lethal-hit death sprites keep the same horizontal motion path. The two bosses remain anchored.

## Serious Engine 1 comparison

Croteam's EnemyBase::ReceiveDamage boosts explosion kick damage by 1.5, builds a damage vector, and divides it by the square root of its length. The resulting impulse is scaled by 300/entity mass for enemies. Player::ReceiveDamage uses 200/entity mass. For an isolated hit after horizontal projection this gives a square-root damage curve, inversely proportional to mass. Stock Headman mass is 100 and the standing player mass is 80.

Sources checked: [EnemyBase.es](https://github.com/Croteam-official/Serious-Engine/blob/master/Sources/EntitiesMP/EnemyBase.es) and [Player.es](https://github.com/Croteam-official/Serious-Engine/blob/master/Sources/EntitiesMP/Player.es). Local reference files are archived under this task's reference directory. The upstream files were checked as well; the local SE1 checkout has additional unrelated code and different line numbers.

Advance has collision dimensions but no authored mass. The new policy estimates mass from collision radius times height, relative to a radius-32/height-120 enemy of mass 100, or radius-32/height-100 player of mass 80. This is a projected-size proxy, not a constant-density volume calculation. It gives an inverse relationship: double either dimension and the same blast produces half the initial speed. Cosmetic sprite overrides and renderer choice do not define mass.

At 64 Advance units per SE1 metre and 60 simulation ticks per second, an enemy's initial horizontal speed is sqrt(1.5 * attenuated damage) * 3.2 * (32*120)/(radius*height). The player's coefficient is 8/3 and reference dimensions are 32*100. Computation uses Q8 dimensions and an integer Q16 square root for deterministic peers. The SE1-metre mapping and size-derived masses are explicit Advance tuning choices, not a claim of an exact SE1 physics port.

The implementation retains Advance's existing damage attenuation, hit immunity, friendly-fire and self-damage gates, and uses the radial damage before health/armor adjustments to calculate impulse. No vertical impulse is added. Unlike SE1's full solver, existing 7/8 per-tick damping and additive blast velocity remain; SE1's three-tick damage-vector grouping and airborne trajectory are not ported. Previously dead/render-only corpses remain ineligible. Eligibility and dimensions are captured before damage, preserving full momentum on a lethal hit.

The input kick is bounded at 5,000 damage; queued horizontal components are capped at 96 units/tick. Existing collision subdivision still limits each axis step to four units, even at that cap. Blocked axes stop independently. Momentum is advanced once per 60 Hz tick, retained through death, cleared on respawn, and stored corpse positions reflect the final displaced body.

## Measured fixture movement

A 100-damage rocket explosion 64 units from the target gives 97 attenuated damage. The following are measured through the actual explosion callback and 100 collision/decay ticks on unobstructed level geometry, not just formula evaluation. There is no vertical displacement.

| Enemy | Initial speed, units/tick | Horizontal travel, units |
| --- | ---: | ---: |
| Kamikaze | 38.599 | 308.676 |
| Werebull | 16.543 | 132.227 |
| Methug Soldier | 20.316 | 162.402 |
| Methug Commander | 65.876 | 526.891 |
| Cyclops | 21.175 | 169.269 |
| Bladder Beast | 12.456 | 99.533 |
| Arachnoid | 14.705 | 117.521 |
| Reptiloid | 14.705 | 117.521 |
| Hermit Crabuloid | 70.181 | 561.319 |
| Gunrilla | 11.934 | 95.351 |

The prior revision's initial speed for eligible enemies in this case was 12.125 units/tick; previously excluded large ordinary enemies had no impulse. The player now receives approximately 32.166 units/tick at its stock dimensions, versus 12.125 before.

## Compatibility and validation

SSACSP08/SSACOR06 identify revision 4. SSACSP07/SSACOR05 retain revision 3's original damage/8, 16-unit cap and small-enemy cutoff. Revision 2 remains Classic without blasts; older balance and Original behavior remain supported. All Classic revisions keep the same existing difficulty/regen/armor/ammo/Mental rules. New and previous blast revisions include the existing impulse fields in the canonical state digest; no field or command/transport layout was added. Host matching covers all four alternate revisions with distinct package identities. New physics requires updated co-op peers.

The focused suite passes 4,896 checks on the main build, including size/height ratios, square-root damage scaling, stronger normal-body impulse, all ten ordinary enemies and anchored bosses, maximum-speed wall collision, live/lethal sprites, actual rockets/kamikazes, corpse retention, respawn, FF and observer agreement. Old/new custom and original campaign descriptors round-trip with distinct identities. Final no-Vulkan, balance, frontend and sanitizer results are in the accompanying validation JSON and fresh logs.

All before sources/executable, reference files, measured output and final evidence are under `build/classic-blast-size-2026-12-26`. The earlier blast implementation and its diagnostics remain archived unchanged. No renderer, art, audio, asset/save or transport changes are made. No new FPS, physical display/LAN/listening, whole-campaign acceptance or full-engine sanitizer claim is made.

Final results: main and no-Vulkan Release builds pass; each passes 4,896 blast checks with identical measured output. The main balance suite passes 4,378,353 checks, the corpse regression passes 10,086 checks, and the complete native co-op frontend passes. Linux ASan/UBSan/leak runs pass 4,896 blast and 4,378,353 balance checks. No-Vulkan balance/frontend executables were rebuilt; those broader fixtures were run on the main build for this task.
