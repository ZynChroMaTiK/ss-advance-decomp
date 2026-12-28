# SE1 difficulty policies and Mental unlock — 2026-12-25

Alternate balance exposes Tourist, Easy, Normal, Hard and Serious. Mental appears
only after every level in the selected campaign has a recorded Serious completion.
Its label blinks in both the singleplayer difficulty list and host co-op settings;
the invisible phase retains the same input target. Original keeps its three ROM
labels and behavior. Custom campaigns now use the difficulty selector when
Alternate is enabled. Deathmatch is unaffected.

## Reference policy

The reference is Croteam's public Serious Engine1.10 source, pinned to
`b408e88a16fd01aa1cfd0e0a999c86c2c1437c9e`. Relevant sources are
[Game.cpp](https://github.com/Croteam-official/Serious-Engine/blob/b408e88a16fd01aa1cfd0e0a999c86c2c1437c9e/Sources/GameMP/Game.cpp),
[SessionProperties.cpp](https://github.com/Croteam-official/Serious-Engine/blob/b408e88a16fd01aa1cfd0e0a999c86c2c1437c9e/Sources/GameMP/SessionProperties.cpp),
[EnemyBase.es](https://github.com/Croteam-official/Serious-Engine/blob/b408e88a16fd01aa1cfd0e0a999c86c2c1437c9e/Sources/EntitiesMP/EnemyBase.es),
[Player.es](https://github.com/Croteam-official/Serious-Engine/blob/b408e88a16fd01aa1cfd0e0a999c86c2c1437c9e/Sources/EntitiesMP/Player.es) and
[PlayerWeapons.es](https://github.com/Croteam-official/Serious-Engine/blob/b408e88a16fd01aa1cfd0e0a999c86c2c1437c9e/Sources/EntitiesMP/PlayerWeapons.es).
Excerpts and the distinction from a modified local source tree are recorded in
the evidence directory's reference JSON files.

| Policy | Tourist | Easy | Normal | Hard | Serious | Mental |
|---|---:|---:|---:|---:|---:|---:|
| Incoming damage |25%|50%|100%|150%|200%|150%|
| Damage to enemies |200%|100%|100%|100%|100%|100%|
| Enemy movement/turn rate |100%|100%|100%|125%|125%|125%|
| Effective attack intervals |100%|100%|100%|80%|80%|80%|
| Loose ammo/cap multiplier |2|2|1|1|2|1|
| Spawn/regular health cap |200|200|100|100|100|100|
| Super-health cap |300|300|200|200|200|200|
| Regular combined armor cap |200|200|100|100|100|100|
| Regeneration |1 HP/s to200|None|None|None|None|None|

EnemyBase uses movement speed for its fire-time calculation. SE1's separate
attack-speed array is not the effective enemy cadence. Tourist's outgoing
multiplier comes from GetGameDamageMultiplier. Mental uses Hard's policy, with
0.5s fade-in,0.5s visible,0.5s fade-out and0.75s invisible. The entity phase offset
123.456s is represented with integer time. Health regeneration uses only active
simulation ticks, never presentation or audio time, and does not revive players.

Armor absorbs two thirds of damage until exhausted. Tourist/Easy ignore self
projectile/explosion damage; harder modes do not amplify self damage. Ammo caps
are scaled and capped at999, and loose pickups use the matching multiplier.
Health and armor carry across maps in Alternate; retries restore the entry and
respawns use the difficulty's starting health. Reapplying display settings does
not grant health/ammo. Rounding follows the native integer health representation.

Advance's authored maps, enemy types, encounters, weapons, loadouts and continue
system remain in place. Six SE1 indexes map separately onto its three loadout
tiers; no absent SE1 difficulty-specific spawn filters, armor-shard/super-armor
assets or boss encounters are invented. Fixed50% Tommy/Minigun armor on the two
Advance bosses is retained from the user's requested balancing direction; it is
an adaptation, not a universal SE1 boss rule. Weapon cadence/ammo consumption,
boss phases and deaths, projectile offsets/bounds/fuse remain intact.

## Unlocks, multiplayer and rendering

The versioned `save.dat.serious` sidecar (or `<custom-save-path>.serious`) stores
per-campaign Serious level masks. It accepts Serious completions in either balance
mode, merges one completion under a lock, flushes and atomically replaces the
file, and never overwrites unreadable progress during an ordinary update. Clear
Data explicitly clears it. Existing saves have no difficulty history and cannot
be migrated into a proved Serious unlock. Playing only the last level cannot
grant the full-campaign unlock. Campaign content identity separates custom
campaigns; host roster, starting map and rule changes do not create new progress
keys. Switching balance during a solo level disqualifies that attempt.

The host must have the unlock to select Mental in co-op. Guests can join that
host without having unlocked Mental themselves. Successful committed map advances
and final completion record progress locally. Original and legacy alternate
descriptors retain their meanings. New SSACSP06/SSACOR04 descriptors bind the six
indexes; legacy SSACSP05/SSACOR03 stay three-index policies. Guest content matching
covers both. New alternate sessions require updated peers. The new full index and fractional regeneration are in revision2's
checked digest. Local rendering settings cannot change host gameplay policy.

Mental enemy visibility is detached presentation metadata. Ordered pixel coverage
is shared by the indexed GBA raster, Software triangles and Vulkan shader; the
GPU path remains resident. The original projection record is unchanged, native
sample validation still runs, material keys include fade, godray depth coverage
matches and hidden actors do not leave visible shadows. Dead actors remain opaque.
No collision, damage, AI or network clock depends on the selected renderer.

## Validation and preserved diagnostics

Main/all and a fresh no-Vulkan build pass. Both balance suites pass4,378,353 checks,
including all six policies, real hitscan cadence/ammo, two boss phase/death
sequences, host isolation, retry/advance/respawn and120 controlled ticks on each
of the12 original levels with both observers. The new sprite raster test checks
all256 fade values, pixel/depth parity, zero-fade compatibility and malformed
sample rejection even when fully invisible. Menu tests cover locks, campaign
isolation, blink pixels, stable hit targets, guest read-only settings and mode
remapping. Windows persistence tests cover concurrent/stale writers, clear,
read-only files and malformed data.

Software and Vulkan scene tests cover the same faded actor under three pitches
and clipping cases. Existing broader CPU/GPU scene comparisons retain their
documented raster differences; they are not claimed universally pixel-identical.
The dedicated fade-quad matrix and resident pipeline pass with no Vulkan
validation errors. All45 CTests, both co-op frontend variants and the no-Vulkan
deathmatch frontend pass. Linux ASan/UBSan/leak checks cover the focused components.
Final label normalization and the menu pointer bound repair were followed by main
and no-Vulkan rebuilds, fresh menu checks and45 CTests. These are controlled functional checks, not a full input-only campaign,
subjective balance review, physical display/LAN/listening or full-engine sanitizer
claim. There is no new FPS claim.

Earlier three-difficulty work was superseded by the user's expanded scope; its
partial runner and diagnostics remain. One new render fixture initially assumed
its scripted enemy was already alive; it now explicitly prepares that controlled
living body. A separate GPU quad fixture initially failed to initialize the
caller-owned background; the diagnostic captured a nonzero background at a fully
hidden pixel. Initializing the background fixed the fixture without changing the
renderer or relaxing its pixel assertion. Keep all those logs and the archived
failed quad executable. Old reports and all protected inputs remain unchanged.

The first no-Vulkan frontend run lost its loaded-campaign lobby at the unchanged
lobby assertion after passing catalog, settings, controls, solo and original-map
cases. Its log is retained. An isolated rerun of the same executable and assertions
passes; the cause of that initial loss is not established. Four older Python ROM
wrappers now include the new host fields. A focused C/ctypes comparison verifies
all56 sizes and field offsets without overwriting their historical ROM reports.

The first sanitizer run passed the policy and lifecycle components, then caught
an actual out-of-bounds write in the mouse hit-test array: it still held five
rows while unlocked Mental needs six. The array now holds six; the same Mental
click assertion passes in a fresh ASan/UBSan/leak menu run. The settings component,
which was not reached in the first run, also passes. The initial diagnostic and
pre-fix menu source are preserved.

Commands, hashes and preservation counts are in the validation JSON. Evidence is
under `build/se1-enemy-balance-2026-12-25`; `seal.py --check` is read-only.
