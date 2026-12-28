# Co-op self-damage and friendly fire

Entry 17 remains partial; 17/18 retained features are delivered. The user's chosen
policy is implemented in the private campaign combat adapter: retain original
self-damage and make teammate damage toggleable as **Friendly fire**, default off.
This removes the temporary rejection of player-caused player hits. It supplies a
dependency for original weapon/projectile execution. The later [hitscan milestone](coop-hitscan.md)
implements weapons 1-5; projectile execution remains unfinished.

## Damage rules

Registered source/owner identity determines the attacker, independently of the
render observer. Direct self-hits and hits from one's own admitted projectile
source use the original campaign damage routine with its difficulty, god mode,
armor banks, immunity, wrapped arithmetic and death timer behavior. With friendly
fire enabled, teammate hits use the same rules. With it disabled, a valid teammate
hit succeeds without changing health, armor, timers, flags, hit counts or rewards.
Hits do not pass through protected teammates by virtue of this policy; collision
and projectile continuation still belong to the future attack dispatcher.

Player-owned blasts may include players. Existing source/hidden exclusion,
strict radius, zero-radius reject checks, original independent per-target blast
math and boss immunity remain. A projectile's owner can receive self-damage;
the original explosion source itself remains excluded. `include_players=0` still
excludes all players. Validate the entire bounded read-only plan before applying
any hit, including protected teammates. A late malformed target cannot leave
earlier self/enemy damage applied. Invalid sources/owners/options still reject.

Keep shared campaign score, enemy counters and original reward rules. Do not
introduce team-kill rewards, competitive frags, winners or network callbacks.
Ordinary single-player and arena paths retain their existing policy.

## Session setting

`ssa_coop_session_friendly_fire_set(session, generation, tick, enabled)` accepts
only boolean values and an exact current token in an active, error-free, idle
session. It also works while paused. A changed value increments generation without
changing world, tick, inventory or presentation transport; stale commands reject.
An unchanged value is an idempotent success. Generation cannot wrap. Fatal,
failed, complete and mutating/reentrant calls reject.

`SsaCoopSessionInfo.friendly_fire` reports the rule. Retry and advancement install
it on the separately constructed candidate before publication. Cancellation or
construction failure retains the old rule/world/token. Terminal completion retains
the final rule for inspection. All calls still require external thread serialization.
The setting is local and private: no package change, wire agreement, launch UI,
save field or new authored gameplay mechanic is implied.

## Verification

The expanded direct gate compares 2,325,596 cases with the actual original damage
routine, including 1,430,784 self-hit and 715,392 enabled-friendly-fire comparisons.
Another 715,612 protected teammate hits leave the compared state untouched. Test
direct players and all five previously admitted projectile source types, every
canonical player, difficulty, god mode, both armor banks, immunity and wrapped
damage amounts. The blast gate runs 50,864 plans and 790,704 independent original
single-target evaluations, plus 616 atomic rejection guards.

The session gate adds 44 policy lifecycle cases and 176 cancellation checkpoints
to the unchanged advancement coverage. Check defaults, on/off/idempotent changes,
pause, stale tokens, locks, reentrant mutation, carry/reset advancement, fatal retry
and terminal completion. Fixtures cover 2/4/16 players, BSP/convex/wide maps and all
render observers. Original/Software/Vulkan drawing remains covered by the parent
damage, blast and advancement gates.

Run `scripts/test-coop-damage.py`, `scripts/test-coop-blasts.py` and
`scripts/test-coop-advance.py`, then the existing co-op/editor/audio/arena/browser/
multiplayer regressions and audits. `scripts/audit-coop-friendly-fire.py` binds
their executed evidence and current sources in
[the validation report](coop-friendly-fire-validation.json). Its `--audit-only`
mode rejects stale evidence. Original combat, pickup and enemy-controller component
ASan/UBSan gates pass with strict flags. The full native-game sanitizer build remains
blocked by earlier unrelated portability errors; no full sanitizer pass is claimed.

These are controlled damage/attribution/lifecycle fixtures, not fired projectiles,
an uninterrupted campaign playthrough or playable co-op. Other controllers,
weapon/projectile execution, conversion, individual lifecycle, remaining audio,
device/network/launch integration remain. Preserve the 33 exclusions, Asterion,
installed packs, ROM and saves; the replacement showcase remains later.
