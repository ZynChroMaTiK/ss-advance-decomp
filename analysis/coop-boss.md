# Co-op bounded original bosses

Entry 17 remains partial; 17/18 retained features are delivered. This milestone
admits original D7/thing15 and D8/thing14 controllers in private shared traversal,
using the user's selected two authored encounter groups for reinforcements.
It does not expose a playable or networked co-op mode.

## Authoring and runtime

Set `gameplay.bossPhases` to two distinct existing encounter group names. There
must be exactly one boss and two nonempty groups of map-placed non-boss enemies.
SLADE exposes these choices in Events and encounter conditions / Original boss
phases. Existing conditions and the 64-actor bound remain. The compiled optional
`SSABOSS1` extension and transient `SSAEVED2` editor snapshot are specified in
[modding-gameplay.md](modding-gameplay.md#bounded-original-boss-reinforcement-phases-2026-11-22).

Keep original boss activation, five-shot volleys, phase alternation, summon/pain/
death animations, timers, group waiting, corpse release and shared campaign rewards.
The bounded callback arms the phase's existing group instead of queuing a ROM-map
script. Activation starts at the next active control phase and still requires
authored sector, event, switch, delay and defeat conditions plus every living
teammate's original 128-unit spawn clearance. Waiting keeps its armed time.
Pending members count toward remaining reinforcements. Impossible conditions
are never relaxed. Groups are one-shot: subsequent calls to a defeated group
do not recreate actors or grant rewards. Boss defeat adds no exit requirement.

Original rules and unbound single-player maps retain the original script service.
Private co-op rejects unbound bosses before mutation. Full-batch preflight checks
boss binding/membership, phase and native group counters, callback/context,
canonical boss pointer, controller state and non-conversion invariants.
Pause and rejected batches cannot arm or activate groups. Native execution errors
poison the attempt under the existing contract; there is no partial-tick retry.
Fresh-entry retry and map advancement rebuild phase flags, counters and actors
at a separate address. Cancellation preserves the previous world and token.

Native 6A splitting projectiles preserve the original source address and private
enemy provenance across children, parent/shooter retirement and slot reuse.
They remain uncredited enemy attacks under either Friendly fire setting. Original
boss self-projectile immunity and Prion boss immunity remain. The separate
[projectile component gate](coop-boss-projectiles.md) covers source lifetime,
damage policy and child allocation exhaustion. Quiet boss music/notice/particle
callbacks do not imply completion of remaining gameplay audio/device work.

## Validation and limits

Build `ssa_coop_boss_check` and run `python scripts/test-coop-boss.py`.
The gate covers D7/D8, 2/4/16 players, every observer, BSP/convex/wide profiles,
and Original/Software/Vulkan rendering. It compares full private traversal with
the independent single-player scheduler, including genuine Prion fire, volleys,
both reinforcement phases, repeated completed phases and boss death/removal.
Fixtures hold target positions, replenish health and use original credited direct
damage for reinforcement and boss deaths. This is not an uninterrupted playthrough.

Additional session cases cover pending-summon pause/rejection, blocked reinforcement
clearance and its exact boundary, actual projectile fatalities and accepted-entry
retry, two cancellation checkpoints, advancement to another bound-boss map and
existing final-sector completion. Exit fixtures place a player at the exit; no
new boss-defeat objective is inferred. Malformed compiled chunks must reject.
The real SLADE controls validate missing/duplicate groups, swap both phase choices,
save/reopen folder and GRO projects, reject stale edits and compile the new masks.
Backend tests additionally verify no-op preservation, invalid authoring and
unchanged unbound maps. Exact counts and source/executable hashes are in
[coop-boss-validation.json](coop-boss-validation.json).

Current result: 44 observer cases and 237,600 compared scheduler steps; 198 summons,
44 boss removals, 528 guards, six projectile fatal/retries, 24 cancellations, six
phase-clearance cases, six map advances/final completions and ten malformed maps.
All four new authoring tests, ten encounter-editor tests, five campaign-compiler
tests and nine co-op compiler tests pass. The 50 Windows targets build, strict GCC
checks pass, and both packaged distributions match all 55 backend files. Existing
co-op, editor, arena, browser and multiplayer gates and their evidence audits pass.

Original component sanitizer gates and prior co-op/editor/arena/browser/multiplayer
regressions are separate checks. No full-native-game sanitizer claim is made;
its existing portability limitation remains. Individual player death/respawn,
remaining audio/devices, synchronized network admission/simulation, launch UI and
end-to-end co-op campaign validation remain. Preserve Asterion, installed packs,
ROM, saves, existing features and all 33 exclusions.
