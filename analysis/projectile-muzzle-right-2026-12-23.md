# Projectile muzzle offset — 2026-12-23

Player rockets, Prion shots and cannonballs now start 8 world units to the view's
right, retaining the existing 80-unit forward and 32-unit downward muzzle offset.
The side offset rotates with view yaw. Near-wall shortening retracts forward and
side offsets together, reducing the side offset proportionally below 8 units.
Pitch still affects the forward launch distance and height through the existing
path. The requested change affects the shared weapon runtime across solo and
multiplayer and all renderers; it does not move the weapon sprite itself.

Only `src/weapon_runtime.c` changes production behavior. Existing shot heading,
vertical targeting compensation, cadence, sprite collision bounds, cannon fuse,
enemy projectiles and wire formats retain their policies. No renderer code,
ROM, packs, saves or cosmetic assets change.

Validation evidence is in `build/projectile-muzzle-right-2026-12-23`:

- Main Release, Vulkan-disabled game/check and isolated co-op acceptance builds.
- All 38 CTests passed.
- 3,261 native sprite/anchor/contact assertions, also passing without Vulkan.
  Added cardinal and diagonal view-angle checks for all three projectile weapons.
- Prion targeting, special weapons, boss projectiles and chase aim checks passed.
- All three co-op weapon suites passed using admitted 2/4/16-player fixtures,
  including Original, Software and Vulkan draws and solo-baseline comparisons.
- Linux component ASan/UBSan/leak replay passed 3,253 assertions.
- Six fresh 2/4/16-player campaign teams, both Friendly fire settings, completed
  in 3,208 ticks with matched peers. FF-on runs each dropped and duplicated five
  protocol message categories. Original input, limits and assertions were retained.

Campaign completion results and source/binary checksums are recorded in the
companion validation JSON. Historical reports and
the previous executable/source snapshots are retained. The tests use hidden
Windows windows, muted audio and UDP loopback; this is not a physical display,
physical LAN, listening or full-engine sanitizer claim.
