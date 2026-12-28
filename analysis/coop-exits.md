# Private co-op original exit eligibility

Entry 17 remains partial; 17 of 18 retained features are delivered. Private
traversal now collects the original Ankh (thing48, item0x3f), and the session
owner exposes a read-only check for the current map's existing completion mode.
The source compiler and SLADE exit inspector already author both modes. Their
formats, named exit bindings and linear campaign routes are unchanged.

## Shared collection

Ankh activation uses the existing sector, event, switch, kill-count and delay
conditions. Collection uses the original world-cell pickup contact and removal
path. The first eligible canonical player consumes the shared item once; it
does not grant inventory, score, a new objective, a drop or a reward. Private
co-op still suppresses pickup presentation/audio and serial-link requests.

As in an ordinary custom campaign, `ankh_collected` becomes true at the next
active control phase after the activated Ankh is removed. Merely standing near
a dormant Ankh does not complete it. Pausing or rejecting the command batch
cannot consume the item or latch pending collection. Preflight bounds both exit
flags to 0/1, requires exactly one authored Ankh for Ankh-mode maps and rejects a
collected flag without a removed, activated Ankh. Other unsupported pickup
classes remain excluded. Sector-mode maps may contain original Ankhs, but their
collection does not replace the map's sector exit condition.

## Read-only session predicate

`ssa_coop_session_at_exit(session)` returns 1 only for an idle, active,
unpaused, error-free attempt after at least one tick, with every canonical
teammate alive and registered:

- **Sector mode:** any teammate currently occupies the owned campaign's named
  exit sector. The result becomes false when the last teammate leaves.
- **Ankh mode:** shared Ankh collection has reached the next control phase.
  Occupying the named sector alone is insufficient; collection does not also
  require the team to stand there, matching the original mode.

Tick-zero, invalid, busy, paused, failed and fatal attempts return 0. A fatal
tick takes precedence even if another player stands at the exit or the Ankh has
already been collected. Explicit retry rebuilds the same authored entry with
the Ankh restored, collection cleared and a fresh generation. Cancellation keeps
the old fatal attempt intact.

The predicate is advisory and read-only. It does not freeze simulation, latch a
sector exit, finish a map, award completion bonuses, advance a campaign or carry
inventory. Future advancement must revalidate the attempt generation and tick.
Ordinary single-player advance/checkpoint/carry APIs still reject co-op entries.
There is no completion UI, team vote, network message, new save format or
automatic restart.

## Verification

`python scripts/test-coop-exits.py` preserves source packages and tests BSP,
convex and wide-convex maps with 2/4/16 players:

- 44 observer/map cases and 1,760 ordinary single-player comparison steps;
- exact pickup counts, activation/armed times, collection flags and exit results;
- 276 exit-slot cases covering every canonical player under every observer;
- 22 simultaneous Ankh contacts, with canonical first-player consumption;
- existing switch/event/sector/delay activation for conditional Ankh maps;
- paused and rejected batches before and after removal, and invalid pickup/flags;
- 44 fatal/retry cases and 44 cancelled retries after exit eligibility;
- unchanged inventory/score, continued simulation and blocked ordinary progression;
- Original, Software and Vulkan drawing without simulation mutation.

These fixtures explicitly place players for contact and region coverage. Fatal
checks mutate only the test-owned world to a void floor; retry restores the
owned source map. They do not claim an uninterrupted campaign playthrough.

The original pickup integration sanitizer suite passes 10,015 assertions on all
16 maps, including 287 original pickups and 355 world queries. Its harness now
compiles the actual pickup/combat component dependencies instead of unrelated
frontends; strict compiler warnings and ASan/UBSan remain enabled. The
[validation report](coop-exits-validation.json) binds current sources, binaries,
sanitizer evidence and the existing co-op/editor/arena/browser/multiplayer gates.
All 55 backend files remain identical in both native/editor distributions.

Remaining work includes other enemy controllers, weapon/projectile dispatch,
conversion, team/self-damage, individual player lifecycle, actual map advancement
and inventory carry, audio, co-op network admission and launch. All 33 exclusions
remain; Asterion, installed packs, ROM, saves and the later showcase are preserved.
