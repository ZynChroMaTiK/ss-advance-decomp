# Classic explosion knockback — 2026-12-26

Classic enemy mode now gives players and small enemies horizontal explosion momentum in singleplayer and host-controlled co-op. Eligibility is captured before damage, so a lethal blast moves the resulting death sprite too. Real fired rockets and the kamikaze controller are covered, rather than only injected velocities.

## Behavior

Eligible enemies are non-boss CD–D6 actors with collision radius at most 50 world units (CD, CF, D0, D1, D3 and D5 with stock bounds). Large enemies and bosses do not move. This is an Advance gameplay adaptation, not a claim of exact Serious Engine blast parameters.

The existing radial hit/occlusion/damage calculation supplies attenuated blast strength. Horizontal speed is strength/8, capped at 16 world units per tick per component after accumulation. Direction uses deterministic integer arithmetic. Momentum decays by 7/8 each 60 Hz simulation tick and stops below 1/64 unit. At most four-unit axis substeps use the existing world collision paths; blocked axes stop independently. No vertical impulse is added. Coincident blast centers do not select an arbitrary direction.

Momentum is independent of walking velocity and ordinary contact impulses. It advances once per simulation tick, including death animation ticks, without being doubled by fast converted-enemy updates. Retained enemy corpses are saved at the displaced final position. Player respawn clears momentum and retains the existing removal of the previous death sprite. Existing already-dead/render-only corpses are not made into new explosion targets. Co-op friendly fire off prevents teammate blast displacement. Self-knockback can still occur when Classic low-difficulty self-damage is suppressed.

## Compatibility

Classic revision 3 adds blast motion. Existing revision 2 retains all previous Classic difficulty, regeneration, armor, ammo, movement and Mental rules without the new impulse. Original and revision 1 behavior remain intact. New custom packages use SSACSP07; new base-campaign descriptors use SSACOR05. SSACSP06/SSACOR04 retain revision 2. Older layouts and their meanings remain supported; saved Extras preferences and command/transport layouts are unchanged.

New launch matching searches both current and previous Classic descriptors. Blast components enter the canonical gameplay digest only for revision 3. Old digest layouts remain intact. Updated peers are required for the new physics. Deathmatch continues to use its existing Original balance policy.

SsaEntity has two appended internal fields. Five Python ctypes declarations were extended accordingly and checked against native size/offsets. No renderer or asset changes were made for this task; existing sprite transforms consume the displaced entity position.

## Validation

- Main and no-Vulkan Release game builds succeed.
- New blast suite: 3,781 checks on both native builds. Covers all balance revisions, all 12 enemy sizes/types, lethal and nonlethal hits, player rockets, actual kamikaze explosions, dead sprite movement, walls, decay, retained corpses, friendly fire, both co-op observer slots, canonical state and respawn. Base-campaign revision 2/3 descriptors round-trip byte-exactly for all six difficulties with distinct identities; custom descriptors round-trip in the co-op matrix.
- Existing enemy-balance suite: 4,378,353 checks on main and no-Vulkan builds, including original campaign maps, difficulty rules, lifecycle and bosses.
- Native corpse/rendering regression: 10,086 checks pass.
- Linux ASan/UBSan/leak checks pass the blast and existing enemy-balance suites. See the final sanitizer logs for the expanded descriptor round-trip run.
- Five Python/native entity layout checks pass.
- Frontend host/guest checks and final outcomes are recorded in the accompanying validation JSON and fresh logs.

No new FPS, physical display/LAN/listening, full-engine sanitizer or whole-campaign acceptance claim is made. These are focused gameplay/component and automated frontend checks.

## Preserved diagnostics

Evidence is in `build/classic-blast-2026-12-26`, including production-source/executable before copies and all unsuccessful attempts. Initial blast fixture failures were corrected to use the actual friendly-fire session setting and to wait for dormant encounter activation; the damage/movement assertions remain. Balance/front-end assertions that encoded literal revision 2 now use the current revision constant. The old frontend scrollbar fixture expected six rows; its exact assertions now match the already-existing seven-row viewport, with no menu production changes.

The optional ROM world oracle passes 14,000 entity predicates, then fails its spatial-map pointer assertion. The backed-up pre-change world and motion sources with their prior entity layout fail at the identical assertion. This is retained as a baseline limitation, not reported as a passing regression.

An initial FFI helper named ctypes.py shadowed Python's standard library and accidentally reran the helper. It was renamed; duplicate added fields were removed and final layouts verified. The five FFI `before` copies had already been overwritten with intermediate layouts, so they are retained honestly as intermediate evidence. `pre-ffi-reconstructed` is explicitly reconstructed, not an original snapshot. Production-source before copies were unaffected. Initial missing-target and missing-cmake sanitizer invocations are also retained.
