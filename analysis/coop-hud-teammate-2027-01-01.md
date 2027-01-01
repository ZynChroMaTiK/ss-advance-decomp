# Co-op Original HUD and trailer teammate

The human co-op take exposed two independent failures: no local weapon/stat
sprites with the Original HUD, and the local capture teammate sending fire
intent without producing shots. The rejected Baths recording remains intact.

Co-op deliberately omits HUD objects from its canonical sprite pool. Its detached
weapon path also bypassed the Original HUD's six anchored output layers. The
observer now constructs a detached snapshot from a 74-object HUD template created
once per world, copies its local weapon into its own slot, and uses the shared
HUD/weapon compositor. All 16 observer slots fit without reserving 16 HUD weapons.
No per-frame pool allocation is needed. Original stats, ammo, score, clock,
reticle and notices use the existing artwork and handlers. Lives are hidden in
co-op, which uses respawns. Third-person hides the weapon while retaining stats.
The clock uses the same capped co-op simulation counter as the Classic HUD.

Number layouts are primed before drawing their digits; the original handlers
normally depend on the previous tick's layout. HUD handlers receive copied state,
so their unlimited-ammunition and notice updates never reach live inventories or
simulation flags. Canonical sprites, damage, input/wire formats, saves, simulation
timing, renderer scheduling, audio, assets and singleplayer/deathmatch paths are
not changed.

During the subsequent recording reset, the user explicitly requested deletion
of both co-op takes to free space. The 14-14-37 and 14-35-36 MKVs were deleted,
freeing 1,356,329,129 bytes; the seven earlier gameplay takes remain. The local
capture helper's 600-second lobby wait limit was removed after it expired while
waiting for Start game. Host disconnect detection and host-owned start remain.

The trailer helper requested a weapon on every tick, repeatedly restarting weapon
lowering. It now sends selection only when its desired weapon differs from the
actual requested weapon. Production weapon-selection semantics are unchanged.
Logs and the combat regression inspect actual shot serials, not just fire input.
In the controlled 600-tick Baths test, the previous selection behavior produces
zero shots for either bot despite 690 firing inputs. The fixed behavior produces
11 and 7 shots and five total enemy kills, retaining every before/after decision
digest. These are controlled fixture results, not a manual combat playthrough.

Evidence is under `build/coop-hud-teammate-2027-01-01`: scoped before/after diff,
both Release build logs, old-fixture admission failures, HUD-layout diagnostic,
expected failing old-selection regression, final tests and enhanced-weapon Vulkan
HUD image. The new HUD gate covers 132 renderer/observer cases across six checked
2/4/16-player teams, both Friendly Fire policies and GBA/Software/Vulkan. Existing
15,400 simulation steps, 870 draws, all particle types, overflow and canonical
state isolation also pass. Both native frontend configurations exercise launcher,
host rules, controls, all admitted renderers, solo co-op, retries, exits and return.
No measured FPS, physical LAN, full manual campaign or engine sanitizer claim.
