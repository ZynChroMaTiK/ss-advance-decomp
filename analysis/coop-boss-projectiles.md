# Co-op original boss projectile components

Entry 17 remains partial; 17/18 retained features are delivered. This milestone
supports D7/D8 type 6A projectiles at the private combat/projectile boundary.
This component-only gate is groundwork for the subsequent
[bounded boss integration](coop-boss.md), whose separate gate covers traversal.

## Behavior

Genuine original enemy creation records the boss's stable actor slot in existing
private `coop_enemy_sources` metadata. Children and further generations retain
that address and metadata even after the parent disappears or the shooter slot
is cleared or reused. Allocation/release clears metadata normally. Child creation
rejects missing/out-of-range provenance, player ownership or a mismatched source.
No player weapon, new projectile pattern or serialized field is introduced.

The private projectile validator accepts the two original initial states and
initialized state 2, checks original boss/type correspondence, initialized
animation/hide state, and requires existing boss self-projectile immunity. Native
flight, split cadence, immediate child update, mutable-pool order, expiry and
explosion arithmetic remain. Child allocation failure skips that child; released
capacity can be used on a later split. Quiet particle callbacks admit original
13/14 effects without allocating presentation particles.

Boss shots remain uncredited enemy sources. Every canonical player receives
original campaign damage independently, under either Friendly fire setting.
Original boss self-immunity is preserved while its actor still owns that address;
metadata does not freeze the old actor type or grant immunity to an unrelated
replacement. Source-slot reuse never turns the shot into a player-owned attack.

## Validation

Build `ssa_coop_boss_projectiles_check`, then run
`python scripts/test-coop-boss-projectiles.py`; `--audit-only` checks its source,
executable and prior regression evidence. Coverage includes both boss types,
2/4/16 players, every observer, BSP/convex/wide maps and all three renderers.

The component gate compares 21,120 projectile/animation steps in 44 observer
cases against independent single-player execution, observing 2,244 child births
and 44 damage ticks. It checks 88 shooter/parent lifetime cases under both Friendly
fire settings, 88 direct/blast boss-immunity cases, 308 admission/metadata guards,
and six full-pool/recovery cases. It also runs the existing Windows original boss
and boss-projectile checks. See [the report](coop-boss-projectiles-validation.json).

Fixtures run the genuine original controller through its first launch, stopping
before summoning. The subsequent comparison composes projectile and animation
components directly; it is not a full campaign scheduler or uninterrupted boss
fight. Lifetime fixtures park shots, set native split/expiry clocks, explicitly
release the shooter and parent, and fire a real player rocket into the freed
shooter slot. Capacity fixtures fill the native pool through direct original
boss-shot creation. These are test arrangements, not gameplay changes. No full
native-game sanitizer claim is made; its existing portability limitation remains.

## Subsequent boss integration

The user selected two existing authored enemy groups for the original boss phases.
The bounded `gameplay.bossPhases` binding, compiler/editor integration and complete
controller/session gate are documented in [coop-boss.md](coop-boss.md). This older
component gate retains its narrower claims and still rejects unbound bosses.
Individual player lifecycle, remaining audio/devices, networking and launch remain.
Installed mods, Asterion, ROM, saves and all 33 exclusions are preserved.
