# Authored campaign gameplay

Lava update (2026-10-28): architecture surface `2` now gradually damages grounded
players and enemies: 10 base damage per half-second of active simulation, through
normal difficulty, armor and hurt/death handling. The material tag controls this
independently of palette indices; dry and water surfaces are safe. Airborne bodies
are safe until they touch lava. This requires no mod rebuild or manifest change.
See [lava damage](lava-damage.md) for implementation and validation scope.

Implemented 2026-10-25. The editable `.gro` format now supports original enemy
controllers, original weapon/item pickups, encounter conditions, per-map loadouts,
NETRICSA text and custom sky panoramas. The installed
Asterion example has six levels, three in Egypt and three in Rome. Each episode
uses its unchanged original world palette and separate artwork. The last map
requires collecting its golden ankh after defeating the defenders.

Custom exits now enter the original completion intermission before advancing:
time bonus, ammunition bonus, skippable counts, full final greeting hold,
and the chosen Original/Classic HUD. World simulation and XM playback stop during
the tally. Custom map index modulo 12 supplies the original par-time/greeting
slot; tallied score is carried into the next map/checkpoint exactly once. Chapter
and final story panels follow the greeting. Original save/high-score records are
not touched. Legacy static previews and smoke-mode progression keep their prior
behavior. The frontend regression exercises all six exits, both HUDs, chapter
ordering, frozen world counters and score carry, not a full campaign playthrough.

Asterion 0.4.0 adds eight 32x32 architectural detail materials, eight revised
64x64 main walls and two 128x32 short-railing textures in the exact original
episode palettes. Ten props per map now frame entrances/courts and occupy central
or raised display positions. See the example README and architecture-prompts.json.

## Authoring

Enemy definitions can set `baseType` to an original WOD slot 5..16, and `health`
to zero (inherit) or 1..30000. They retain the recovered art, animation, body size,
AI, attacks and rewards. Pickup definitions bind original slots 26..44 except 30,
46..48, or 54..62; these include guns, health, armor, ammunition and the ankh (48).
`BASE-ACTORS.json` in the example maps IDs to names. These are adapters to original
behaviors, not arbitrary new AI, weapon controllers, custom actor animations or
new inventory-effect code. Nonempty unsupported overrides are rejected.
Authored health is applied immediately after the original activation handler,
before subsequent actors can hit the new enemy, and informs the health crosshair.

Place enemies as map thing type 101 and pickups as type 102. Set
`user_ssa_definition` to the registered definition. Positions, facing and stable
IDs remain in the editable map. Gameplay actors are floor-relative. A map thing's
optional `user_ssa_group` references the map definition's `gameplay.encounters`:

```json
{
  "gameplay": {
    "title": "Observatory",
    "encounters": {
      "ambush": {"activateSector": 3, "delayTicks": 35},
      "final-reward": {"afterKills": 8}
    },
    "loadout": {
      "weapons": [1, 2, 3], "selected": 3,
      "health": 100, "armor": 25, "ammo": {"3": 40}
    },
    "exit": "ankh"
  }
}
```

Conditions are conjunctive, once per level entry. A sector condition latches when
entered; delay starts when sector/defeat conditions are met. Delays use 60Hz game
ticks. Defeat counts include enemy infighting and suicide, independent of player
kill credit, so these cannot lock the final reward. Scheduled enemies wait if
their spawn would overlap the player. There is no arbitrary script execution.
Direct `gameplay.actors` records are also supported for programmatic authors;
the example uses map placements so SLADE displays and moves them normally.

Loadouts use engine weapon IDs, not pickup IDs. Chainsaw ownership is mandatory;
Colts/chainsaw use infinite ammo, while finite ammunition respects original caps.
Fresh or selected map entries use authored equipment; normal progression carries
earned inventory when `inventoryCarry` is enabled. Pending weapon acquisitions
are settled before that handoff so an exit cannot discard a freshly collected gun.

Map `netricsa` references an ordinary NETRICSA definition with `tactical` and
`strategic` text. The compiler wraps paragraphs to the original panel width.
Original weapon/enemy dossier behavior remains, including kill-based discoveries.
These discoveries survive normal transitions and gameplay entry checkpoints.
Normal entry follows story (if authored), NETRICSA, then the original fade into
gameplay. Custom map visualization was removed at the user's request. Retry
skips the briefing; smoke skips screens. Authored XM resumes for gameplay.
The original campaign's map screens and their music are unchanged.

## Doors and platforms

### Use switches (0.5.0)

