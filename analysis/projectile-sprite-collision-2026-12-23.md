# Projectile sprite collision, 2026-12-23

Player-fired rockets, cannonballs and Prion shots now use fixed collision
envelopes derived from the original actor sprite dimensions and origin offsets.
The low-level ROM creation and contact routines remain unchanged. Native game
initialization binds the new policy for solo, deathmatch and co-op, independently
of GBA/Original, Software or Vulkan rendering.

## Geometry and aiming

The bind copies dimensions from resources 0x0f, 0x5a and 0x5f before cosmetic
overrides. It uses the first available mip's world scale and the union of all
directions/frames, including mirrored horizontal extents. Calculations use
integer 16.16 coordinates and outward rounding. No pixels, camera, selected mip,
renderer or observer state controls gameplay. These are conservative bounding
volumes, not per-pixel silhouettes or an oriented rocket model.

| Player projectile | Horizontal radius | Height | Bottom relative to sprite anchor |
| --- | ---: | ---: | ---: |
| Rocket | 34 | 32 | -18 |
| Cannonball | 16 | 32 | -2 |
| Prion | 30 | 56 | -26 |

Previously all three used radius 16/height 16. The world movement query now also
requires vertical overlap for these sized player shots. Existing shooter
immunity, pickup handling, static-prop policy, enemy projectile behavior and
ordinary entity contact are retained. Wall clearance, ceiling/floor contact and
cannon bounce consume the new body dimensions through their existing routines.

Creation shifts the physical body to the sprite envelope's bottom. Read-only
render offsets and impact-particle positions restore the original sprite anchor,
preserving the common visible muzzle and floor alignment in all renderers.
Speed, firing intervals, damage amounts and the cannon's age>480 fuse are intact.

The larger Prion volume exposed a pre-existing trajectory offset: a shot launched
32 units below the sight line continued parallel to it, clipping the floor before
an aimed-at low enemy. For a detected target, sized weapon shots now adjust their
vertical launch slope to converge onto the existing sight line at the target's
forward distance. The muzzle anchor and sight aim point stay unchanged. No target
selection expansion, wall bypass or target hit guarantee is introduced.

## Verification

Evidence is in `build/projectile-sprite-collision-2026-12-23`; prior files,
executables and failed diagnostic attempts are retained there.

- Main Release and Vulkan-disabled game/frontend builds pass.
- All 38 focused CTests pass, including the four route completion tests and the
  new sprite-collision test. The new native fixture passes 2,237 assertions for
  dimensions, origins, exact horizontal/vertical edges, original contact
  isolation, initialization and cannon expiry at tick 481 with unlimited range.
- Linux GCC `-Wall -Wextra -Werror -pedantic`, ASan/UBSan/leak component checks
  pass 2,229 assertions. The separate original-runtime regression passes 37,132
  assertions over 16 maps. The component sanitizer copy omits the full native
  launcher initialization block; this is not a full-engine sanitizer claim.
- Existing Prion targeting, special weapons, boss projectiles and chase aiming
  pass. Prion targeting covers 10 converted types and 8,951 checks; special weapons
  covers 16 maps and 32,461 checks.
- Rocket, cannon and Prion co-op suites each pass 44 observer/map cases and 31,680
  ordinary solo-baseline steps, plus capacity/reuse fixtures. They draw Original,
  Software and Vulkan and compare canonical simulation state. Final logs are
  `coop-*-03.log`; earlier failing diagnostic logs remain preserved.
- The multiplayer renderer verifier passes all 8 main/no-Vulkan menu, deathmatch
  and co-op cases with synchronization validation enabled.

Six fresh campaign teams pass with 2/4/16 players and both Friendly Fire settings:
44 Windows processes, 3,208 ticks per team, matching peer digests, complete death/
respawn/wipe/retry/boss/exit/completion coverage, and five dropped/duplicated packet
categories in each Friendly Fire run. See `teams-02/validation.json`.
These are hidden Windows windows, muted output and UDP loopback; no physical LAN,
listening or physical-display claim is made.

## Fixture adjustments and preservation

The old rocket/Prion packages failed current admission; fresh packages were
generated in this dated directory with no edits to historical files. Parked
rocket rows now have 80-unit spacing to avoid overlap between 68-unit diameters.
The rocket suite retains its original 720-tick ordinary flight/completion checks;
when earlier impacts keep reusing one free slot, a separate bounded parked volley
checks retired authored-slot reuse against the independent solo scheduler.
The required reuse, capacity and completion assertions remain.

The campaign packages generated for this work match the latest accepted lobby
fixtures byte for byte. The old bot fired both players' converging rocket streams
simultaneously, making the larger missiles collide on approach and causing
self-damage. The guest now begins firing 21 ticks later, half an original rocket
interval. This changes scripted input only. The runner retains the 1800-tick map
limit, positive remaining ammunition, real damage, full death wait, inventory
restoration, team wipe/retry, boss/Ankh/exit and unanimous completion assertions.
The failed simultaneous-fire runs are retained under `teams`.

No ROM, mod pack, save format, network format, renderer implementation or static
launcher allocation changes are part of this work. Original enemy projectiles,
Time Strike and visual-only particles retain their existing collision policy.
The earlier mod-cache investigation remains a separate diagnosis.
