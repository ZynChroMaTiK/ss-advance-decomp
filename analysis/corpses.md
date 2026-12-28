# Persistent corpses (2026-10-30)

Extras > Keep corpses defaults toOff and applies to original and custom
single-player campaigns. Settingsv24 stores the boolean in byte11 bit5 of the
existing16-byte CRC record. Older settings default toOff and still reject that
reserved bit. The checkbox supports keyboard and mouse in all three languages.

The spawn release observer copies completed, visible enemy bodies immediately
before their normal world removal and slot release. A snapshot owns its body,
final animation/frame, facing and palette owner; it has no world/list links,
collision, AI, combat target or script-group ownership. A level retains up to
1024 snapshots. At capacity, further bodies expire normally; existing snapshots
are never evicted. This bound also caps render scratch and collection work.
Turning the featureOff clears snapshots; level changes/retries free them.
Already-expired bodies cannot be restored by turning itOn later.

Death animations and defeat notifications follow existing controllers. While a
completed corpse is still in the live pool, only its render snapshot suppresses
the expiry visibility flag. Its original timer, flags and release stay intact.
Retained bodies track floor movement through their sector's live floor height.
They do not add to spawn.scenery_count or world.entity_count.

Original rendering appends detached corpse projections in visited sectors after
live bodies, retaining wall clipping and the32-projection limit. Software and
Vulkan include them in shared depth ordering and reflected scenes. The100-slot
simulation pool and custom64-prop budget are unchanged. Shadow generation still
prioritizes the existing live-source budget.

Multiplayer currently has no separate corpse object. The dead player remains in
the same entity during its death animation, sets body flag0x40 once the death
camera is low, and the lifecycle respawns it in the301..399 tick interval
(normally tick301, about5 seconds at60Hz). Respawn unlinks and relocates that same
entity to a spawn point; no old body remains. Keep corpses is ignored in arenas,
including one-player hosted matches. Network protocol and checksums are unchanged.

Validation: native_corpses exercises natural enemy death/expiry with the option
Off/On, expiry presentation, live-slot reuse, continued persistence, native and
indexed corpse rendering, Vulkan validation, disabling the option and arena
respawn. settings_fields covers round-trip and old-version admission. The menu
and Win32 frontend checks cover translated layout, pointer/keyboard control,
saving, applying the setting and no music-bus changes for Extras. Native arena
and Vulkan regression suites pass. This is focused evidence, not a full campaign
playthrough. Screenshots: build/native-windows/test-output/extra-corpses-*.ppm.
