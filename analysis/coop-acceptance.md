# Co-op campaign acceptance

The Windows [launcher guide](coop-frontend.md) covers playing a campaign.
This test exercises one uninterrupted session per team from hosting through
return to setup. The [runner](../scripts/test-coop-acceptance.py) starts a
separate Windows process per player on loopback UDP. It compares the verified
gameplay digest across the entire roster at the wipe, all three exits and
completion. The checked owner also requires agreement on each committed tick.

## What the players do

The [campaign builder](../tests/coop_acceptance/campaign.py) uses the ordinary
compiler, three maps and a start per slot per map. All health, ammo, positions,
hazards, encounter bindings and exits are authored before export. The
[Windows peer](../tests/coop_acceptance/peer.c) drives the game through menu
and input messages. It only reads the borrowed world.

1. In the first map, slot 1 fires two rounds and walks into lava. The other
   players stay on dry ground. The guest waits through the original death
   delay and presses R once. All peers check that the returned player has
   100 health, the same weapons and exactly the ammo held at death.
2. Everyone walks into the lava. The last survivor dies from regular damage.
   Every player votes to retry. The test checks the accepted entry health
   and ammunition, then the host walks backwards into the exit.
3. On each of the next two maps, the team takes fire from an original boss.
   The host waits before firing so the controller has time to attack. The
   test checks actual damage, ammo consumption and the defeat flags. The
   last map also spawns a regular enemy after the first kill.
4. The host walks into each exit. Everyone votes to advance or finish, waits
   for completion agreement, then returns to co-op setup. The test checks
   renderer selection, Vulkan validation errors, host audio submission,
   released ownership and the parked menu game.

## Coverage

All six teams passed on 2026-12-19. Each of the 44 processes ran 1,524
simulation ticks. The first death occurred at tick 150 with 98 rounds left.
Slot 1 returned at tick 457 with 98 rounds. The wipe followed at tick 990.
Retry restored 100 rounds. The team exited after 41 more ticks, then cleared
the boss maps in 243 and 250 ticks respectively. The boss attacks first
damaged the host on ticks 134 and 182 of those maps.

| Team size | Map profile | Co-op audio | Player views |
| --- | --- | --- | --- |
| 2 | BSP | Original ROM | Original with Software or Vulkan |
| 4 | Convex | Sparse soundtrack and sound replacements, event XM | Original, Software and Vulkan |
| 16 | Wide convex | Full soundtrack and sound replacements, event XM | Original, Software and Vulkan |

Each size runs with Friendly fire off and on. With it on, a loopback relay
drops the first handshake hello, acknowledgement, checksum, command and vote
packet on the slot 1 connection. It duplicates the matching retransmission
of each one. The other players use direct loopback. The normal network code
must recover without synthetic input or changing the team roster.

The games use real clocks and the production checked frame loop in hidden
windows. Tests provide the picker result, simulate foreground focus and send
keyboard and mouse button events. The host uses muted Windows waveOut and
guests play silently. No live geometry, position, inventory, damage, timer or
other simulation edits are used. The fixture uses low authored boss health
and a reset loadout on map changes. The [boss component tests](coop-boss.md)
cover the longer reinforcement cycles. The [network tests](coop-checked.md)
cover carry, cancellations, disagreement, packet stalls and departures.

This covers generated campaigns on one Windows machine. It does not establish
physical LAN or Internet performance, manual file dialog operation, an audible
listening test or compatibility with every user-authored campaign.

## Reproduce

Use a Windows Release build with the Vulkan SDK, a working Vulkan device,
Windows audio and the supported ROM in `orig/SSA.gba`. Run the existing
[launcher checks](coop-frontend.md#integration-and-verification) first. From
the project root run

```powershell
cmake -S tests/coop_acceptance -B build/coop-acceptance/native -A x64
cmake --build build/coop-acceptance/native --config Release --target ssa_coop_acceptance --parallel 8
python scripts/test-coop-acceptance.py
python scripts/test-coop-acceptance.py --audit-only
```

The standalone CMake project builds the engine libraries in a separate directory
and links the same dependencies as the launcher test. The runner creates
`build/coop-acceptance/campaign-{2,4,16}.zip` and one log per slot under
`build/coop-acceptance/team-<size>-<friendly-fire>/`. The ZIPs also work in
**Multiplayer → Co-op campaigns**. The audit reads the logs again, checks
the [report](coop-acceptance-validation.json), executable, sources and inputs
and invokes the previous regression audits.
