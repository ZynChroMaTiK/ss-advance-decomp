# Co-op original melee and hitscan weapons

Historical milestone: the later [rocket integration](coop-rockets.md) extends
admission to weapon 6. Its dedicated gate covers projectiles; this gate continues
to cover weapons 1-5 and now uses weapon 7 for unsupported-fire checks.

Entry 17 remains partial; 17/18 retained features are delivered. Private co-op
traversal now executes original weapon IDs 1–5: melee, Colt, shotgun, Tommy and
minigun. This uses the existing native controller, aiming, collision, ammo,
animation, cadence and damage routines, including the current native PC weapon
policies. It adds no authored attacks or new weapon mechanics.

## Agreed input and admission

`SsaCoopMoveCommand.fire_held` and `.fire_pressed` are explicit booleans corresponding
to the original fire bit. The caller supplies a complete canonical batch with the
existing generation/tick checks. Input is private, with no package or wire change.
The first accepted fire command enables stored attack state for that canonical
slot. Other slots retain passive admission. Strict movement rejects firing and
entries with attack state. Retry and next-map construction reset the slot mask.

Validate the whole batch, runtime bindings, queued weapon IDs, animation and
supported stored attacks before any movement or mutation. Fire with a current,
requested or newly selected weapon above 5 rejects, even before it could allocate
a projectile. IDs 6–10 remain selectable and have their existing passive behavior;
release fire before selecting them. Stored unsupported attacks, alternate modes,
malformed fire values and stale tokens reject. Pause neither consumes nor latches
fire. Disabled controls discard new fire input; accepted native buffering follows
the original controller. Existing conservative ten-pickup/pending-queue admission
remains. Campaign inventory capture still requires settled passive weapon state.

## Shared phase and effects

Execute living players in canonical order at the original weapon phase, after
players, enemies, movers, hazards and pickup animation. Then animate all weapons
once. Keep original input buffering, finite ammo, empty-ammo fallback, cooldowns,
continuous-fire clocks and switch completion. Selecting the currently firing
weapon again cancels a queued handoff, matching the existing native selection API.

Keep actual team bindings. Project the weapon controller's campaign arithmetic
through the single-player branch, particularly continuous damage; restore its
player-count projection on every exit. Each slot supplies its own view gate.
Restore shared observer/source fields while retaining real enemy hit/kill counts,
per-weapon hits, shot serials, aggregate shot counts and shared campaign rewards.
Actual weapon kills enter the existing shared defeat accounting on the next
active control phase. No competitive frags or winner state is introduced.

Hits use the [chosen friendly-fire policy](coop-friendly-fire.md). Protected
teammates intercept rays without damage; shots do not pass through them. A teammate
killed earlier in the weapon phase does not execute a later attack update. Slots
that never admitted attacks retain their existing passive fatal-tick phase. Other
living slots still finish before the existing fatal-session boundary. Retry rebuilds
authored/accepted entry state and clears pending attacks; it retains friendly fire.

Impact, muzzle-particle and sound boundaries are quiet. They allocate no particles
and emit no weapon SFX yet. Projectile/effect requests remain unsupported. Unexpected
native failures poison the attempt rather than rolling back earlier committed
effects or allowing partial-tick retry. No individual death/respawn lifecycle is
inferred from reaching the existing fatal boundary.

## Validation

Build `ssa_coop_hitscan_check` and run `python scripts/test-coop-hitscan.py`.
The gate covers 220 observer/map/weapon cases, 105,600 independent single-player
comparison steps, 4,576 committed shots, 110 original enemy kills and 1,100 atomic
rejection guards. Compare inventory, weapon timing/animation, buffering, cooldowns,
hits, shots, enemy damage/death/group release, counters and score. Check held,
released and single-click input, firing-switch cancellation, unsupported projectile
selection/fire, paused input, late-invalid commands and rendering independence.

Another 44 teammate-policy cases exercise simultaneous canonical firing with
friendly fire off/on. The 22 enabled cases reach fatal state through actual Colt
hits and explicitly retry. A victim killed earlier in that phase fires no further
shot; later living slots still commit their shots. Cover 2/4/16 players, every render
observer, BSP/convex/wide maps and Original/Software/Vulkan rendering.

The long comparisons use controlled shooter/target positions and replenish player
health; enemy health changes only through actual weapon execution. An initial
unreplenished stationary fixture died before completing the trace, so it was made
explicitly controlled. The source compiler also rejected excess fixture ammo;
the fixture now uses existing weapon caps. No product bounds or assertions were
weakened. These are not uninterrupted campaign playthroughs.

The original native weapon ASan/UBSan gate passes 164,997 assertions on 16 maps
with strict flags, and changed production files pass strict GCC syntax checks.
The existing co-op/editor/audio/arena/browser/multiplayer regression gates and
their audits bind current executable/source evidence. Run
`python scripts/test-coop-hitscan.py --audit-only` last; see
[the validation report](coop-hitscan-validation.json). Full native-game sanitizer
coverage remains blocked by earlier unrelated portability errors.

Other enemy controllers, projectile weapons, conversion, individual lifecycle,
remaining audio/devices, network agreement and launch integration remain. Preserve
the 33 exclusions, installed packs, Asterion, ROM and saves. No playable-co-op or
18/18-completion claim; the replacement showcase remains later.