`gameplay.switches` admits up to eight one-shot wall controls. Each has a unique
`id`, `line` (stable map linedef `user_ssa_id`, or numeric index), `onTexture`
(family alias), and `movers` (unique zero-based indices into `gameplay.movers`).
The wall's existing middle texture is its off state. Both states must be distinct
equally sized opaque textures. The wall must be outside movers. Normally it is
one-sided and changes its front middle texture. Wide convex maps also admit a
front lower-wall panel on a stationary step of at least64 units: both ceilings
must match, the front middle/upper textures must be absent, and neither side may
belong to a mover. This changes only the lower texture, using the same SSASWCH1
records; older consumers reject that geometry. Masked fences cannot be switches.
Unused on-state materials are included by the compiler even when not placed on
another wall. Example:

```json
{
  "switches": [{"id":"gate","line":"gate-switch","onTexture":"SWON","movers":[0]}],
  "encounters": {"defender":{"afterSwitch":"gate","delayTicks":35}}
}
```

`afterSwitch` combines with existing sector/kill/delay conditions; it is also
accepted on direct actor records. Switch-targeted movers wait until unlocked:
doors then open permanently, while lifts begin their normal repeating cycle.
Other movers retain their previous proximity/automatic behavior. Either of
multiple switches targeting a mover can unlock it. Switches without a mover or
actor target are rejected. Actions are declarative, not arbitrary scripts.

After native admission, the custom initializer registers ordinary switch records
and line specials. E, reach/facing checks, the HUD Use prompt, one-shot texture
swap and sound41 reuse the existing recovered interaction path. Only the trigger
enqueue callback is replaced for custom content; original ROM scripts retain the
default handler. A retry restores switches and encounters from map-entry state.

Scene and gameplay flag bit4 append `SSASWCH1` after movers: count/reserved u16,
count eight-byte records (line/off texture/on texture/mover mask), then 64 u16
actor switch references (zero means none, otherwise index+1; unused entries zero).
Native validation checks all bounds, one-sided geometry, duplicate lines, opaque
equal-size textures, moving-sector exclusion and actual action references.
`use-switches-v1` must exactly match embedded content; missing/extra scene flags
and trailing or truncated records are rejected. Older payloads are unchanged.

The six example maps use a 64-world-unit XY grid with continuous cardinal wall
UV phase and global vertical masonry alignment. Switch segments are 128x256
world units for 64x128 textures. Ordinary wall/ceiling repeats remain unscaled;
door travel and walkable step heights preserve their movement contracts.

`gameplay.movers` accepts up to8 records for BSP maps,16 for ordinary convex
maps, or25 for wide convex maps, with unique `sector` indices and
`kind: "door"` or `"lift"`. `speed` is 1..4 units per 60Hz tick, `waitTicks`
is 30..1800, and door `radius` is 128..2048 units. `lower` must equal the authored
floor; `upper` is the lift destination or exactly floor+224 for original doors.
Door sectors are authored open and close during initialization. They open near
living players/enemies, remain open while occupied, then close after the delay.
Lifts alternate between endpoints and pause at each. Passengers' floor contacts
are refreshed even while stationary. Original sector stepping, wall rendering,
collision and positional mover audio remain in use. Spawn points and initial
actors/props cannot occupy moving sectors. No arbitrary scripting is admitted.

Map v4 scene flag bit2 declares movers and must agree with the decoded content.
Gameplay flag bit3 appends `SSAMOVE1`, count/reserved halfwords, and 20-byte records:
sector, kind, speed, wait, radius, lower, upper, center X/Y, reserved (all 16-bit;
last four nonreserved fields signed). Native validation checks limits, headroom,
unique sectors, center containment and initial placements. Runtime packages must
declare exactly `sector-movers-v1` when present. Old v4 maps without movers retain
their bytes and capability set.

Wide maps with17..25 movers use `SSAMOVE2` with the same header and20-byte
records. Their switch/event blocks must consistently use `SSASWCH2` and
`SSAEVNT2`; mixed versions are rejected. SSASWCH2 records are12 bytes:
line/off/on/reserved u16, then mover mask u32. SSAEVNT2 records are36 bytes:
minX/minY/maxX/maxY i16, region/switch mask u16, mover mask u32, delay/reserved
u16, then all/any dependency masks u64. Both retain their12-byte header and
64-entry u16 actor binding table. Reserved fields must be zero; bits beyond the
admitted mover count are rejected. Counts<=16 retain the original block bytes.
The new reader accepts old packages; old readers safely reject these new blocks.
Source JSON and capability declarations stay unchanged. No original ROM mover
layout, renderer or network protocol changes.

