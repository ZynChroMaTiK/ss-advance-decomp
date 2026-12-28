# Classic kamikaze chains - 2026-12-26

Classic revision 5 makes nearby kamikazes reliably detonate one another on all six difficulties, in singleplayer and host-controlled co-op. Original Advance and older admitted co-op revisions retain their behavior.

## Comparison and cause

The previous Advance path gives a kamikaze 30 health and a 30-damage blast whose damage falls immediately with squared distance. Most neighboring kamikazes therefore survive one explosion. The hurt-state flag can also suppress subsequent overlapping hits.

Croteam's [Headman.es](https://github.com/Croteam-official/Serious-Engine/blob/master/Sources/EntitiesMP/Headman.es) starts the kamikaze at 19.5 health and emits 30 damage with a 2.75-metre hotspot and 8-metre falloff radius. Its same-class exclusions do not exclude kamikazes, and its explosion is guarded against repeated detonation. [Entity.cpp](https://github.com/Croteam-official/Serious-Engine/blob/master/Sources/Engine/Entities/Entity.cpp) keeps full damage inside the hotspot, falls linearly outside it, measures to collision-sphere surfaces, and tests brush visibility from three body points. Local source references are archived; upstream was checked because the local checkout includes unrelated changes.

## Implementation

- Newly activated Classic kamikazes have 20 integer health, the nearest representation of SE1's 19.5. Their crosshair health maximum is also 20. Hurt/dead actors are never reinitialized by this adjustment.
- Their explosions retain 30 base damage, with full damage through 176 world units from the target's collision surface and linear falloff to zero at 512 units. This uses the existing 64-unit/metre adaptation. Existing Classic damage multipliers, including Tourist, remain in force.
- A vertical capsule approximates SE1's collision spheres. Wall-only rays to three capsule heights respect live portal floors/ceilings and closed walls; another actor does not shield a neighbor. This is an Advance adaptation, not an exact floating-point model-collision port.
- A living kamikaze may receive overlapping kamikaze explosion hits despite its hurt flag. The dead/pending-death guard remains, so kills and detonations are counted once. Other damage sources and player hurt immunity keep their existing gates.
- The shared combat path validates and gathers targets before applying damage. Ordinary controllers propagate deaths on the fixed 60 Hz update; there is no recursive explosion traversal or entity-pool mutation during the damage pass.
- Existing size-scaled horizontal knockback, lethal corpse momentum, wall collision, decay and respawn clearing remain. No vertical impulse is added.

## Compatibility

New Classic custom and base-campaign descriptors use SSACSP09 and SSACOR07 for revision 5. SSACSP08/SSACOR06 retain revision 4's former kamikaze rules and sized blast motion. All earlier versions retain their meanings. Guest catalogue matching recognizes the older revision as well as the new one, with distinct content identities. Existing blast fields remain in canonical digests for revisions 3 through 5. Entity, saved preference, transport and command layouts are unchanged. New physics requires updated co-op peers.

## Validation

The focused fixture starts four actual kamikaze controllers, kills one through the normal combat API, and observes all four detonate. It covers Tourist, Easy, Normal, Hard, Serious and Mental, forward/reversed actor order, singleplayer, both co-op observers and both friendly-fire settings. Peer digests agree. The old revision is tested as a control; outside Tourist it does not chain at this spacing. Additional cases check full/falloff damage boundaries, overlapping nonlethal hits, once-only kill counts, walls, partial portal visibility, vertical range and crosshair health.

Final build, blast regression, balance/corpse/frontend and Linux ASan/UBSan/leak results are recorded in the accompanying validation JSON. Sources, before/after executables, fixtures, references and logs are archived under build/classic-kamikaze-chain-2026-12-26. The preceding blast-size archive is verified unchanged. No renderer, audio, art, installed asset or save change is made. These checks do not claim physical display/LAN/listening, FPS improvements, whole-campaign acceptance or full-engine sanitizer coverage.

Final results: main and no-Vulkan Release builds each pass 11,239 chain and 5,897 blast checks. Main balance passes 4,378,353 checks, corpse regression passes 10,086, and the complete co-op frontend passes. Linux ASan/UBSan/leak runs pass the same chain, blast and balance suites. The no-Vulkan broader balance/corpse/frontend executables were rebuilt; those broader fixtures were run on the main build.
