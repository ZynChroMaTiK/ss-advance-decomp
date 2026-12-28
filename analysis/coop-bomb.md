# Co-op original bomb

Entry 17 remains partial; 17/18 retained features are delivered. Private co-op
admits original weapon 8 alongside 1-6 and 10. Prion and Time Strike (7/9) remain
selectable but reject raw, stored and buffered attacks. No source/package/wire
format, weapon definition, projectile behavior or launch mode changes.

## Original execution

Run the existing controller in the canonical per-player weapon phase. Preserve
its 120-tick cooldown, animation/recovery, ammo consumption, buffered input,
switching and empty-weapon fallback. The original bomb requests a zero-radius,
1000-damage, enemy-only blast. Zero radius selects the original sector-reject
policy rather than a distance cutoff: distant enemies in admitted sectors can
be hit. Hidden/dormant actors, pickups and original boss exclusions retain the
existing combat policy. No new attack or reward rule is introduced.

The bomb does not hit players, including its shooter, under either Friendly fire
setting. This preserves the original attack's target eligibility. Original
self-damage and Friendly fire still apply to attacks that include players.

Use the existing read-only shared blast plan before applying native damage.
Per-shooter credit merges original enemy rewards, hits and shot counters without
inheriting the render observer's identity. Simultaneous bombs use canonical slot
order. Kills become encounter prerequisites at the next active control phase;
later shooters in the same phase cannot activate the next wave early.

The controller's `0x80000009` request is a presentation flash. Accept only that
request from bomb8, require its matching single committed shot, and discard the
flash at the private boundary. Do not dispatch a network request or observer HUD
effect. Sound remains quiet here. Unexpected native failures poison the entry
under the existing contract; no partial-tick rollback is promised.

Bomb intent admits attacks for that canonical slot but does not latch projectile
scheduling or allocate an entity. Existing rocket/cannon attempts retain their
already-latched scheduling. Earlier passive/hitscan/rocket/cannon readiness APIs
remain restricted; the bomb admission helper explicitly distinguishes whether
projectiles have already been admitted. Advancement still requires passive,
settled inventory state. Explicit retry clears weapon/cooldown/attack state and
retains the agreed Friendly fire policy.

## Validation

Build `ssa_coop_bomb_check`, then run `python scripts/test-coop-bomb.py` and, after
the prior regression gates, `python scripts/test-coop-bomb.py --audit-only`.
Evidence is recorded in [the validation report](coop-bomb-validation.json).

The single-player comparison covers 44 observer/map cases, 31,680 full scheduler
steps and 132 actual shots on BSP, convex and wide maps with 2/4/16 players.
Compare inventory, cooldown, animations, enemy activation/health/defeat flags,
shared score and hit/shot counters. Fire until all three bombs are consumed,
then observe original fallback. Two enemies at different distances are hit;
a delayed afterKills wave activates and is killed by a later bomb. An impossible
threshold remains dormant. Original Ankh items are unaffected. All three
renderers preserve simulation state.

The 88 policy cases fire every player's bomb simultaneously, with both Friendly fire
settings and every observer, on maps with and without enemies. Check player
health/armor preservation, ammo consumption, shared reward uniqueness and
next-phase wave activation. The 264 guards cover paused/late invalid batches and
unsupported buffered fire. Three separate control cases modify a private reject-table
byte, restore it for the next shot, discard disabled fire, switch weapons while
cooling down and pause without consuming cooldown. Explicit retries follow a
separate private void-floor hazard, with three successful retries and six
cancellations preserving the failed attempt at both checkpoints. These are not
bomb-caused fatalities. Readiness probes keep the earlier helpers restricted and
reject pending projectile attacks without prior projectile admission.

Fixtures hold living enemies at authored positions in both compared worlds;
the oracle runs the original single-player scheduler with presentation quiet.
These controlled comparisons do not establish an uninterrupted playthrough.
All 39 Windows targets build. Strict production GCC checks and the original
weapon (164,997 assertions) and projectile (37,132 assertions) ASan/UBSan gates
pass. Earlier combat, pickup, enemy-controller, player and ranged-enemy sanitizer
source hashes remain current. Component checks retain strict flags; full
native-game sanitizer coverage remains limited by prior unrelated portability
problems. Existing co-op/editor/audio/arena/browser/multiplayer regression gates
and source/executable evidence audits pass; all 55 backend files match both
distributions.

Weapons 7/9, remaining original controllers/conversion, individual lifecycle,
remaining audio/devices, networking and launch integration remain unfinished.
Preserve all 33 exclusions, installed packs, Asterion, ROM and saves. The
replacement showcase remains later; no playable-co-op or 18/18 completion claim.
