# Six achievement additions — 2026-12-27

The catalogue now has 24 active achievements, eight hidden. New stable IDs38-43
append without reusing retired bits. Existing names, icons and earned progress
remain intact; the three new regular awards appear before the secret group.

| ID | Name | Requirement |
| --- | --- | --- |
| 38 | Stop Hitting Yourself | An enemy infected by your Prion kills another enemy. |
| 39 | Groovy! | Kill either boss with the chainsaw. |
| 40 | Return to Sender | Kill 10 Gunrillas with the cannon, cumulatively. |
| 41 | Window Shopping (secret) | Enter Herkat Lower window sector28 and pick up the Tommygun before the secret wall opens. |
| 42 | No Shirt, No Problem (secret) | Equip the Mental-unlocked shirtless multiplayer appearance. |
| 43 | Waste of Time (secret) | Kill a kamikaze with Time Strike. |

All four combat achievements are singleplayer-only, including one-player co-op
exclusion. Native positive-health-to-dead transitions record cosmetic telemetry;
an equipped weapon or a hit without a kill cannot award them. Chainsaw uses the
explicit attacking weapon. Cannon uses its actual projectile and player owner.
Prion ownership is captured on infection, carried by fired projectiles and split
children, and cleared with actor storage. Delayed shots retain their credit when
the shooter slot changes. Time Strike retains a separate cosmetic caster because
its original source points at its target. None changes damage, canonical kill
credit, behavior, RNG or checked digests.

The window achievement observes consecutive local body movement and a successful
native pickup removal. Loading on the window, ordinary entrance, discontinuities,
death and merely carrying the Tommygun do not substitute for the sequence. The
sector101 ceiling or mover9 opening flag latches cancellation, including an opening
before entering the window or before pickup. Existing jump achievements are intact.

Shirtless Sam reuses the original ROM body, omitting the separate shirt overlay in
both original projection and pitched PC drawing. Multiplayer > Player config now
calls the selector Appearance. Its existing 16 colors remain; Shirtless is a 17th
choice only after all 12 base Advance levels have completed on Classic Mental.
Difficulty changes and ineligible attempts cannot supply that progress. SP and
co-op base completions count. Previous saves have no Mental-completion history,
so the new mask starts with this update. Selecting the appearance earns the secret
award. Singleplayer's appearance is unchanged. Co-op now applies roster appearances
to presentation on every new borrowed world without swapping App/game/menu owners.

SSACHV04 uses the reserved final four payload bytes for a saturated 16-bit Gunrilla
counter and 12-bit Mental completion mask. Profiles remain64 bytes, retain retired
fields, merge uncommitted counter deltas and union masks, and preserve strict V1-V3
meanings. Old bytes remain unchanged until new progress needs V4. Multiplayer
preferences use V5 only for appearance16; old versions still reject it. Lobby/arena
layouts are unchanged, with an added validated appearance value. Peers must be
updated to use the new appearance; all existing color values retain their meanings.

Each addition has a native16x16 icon with the existing eight-color palette and
one-pixel frame. All eight locked secrets share the same concealed badge/text.
The FIFO expands with the catalogue and still displays one3500ms toast at a time.

Both Release games are rebuilt. Focused tracker, storage, menu, frontend, native
weapon/Prion gameplay and old hidden-gameplay checks pass in both builds. Native
tests exercise both weapon modes, both boss types, actual cannon/Time Strike
projectiles, real Prion conversion, direct/delayed infection credit, corpse exclusion,
real Herkat movement/pickup and wall cancellation. GBA/Software/Vulkan appearance
captures differ from shirted Sam while canonical checksums stay exact. The broader
co-op frontend passes roster appearance application, renderer/effects/ownership,
host rules, transitions and its existing controlled lifecycle checks. UDP arena
and lobby checks cover the new appearance with host authority and invalid bounds.
Tracker/menu ASan/UBSan/leak component checks pass; this is not a full-engine claim.
All143 shared captures match across builds, all90 prior gameplay captures match,
and six root profiles remain byte-identical. The review exports all24 exact icons.

The first broad co-op Vulkan presentation check failed its no-materialization/
upload assertion; a fresh diagnostic run passes the original assertions. Its root
cause is not established. Keep that failure and the interrupted diagnostic run.
Other initial diagnostics are documented in the validation JSON; no predicates,
timeouts or gameplay rules were relaxed. No physical display/input/LAN, complete
manual campaign, listening or measured FPS claim is made.

Evidence, before/after sources, binaries and the spoiler-marked icon review are in
build/achievement-expansion-2026-12-27. Prior reports remain historical.
