# Co-op original rockets

Historical milestone: the later [cannon integration](coop-cannon.md) also admits
weapon 10/type67. This gate continues to cover weapon 6 and shared slot behavior.

Entry 17 remains partial; 17/18 retained features are delivered. Private co-op
now executes original weapon 6 and type 0x65 rockets through the existing native
weapon/projectile controllers. This extends weapons 1-5; it adds no authored
weapon mechanics, projectile definitions or format changes.

## Admission and scheduling

The complete generation/tick command batch still precedes mutation. Current,
requested or newly selected weapon IDs 7-10 reject fire; they remain selectable
with fire released. First accepted rocket intent latches a private attempt flag.
Pause and rejected input never latch it. Retry and destination construction reset
it. Validate native bindings, owner/source identity, weapon attribution, actor
animation, activation fields and every active/free pool slot before stepping.
Only player-owned type65 projectiles are admitted.

Once rocket intent is accepted, the shared enemy/projectile phase follows the
original mutable active-pool index order after players and before movers. Removing
a slot swaps the last active entry into its position; the original loop advances
without visiting that swapped-in entry this tick. Enemy-only attempts retain the
previous authored order. Existing nearest-living targeting and canonical tie
rules remain unchanged. Rocket creation happens later in the weapon phase, so
new rockets first move on the following tick. Existing rocket animation runs once
before weapon creation.

Use the native PC ballistic rocket setting: launch direction is fixed at creation,
with original flight, collision, vertical impact and blast routines. Original
self-damage remains enabled; Friendly fire controls teammate damage and defaults
off. Protected teammates still intercept rockets. Preserve per-weapon hit counts,
shots, shared enemy counters and original score rewards while restoring observer
and source projections. No competitive frag or winner policy is introduced.

## Shared slot lifetime

Pickups and corpses return their slots to the original pool. Private retirement
flags preserve each authored actor's identity after actual removal, before any
rocket allocation can reuse its address. Encounter defeats and consumed Ankhs
remain map state; a new rocket cannot become an uncollected pickup or a resurrected
enemy. Retired slots are excluded from authored pickup timing/animation, weapon
queue counts and enemy controller dispatch. Live rockets use their own validation
and animation path. Retirement flags are private, not serialized.

The original 100-slot limit remains. At capacity, the co-op weapon controller uses
the existing arena empty-shot behavior: complete the firing gesture without ammo,
shot credit or a delayed buffered attack. Already-live projectiles continue to
step and release capacity. Ordinary single-player allocation behavior is unchanged.

Muzzle and impact particles and weapon sounds remain quiet boundaries. Temporarily
use the native projectile runtime's presentation callback instead of allocating
type96 particles; restore its backend even on failure. Unexpected native failures
poison the attempt, preserving the existing no-rollback/no-partial-retry contract.
Fatal impacts finish the agreed batch and require explicit team retry. Individual
death/respawn, other projectile types, conversion, remaining enemy controllers,
remaining audio/devices, network agreement and launch are still unfinished.

## Validation

Build `ssa_coop_rockets_check`, then run `python scripts/test-coop-rockets.py`.
The gate covers 44 observer/map cases and 31,680 independent native single-player
scheduler comparisons across 2/4/16 players and BSP/convex/wide maps. Compare 748
committed rockets, ammo, weapon animation, flight bodies, impact lifetime, hits,
score, shared defeat flags and Ankh collection. All 44 cases observe an actual
rocket reusing an authored slot after pickup/corpse removal. Original, Software
and Vulkan rendering leave simulation state unchanged.

Another 44 actual teammate-impact cases cover both Friendly fire policies and
verify self-damage under both. All 22 enabled cases reach fatal state and retry,
resetting projectile/attack/retirement state while retaining Friendly fire.
Three capacity cases park real fired rocket bodies to fill the original pool,
check no-ammo/no-shot exhaustion, verify the original swap-last scheduling skip,
and resume firing after release. Atomic guards cover malformed source/owner/type,
weapon, late-player hit bindings, pool metadata, command values and paused input.

Long comparisons control target positions and replenish player health. The
single-player oracle uses its normal full scheduler with only presentation
particles suppressed to keep allocation order comparable. Capacity tests manually
park rocket bodies; this is not natural flight endurance. No uninterrupted campaign
playthrough, playable co-op or 18/18 completion is claimed.

The original projectile ASan/UBSan gate passes 37,132 assertions across 16 maps;
the original weapon gate passes 164,997. The projectile harness now compiles actual
component dependencies rather than unrelated frontends, retaining strict flags.
All 37 Windows targets built. Existing co-op, editor, audio, arena, browser and
multiplayer regression gates and source/executable audits pass; all 55 backend
files match both distributions. Full native-game sanitizer remains blocked by
prior unrelated portability errors.
See [executed evidence](coop-rockets-validation.json); run its `--audit-only` mode
after the existing regression gates. Preserve all 33 exclusions, installed packs,
Asterion, ROM and saves. The replacement showcase remains later.