Map `sky` references an opaque 640x120 indexed PNG with full 360-degree coverage,
zero scroll and zero vertical offset. Ceiling `SSA000` opens onto that panorama.
Leaving `sky` empty uses the original family's background, including its extended
upper bank in Software/Vulkan. This is the default for all custom levels, not a
Karnak-only setting. Original/GBA rendering retains its lower-bank framing.
An authored panorama keeps its own artwork and does not inherit that extension.
Default original sky colors are mapped into custom convex-map palettes when needed.
All renderers use the same sky data. A map's palette applies to its graphics;
materials, sprites, skies and texture families declare their own `editor.palette`
when different from the editor's default. Every PNG must match a declared RGB555
table exactly; compilation still checks the actual map/image palette agreement.
SLADE family resource archives now include the corresponding palette and flats.

## Admission and compatibility

Map preview v4 keeps three canonical ZIP entries and `SSAMAP04`. Scene flags at
50 are bit0 static sprites, bit1 masked portals, bit2 movers, bit3 short fences,
bit4 use switches. After textures and optional static
sprites, `SSAGAME1` carries a 4204-byte header/text block, up to 64 16-byte actor
records, and an optional 76800-byte sky. Native admission checks types, flags,
counts, strings, palette entries, coordinates inside convex sectors, actor height,
loadout bounds, ankh cardinality and complete byte consumption. No executable or
ROM addresses are accepted. At most 80 authored actors/props share the original
100-slot pool, retaining space for the player and dynamic effects/projectiles.

The exact `original-gameplay-v1` capability is required in runtime packages and
must agree with consumer content. Legacy map versions, package identities and
static campaign behavior stay unchanged. Palette changes between gameplay maps
are admitted; legacy static campaigns retain their original shared-palette rule.
Gameplay checkpoints use `SSACPS02`, still 128 bytes with CRC, storing journal
masks/order in the formerly reserved tail. Static checkpoints remain `SSACPS01`.
Original profiles and arena protocol are unchanged.

## Custom screen palette effects

Custom maps now step the same original palette-effect controller on every game
tick, including the shared damage/weapon request countdown. Hurt, UMT, special
weapon effects and automap palette transitions no longer bypass this phase.
Egypt and Rome are selected by the authored palette rather than the custom
map's placeholder original level number; every original color and timing step
remains exact. For other authored palettes, a host adapter transfers the RGB555
channel changes from each color's nearest original reference, clamped to 0..31.
It always restores the exact authored base palette and never accumulates tints.
The original controller and object/HUD palette remain unchanged. Extra draws do
not advance the effect timer; immediate automap changes retain its counter.

`ssa_custom_palette_check` compares all four effect families and automap against
the original controller, tests non-original colors and failure atomicity, and
exercises actual player damage and UMT fire in all six authored maps. Frontend
fixtures capture the effects through Software, Vulkan and indexed GBA display.
See custom-palette-validation.json. This is an engine fix; no mod archive update
or content-bound progress reset is needed.

## Evidence

`scripts/test-custom-gameplay.py` checks all six native maps, original actor damage,
discoveries, world-query item contacts, encounter delays, final ankh, loadouts,
skies, both palettes, journal carry/checkpoints, source cache, linked packages,
frontend stories/NETRICSA/direct level reveals, and rehashed malformed packages. Contact probes
isolate corpses/projectiles and position the player at pickups; transition probes
set exits explicitly. These are focused checks, not a campaign playthrough or
proof of combat balance. The user will validate the campaign manually.

The authoring suite passes 117 tests; original NETRICSA (20,944 checks) and map
view (8,084 checks) regressions also pass. Legacy static campaign/checkpoint tests
pass after the extension. Current detailed gameplay and frontend results are in
`custom-gameplay-validation.json`; presentation rejection results are in
`mod-presentation-validation.json`.

The refined example widens all XY geometry by 37.5%, adds six doors and six lifts,
and uses raised routes 128 units above the earlier layouts. Native probes exercise
standing lift travel both ways, door opening/closing and stopped audio, walking
collision versus projectile/hitscan pass-through at props, and all six final exits.
Enemy probes wait through the original damage gate; they do not clear immunity.
Prop artwork is aligned by opaque alpha coverage before indexed export.

## Dormant actors and licensed soundtrack (0.3.1)

