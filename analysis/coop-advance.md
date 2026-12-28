# Private co-op campaign advancement

Implemented 2026-11-21 as another partial step for roadmap entry 17. Seventeen of
eighteen retained features remain delivered. This is a private native session API;
it does not enable playable co-op, networking or a launch interface.

`ssa_coop_session_advance` requires the current generation and tick, an active,
unpaused, error-free attempt, and existing shared exit eligibility. It returns
0 when the exit is not eligible, 1 after publishing the next map, 2 on terminal
completion, or -1 on rejection, cancellation or construction failure. Fatal
attempts require explicit retry. There is no automatic exit, team vote or network
message. Ordinary single-player progression APIs still reject co-op worlds.

## Inventory policy and accepted entry state

The existing campaign `inventoryCarry` policy applies to all canonical players.
Capture validates every player's inventory and passive weapon state before any
session mutation. It copies values, selects the original usable-weapon fallback
when needed, and settles pending pickups using the original LIFO weapon routine
on those copies. It never copies a native world or saves a mid-level snapshot.

With carry enabled, each destination player receives their own settled weapons
and ammunition, health 100 and both armor banks cleared, matching ordinary
campaign advancement. Selected weapons are restored through the existing weapon
progress routine; pending pickups and transient weapon phases are cleared.
Passive weapon processing remains enabled on destinations without weapon pickups.
With carry disabled, the destination's authored inventory and weapon setup apply.
Both policies retain each canonical player's view preference and copy the shared
score once. Advancement adds no completion bonus or new reward rule.

After successful advancement, fatal retry rebuilds the same map and reapplies
that accepted entry state. Gains and losses from the failed attempt are discarded.
Retry before any advancement keeps the existing authored fresh-entry behavior.
There is no individual respawn, persistence file or checkpoint feature.

## Publication and completion

The next map is built at a separate native address with its admitted canonical
starts. The candidate receives the entry values, then passes the complete private
traversal preflight with a temporary pause flag, without simulating a tick. This
rejects destinations using unsupported content before publication.

Cancellation checkpoints before construction and before publication preserve the
old world, map, token and accepted entry state. Construction or admission failure
does likewise. Mutating callback reentry is rejected; read-only session info
remains available. Success retires the old world, advances the map and generation,
and starts at tick zero. Generation never wraps. Borrowed native game pointers
expire on successful advancement or retry, and on close.

On the final map, explicit advancement has one cancellation checkpoint, increments
the generation and sets `SSA_COOP_SESSION_COMPLETE`. It retains the final world,
tick, inventory and score for inspection/rendering. Step, retry and further advance
reject; explicit close remains available. It does not present a journal, award
completion bonuses, or run a cinematic. Sessions remain synchronous and require
external thread serialization.

## Evidence and remaining scope

[The validation report](coop-advance-validation.json) records 44 observer/campaign
cases across 2/4/16 players, BSP/convex/wide maps and both inventory policies:

- 44 inventory baselines using actual single-player campaign advancement.
- 44 atomic next-map advances and 44 accepted-entry fatal retries.
- 44 terminal completions and 220 cancellation checkpoints.
- Six construction faults and two unsupported-destination rejections.
- Original, Software and Vulkan rendering, stale tokens, pause/fatal rejection,
  per-player views, pending settlement and canonical destination starts.

Fixtures deliberately configure inventories and player positions, modify a
test-owned ROM for construction failure, and create a private void-floor hazard
for fatal retry. These are controlled native tests, not an uninterrupted campaign
playthrough or weapon-fire test. Prior co-op, editor, arena, browser and multiplayer
regression gates and source-evidence audits remain required. All 55 distributed
backend files remain unchanged and match both distributions.

Regression execution exposed two harness timing problems. The unchanged compiler
unit suite exceeded its 240-second budget twice, including an isolated run;
`test-coop-admission.py` now accepts an explicit `--unit-timeout` while retaining
240 as its default. This validation uses 600 seconds and records that budget in
its report; all nine tests passed in 386.730 seconds. The original multiplayer
harness now observes the host PID's bound
UDP socket through Windows `netstat` before launching the compiled guest, so
source preparation does not consume the guest's connection deadline. Product
network timeouts, package agreement rules and synchronized-tick assertions are
unchanged. The cold source host took 29.205 seconds to become ready; both matching
sessions then passed, while changed metadata and PCM still rejected. These harness
changes do not add co-op networking.

Other original enemy controllers, weapon/projectile execution, conversion,
team/self-damage policy, individual player lifecycle, audio, network admission and
launch integration remain unfinished. All 33 excluded features remain excluded.
Asterion, installed packs, the user's ROM and saves remain preserved; the later
replacement showcase is separate work.
