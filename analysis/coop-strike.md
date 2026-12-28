# Co-op original Time Strike

Entry 17 remains partial; 17/18 retained features are delivered. Private traversal
admits original weapon 9/type E3 alongside 1-6/8/10. Prion7 remains selectable but
rejects raw/stored/buffered attacks. No command, package, wire, save or launch
format changes; no new weapon, projectile or enemy behavior is authored.

## Execution and identity

Use the existing targeted weapon controller, empty-target gesture, buffering,
ammo/shot accounting, target flag0x800, captured XY, native animation/radius,
falling gravity and original cadence. Empty attempts neither consume ammo nor
become delayed shots when a target later enters the ray. The effect lands and
explodes on its next admitted controller update. Original freeze/navigation,
animation, pain/death and group release remain in the existing enemy controllers.
Campaign targeting excludes players; they still obstruct aim and can be caught
by the actual blast. Friendly fire does not create a new aim-through rule.

Effect intent latches the existing mutable-pool enemy/projectile phase. Effects
created in the later weapon phase first step on the following tick. Retired
authored identities survive slot reuse. Validate stable target addresses,
original zero owner, weapon9, native animation/state and rational timing bounds,
along with all existing pool/controller bindings, before any batch mutation.

Original E3 retains its target in `source`, owner0 and no player hit/kill credit.
It awards no shared score, though original enemy kill counters and next-phase
afterKills conditions still observe defeat. The target pointer retains original
stable-address semantics if the actor is subsequently cleared or reused.

Separately, `combat.coop_strike_casters[100]` records the canonical casting slot
plus one. This private, nonserialized metadata is populated by genuine effect
allocation and cleared on allocation/release, retry and new entry. The combat
adapter uses it only for self/Friendly-fire policy. It preserves the original
target attachment for damage statistics and does not turn casting identity into
player hit/kill credit. Actual self-blasts use the original campaign damage
rules; teammates are protected with Friendly fire off. Foreign target pointers,
missing/invalid caster metadata and unsupported source classes reject.

The original full-pool behavior remains: an eligible attempt freezes the target,
flashes and consumes ammo/records a shot, even when no E3 can be allocated. It
does not inherit the rocket/cannon no-ammo empty gesture. Releasing capacity
allows a later cast normally. Full pool does not invent a timeout/thaw rule.

The private presentation boundary consumes the exact Time Strike flash request
only with its committed shot. Effect particle7 and landing sound are quiet;
native sound policy is restored after the step. The existing Original, Software
and Vulkan rendering paths display live E3, including native falling interpolation.
Unexpected native errors poison the entry, without promising partial rollback.

## Validation

Build `ssa_coop_strike_check` and run `python scripts/test-coop-strike.py`.
The gate compares 31,680 full single-player scheduler steps in 44 observer/map
cases across 2/4/16 players and BSP/convex/wide maps. It covers all admitted
CD/CE/D0/D5 targets, 88 shots/landings, 792 falling steps, 22 empty-target cases
and 198 pause/preflight guards. Compare inventory, animations, frozen flags,
health/death, original uncredited score/hit counters, effect bodies and exact
rational timing. Render live effects through all three renderers without
changing simulation state.

Forty-four policy cases place players near a genuinely cast falling object and
check actual self/teammate blasts, with 22 explicit retries after blast fatality.
Three simultaneous-team cases verify independent caster metadata and original
uncredited kills. Players surround the target with clear rays; an initial inline
fixture correctly had teammates block each other's aim, and the fixture was
corrected without changing targeting. Three full-pool cases fill the native pool
using real rockets, park their bodies, raise private fixture enemy health to
30000 and enable god mode to isolate capacity. Cast under exhaustion, then use
the native release API to make space and verify successful effect creation.
Three further retries follow a separate void-floor hazard while an E3 is still
live. Six cancellations preserve its caster metadata and timing; successful
retry clears those fields and rejects stale tokens. These fixtures are controlled
comparisons, not uninterrupted playthroughs. Long comparisons hold enemies at
their authored locations in both worlds; presentation alone is quiet in the
independent single-player scheduler.

The harness also executes the Windows original special-weapon and native-arena
checks: 32,410 original special-weapon checks and all four native arenas pass.
All 42 Windows targets build. Strict production GCC checks pass. Original combat
(26,435), pickup (10,015), enemy-controller (202,356), weapon (164,997) and
projectile (37,132) ASan/UBSan assertions pass with strict flags unchanged.
Existing co-op/editor/audio/arena/browser/multiplayer gates and source/executable
audits pass; all 55 backend files match both distributions.
Full native-game sanitizer coverage remains
limited by prior unrelated portability problems; no claim is made that the
Windows special-weapon gate supplies that missing sanitizer coverage.

Run prior co-op/editor/audio/arena/browser/multiplayer gates, then
`python scripts/test-coop-strike.py --audit-only` to bind current
[source/executable evidence](coop-strike-validation.json).

Prion7/conversion, remaining original controllers, individual player lifecycle,
remaining audio/devices, networking and launch integration remain unfinished.
Preserve the 33 exclusions, installed packs, Asterion, ROM and saves. The later
replacement showcase and playable-co-op/18-of-18 completion claim remain pending.
