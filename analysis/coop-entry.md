# Frozen co-op world construction

Subsequent milestone: [private shared traversal](coop-motion.md) can now move
all slots on explicitly supported dry maps without actors or controls. The
constructor below still returns a tick-zero entry; ordinary campaign ticks and
progression remain blocked. Co-op campaigns are not yet playable.

The next entry-17 milestone constructs an independent native world from an
admitted co-op preview, including all canonical player slots. It is a **tick-zero
entry only**, with no playable co-op session. The roadmap remains 17/18 complete.
Shared simulation, combat, encounters, progression, inventory carry/rewards,
death/retry, networking and editor/launch integration remain unfinished.

## Implemented behavior

`ssa_coop_preview_build_entry` selects a map and observer from a loaded
`SsaCoopPreview`, then builds a `SsaNativeGame` at its stable caller-owned address.
It does not change the campaign index, set an active campaign game, capture a
checkpoint or advance a story panel. Each map preview is a fresh entry, including
when the campaign requests inventory carry; this API does not implement a map
transition or carry policy.

The constructor independently reloads and validates the map and revalidates the
team starts. Every player receives exactly its own admitted marker. The new
strict spawn path never substitutes another player's marker or searches nearby
positions. Its collision failure removes all newly registered player bodies and
keeps the existing world entities and marker table intact. Competitive arena
spawning retains its existing behavior.

All 2..16 player records share one world, with stable canonical IDs independent
of the observing player. Each gets its own runtime, gameplay controller, weapon
controller, collision slide state and inventory. Authored starting loadouts are
copied to every player through the existing loadout rules; maps without a loadout
retain the original fresh-entry defaults. Existing original player body types,
collision rules, weapon mechanics and actor animation layouts are preserved.

Original campaign actors, dormant encounters, scenery, geometry, palette and
material resources are initialized through the existing map consumer. This does
not activate encounters or run enemy AI. The observer determines camera and local
body visibility in the render snapshot; the shared entity state stays identical.
All player appearances use the existing campaign assets. No gameplay HUD is
allocated for these private render-only entries, avoiding the original sprite
pool limit with 16 weapon controllers. Original HUDs/fonts/layouts stay unchanged
for normal single-player and competitive sessions.

The resulting game owns its map, scenery, texture and player storage. The source
co-op preview can be freed after successful construction; only the ROM remains
borrowed. Construction failures clean up transferred resources, and attempts to
initialize an already-loaded output leave that game intact.

## Explicit boundaries

`SsaNativeGame.coop_entry` distinguishes these worlds from single-player and arena
games. Ordinary `tick`/`step`, single-player carry capture/application, campaign
checkpoint/exit progression, arena-rule application and artwork reload reject
them. No arena flag or frag limit is enabled. This prevents an unfinished co-op
world from entering single-player scheduling or save/progression paths.

There is no public launcher/menu mode, transport descriptor, package kind,
checkpoint format or new authoring format. Continue to use the private
[spawn admission compiler](coop-admission.md). The constructor is a native
integration API, not an instruction to launch the ZIP as a campaign or arena.
Tick-zero agreement does not prove deterministic simulation: existing local-player
coupling in damage, AI targeting, events, movers and presentation must be addressed
and tested before the ordinary-tick guard can be replaced by a co-op update path.

## Verification

Build `ssa_coop_entry_check` and `ssa_native_game`, then run:

```powershell
python scripts/test-coop-entry.py
```

The gate constructs both maps for every observer in 2-, 4- and 16-player fixtures:
44 observer/map combinations across BSP, convex and wide-coordinate maps. All
render in Original, Software and Vulkan. Tests compare admitted positions,
headings, loadouts, canonical runtime bindings and shared state across observers;
check camera/local-body visibility; compare palette, map and inventory with a
normal single-player entry; and verify rendering does not advance the simulation.

The gate also exercises collision rollback with a solid scenery blocker, cleanup
after invalid ROM initialization, malformed/tampered input, loaded-output
protection, ordinary tick/carry/checkpoint/exit/reload rejection, and rendering
after the source preview is freed. The corresponding single-player worlds still
capture carry and run their normal first tick.

The admission, campaign browser, arena selection, arena package and original
replacement-pack multiplayer gates remain regression coverage. Evidence is in
[coop-entry-validation.json](coop-entry-validation.json). No co-op combat,
network match, campaign playthrough or manual editing session is claimed.
Asterion, installed user packs, the ROM, saves and all 33 scrapped exclusions
remain intact; the later showcase is separate work.