Dormant actors now retain both contact-suppression bit0x20 and render-hide bit0x80,
with type0 preventing dispatch. Bit0x20 alone did not hide their original animation:
this exposed untargetable enemies and the final unpickable ankh before their
encounter conditions. Activation restores the original type and clears both bits,
then the original controller initializes dimensions, health and targeting. The
final ankh remains kill-gated; it becomes visible and collectible together.
Do not globally hide bit0x20: visible decorative props intentionally use it.
Focused tests cover all six maps, dormant flags, activation, actual hitscan targets,
combat damage and the final world-query pickup/campaign exit.

The six generated level loops were replaced by Visions parts I-VI, by Tomasz Kucza
(Magnesus), released at https://opengameart.org/content/retro-16-bit-music-tracks
under CC BY 4.0. Unmodified XM sources, download identity and license text live in
the example's music-source directory. The generator normalizes unused legacy
header bytes and attenuates embedded PCM by 6.02 dB before tracker mixing, promoting
8-bit samples to 16-bit first to preserve precision. Notes, timing, envelopes,
panning and loop positions are unchanged. Strict authoring/native validators stay
in place; the soundtrack does not need a bank or network at build/play time.
Credits, changes, source URL and license are also embedded in the editable .gro.

Each installed track was decoded for eight minutes (including loop return), with
no clipping. Original authored rests/tails are retained: the longest quiet span
is under nine seconds, so the offline probe uses an explicit ten-second allowance
instead of the old two-second limit for generated loops. A three-minute PCM
comparison against each unmodified source, excluding its already-clipped samples,
matches half gain within 0.04% relative RMS error. Musical taste/balance and
complete level playthroughs remain manual checks. See asterion-fixes-validation.json.


## Bounded region events (2026-10-30)

Optional gameplay.events adds up to64 one-shot records with unique id, optional
bounds [minX,minY,maxX,maxY], afterSwitches (all), afterEvents (all), anyEvents
(at least one), delayTicks (0..36000), and mover indices to unlock. Encounter or
actor afterEvent waits for that event before its existing delay/sector/kill
conditions. Bounds are inclusive XY; this is not an executable script language.
Wide maps admit16 switches; older profiles retain8. Events may combine source
switch counters and activate later region triggers. Pause freezes game ticks.

SSAEVNT1 stores a12-byte header, up to64 fixed32-byte records and64 u16 actor
bindings. Scene4 bit9 and gameplay bit6 require exactly region-events-v1 in the
native manifest. Both compilers/consumers validate graph reachability, references,
profile bounds, masks, delay and unused bindings. Native state is level-owned and
reset on entry/retry. No arena protocol or original script change. A custom map
with sky ceilings may omit its sky asset to use the original family's Advance sky.

## Bounded original boss reinforcement phases (2026-11-22)

Optional `gameplay.bossPhases: ["wave0", "wave1"]` assigns two distinct existing
`gameplay.encounters` groups to the original D7/D8 summon phases. A bound map must
contain exactly one original boss (thing15/D7 or thing14/D8), and both groups must
contain at least one map-placed non-boss enemy. Assign membership with the existing
`user_ssa_group` thing property. Pickups and bosses cannot be reinforcement members.
The existing 64-actor cap includes the boss and both groups.

The original boss controller arms the chosen group. Existing sector, kill, switch,
event, delay and 128-unit living-player clearance conditions still apply. Pending
members count as remaining reinforcements, so a blocked group keeps the boss waiting.
Members activate no earlier than the next active control phase. Groups stay one-shot:
repeated phases never recreate defeated actors or award extra rewards. Impossible
conditions remain impossible; authors must avoid circular encounter dependencies.
Boss defeat does not introduce a new exit condition. Existing exit rules apply.

The optional compiled extension is `SSABOSS1`, signaled by SSAGAME1 flags bit7
(value128), after the existing optional events block. Its 28 bytes are the 8-byte
magic, little-endian u16 one-based boss actor index, reserved u16 zero, and two
little-endian u64 actor membership masks. Each mask is nonzero, within the actor
count, disjoint from the other, and contains only non-boss enemies. The indexed
actor must be the map's only boss. Runtime phase-arm bits are not serialized.
Unbound source maps keep their old bytes and behavior; private co-op rejects their
bosses. Readers that do not understand this flag reject it. No outer package,
network, input, checkpoint or save-format change is introduced.

SLADE's Events and encounter conditions dialog has an Original boss phases tab.
Choose both group names or leave both blank. Validation runs the same compiler;
folder/GRO transactional saving, source fingerprints and stale-request rejection
remain. Private editor snapshots use `SSAEVED2`, with a fifth `boss` table of one
two-column row; `groups.txt` supplies choices. This transient snapshot is not a
published mod format. General scripting, new AI/attacks and respawning encounters
remain excluded. See [boss validation](coop-boss.md).
