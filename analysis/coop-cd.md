# Private co-op original CD enemy traversal

Entry 17 remains partial, with 17 of 18 retained features delivered. This adds
original thing9/typeCD enemies to the private traversal/session probe. It does
not provide playable co-op, a network mode or new authored enemy behavior.

## Runtime contract

The complete batch preflight now accepts original CD actors alongside the
existing supported pickups. It validates controller ownership, query/combat
bindings, idle guards, activation/group state, animation and authored health
(0 means original, otherwise at most 30000). Unsupported enemy types, kill
prerequisites and converted/draining actors still reject before mutation.
Existing sector/event/switch/delay activation can be armed by any living player.

After canonical player movement and contact hazards, and before sector movers,
CD actors run in authored actor order. Each chooses the nearest living teammate
by squared XY distance at 1/256 world-unit precision; exact ties retain the lowest
canonical slot. This is an explicit private team-target projection, independent
of the render observer. Visibility, turning, movement, contacts and attack ranges
remain the existing controller's responsibility. No line-of-sight fallback or
new attack is added. A teammate killed earlier in this tick is not targeted;
when none remain, live CD controllers stop and existing corpse updates can finish.

Controllers occupy the native game's stable owned-CD storage and are not bound
to its ordinary full entity dispatcher, which would also step players. The
existing controller performs activation, navigation, campaign contact/blast
damage, animation changes, group release and timed corpse removal. The authored
health override applies once after successful original activation. Animation
advances once in the existing custom-actor animation phase. Removal cannot skip
the next authored actor through active-pool compaction. Original shared loop-source
bookkeeping remains, but presentation callbacks emit no audio. Temporary target
and damage-clock projections are restored even on errors.

Enemy blasts use the earlier independent per-target campaign damage adapter.
The whole tick completes before returning the existing fatal-team result. Later
commands reject until explicit retry; the session owner rebuilds the authored
entry, including enemies, health, pickups and controller state. There is no
individual respawn, automatic restart or checkpoint. Unexpected native failure
retains the existing poisoned-session contract; it is not a rollback/retry point.

No runtime/package format, network protocol or editor capability changes.
Single-player and arenas retain their existing dispatcher. Other enemy types,
conversion, kill-gated encounters, weapon firing/projectile delivery, team/self
damage rules, individual death/respawn, carry/progression, Ankh, audio, network
authority and launch integration remain unfinished. All 33 exclusions remain.

## Verification

`python scripts/test-coop-cd.py` builds source-preserving private fixtures for
2/4/16 players, BSP/convex/wide geometry and two campaign maps. Its native gate
compares 30,800 steps against real single-player simulation with a stationary
selected target, including delayed
activation, authored health, body/navigation results, damage, animation,
44 detonations and 44 corpse releases. All 44 observer/map cases produce the
same observer-independent simulation history and draw in Original, Software and
Vulkan without changing simulation state.

The gate also checks target ties and reselection across all 22 observers,
same-tick fatal-hazard target exclusion, late invalid commands and unsupported
actors, active controller guards, pause, and three real enemy-blast fatal/retry
cases with passive weapon selection enabled. It verifies matching copies of all
55 backend files; no backend format changes are required.
These are bounded integration fixtures, not a complete campaign playthrough or
verification of every moving-team encounter.

The [machine-readable report](coop-cd-validation.json) binds executables and
current regression reports. Its `--audit-only` mode checks the preceding co-op,
campaign-editor, arena/browser/multiplayer and original combat sanitizer evidence.
Existing installed packs, Asterion, ROM and saves remain untouched. The later
replacement showcase is still separate work.
