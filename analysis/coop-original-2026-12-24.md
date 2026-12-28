# Original Serious Sam Advance co-op (2026-12-24)

The existing Host > Co-op > Map > Serious Sam Advance entry can now launch all
twelve original levels. The host selects the starting level, player limits and
rules; guests match their local ROM automatically. Original co-op accepts the
existing 1..16-player controls, explicit Start and smaller connected rosters.

## Implementation

This uses the original ROM map loader, authored things, script VM, movers,
switches, pickups and native enemy controllers. There is no original-map import
or replacement of the campaign with simplified custom geometry. Slot zero keeps
the authored start. Additional starts follow deterministic native collision walks
near that start, rejecting hazards, obstructed paths, insufficient clearance,
movers, scripted-region crossings and overlapping spawns. Every destination map
must admit the selected roster before a launch is published.

The small local SSACOR01 descriptor contains roster, initial map, host rules,
ROM content identity and canonical starts for all twelve maps. It is neither a
ZIP conversion nor an asset transfer. Construction and rejection are atomic;
entry construction rechecks the ROM and spawn geometry. Older custom package
versions and the existing lobby, checked input, vote and reliable transport
layouts retain their meanings. Older builds cannot host/join this new content.

Canonical co-op player/enemy scheduling now admits the original script VM and its
mutable actor pool. Script-triggered pickups and boss reinforcement events use
the native callbacks. The five active VM slots remain unchanged; a bounded FIFO
holds additional simultaneous team triggers. Native exit opcode 9 supplies the
existing checked advance/vote boundary. The ordinary co-op inventory carry,
explicit respawn, total-wipe retry and completion mechanisms remain in use.

Dynamic actor slots retain projectile provenance and separate audio lifetimes.
Captured enemy cues include their lifetime, including reuse within one tick.
Scripted/Use door start cues feed the existing positional loop synchronization;
endpoint snapshots retain their original bound. Original palette effects use the
native palette handler. Rendering still uses the shared co-op render request and
presentation ownership paths; no renderer or simulation clock was replaced.

## Validation scope

See the adjacent JSON report for commands, results and sealed evidence. Tests
distinguish input-driven play from controlled integration:

- First-level one- and two-player runs use normal gameplay input, earned weapons
  and health, and the real scripted exit. The old completion predicates require
  all spawned enemies/groups to finish. A test-only cleanup route supplies normal
  movement/fire input; it does not grant equipment, move actors or skip scripts.
- Controlled coverage opens all twelve maps at 1/2/4/16 players, checks observer
  agreement, package rejection/cancellation and roster subsets, all ten weapons,
  actual Prion conversion, Time Strike targets, respawn, native exits, inventory
  carry and retry. It exercises all 116 original scripts with fixture
  invulnerability and ordinary-enemy health injection. It does not assert that
  every independently queued script can finish without its campaign dependencies.
- Hidden native loopback frontends cover original selection/content matching,
  starting levels 0/6/11, 2-of-4 sealing, both Friendly fire settings, all three
  renderers and checked campaign completion. These exit tests explicitly queue
  the real ROM exit scripts; they are not a twelve-level input-only playthrough.
- Existing custom campaign, menu, effects, weapon, scheduling and renderer
  regressions are retained separately. Linux memory checks cover the native
  original-co-op and isolated audio fixtures, not the Windows renderer/device,
  full engine or physical LAN.

No new FPS, physical display, listening or full original-campaign manual
playthrough claim is made. ROM, installed packs, saves and historical reports
are preserved. Initial failed fixture attempts and their diagnostics remain in
the dated evidence directory.

## Final input-only test refinement

A stronger post-gate assertion found that the initial two-player input bot could
reach the native exit while its non-fighting follower was dead. That historical
5,064-tick result proves host exit only, not a valid team completion. The failed
assertion and original gate binaries/source are retained. The follower now uses
ordinary aim/fire input against nearby visible enemies. No production behavior,
world position, health, equipment or script state was changed for this refinement.
The final one-player run finishes in 5,409 ticks with 94 health; the final
two-player run finishes in 4,805 ticks with both players alive (100/78 health).
The all-player-alive predicate and all prior completion predicates pass in main,
no-Vulkan and a fresh Linux ASan/UBSan/leak run. The earlier full gate and original
integration sanitizer results remain applicable to the unchanged production code.
See post-gate/refinement.json for the three changed test artifacts and preserved
frozen gate copies; every other frozen gate input remains unchanged.

Final acceptance: **420876 original integration checks per build**, 41 CTests, eight multiplayer renderer cases, both menu/effect matrices, three existing co-op weapon suites, and six custom campaign teams (44 peers, 3,208 ticks each). Main, no-Vulkan and Linux original integration counts match.
