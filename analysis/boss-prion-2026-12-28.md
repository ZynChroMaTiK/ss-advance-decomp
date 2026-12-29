# Classic boss Prion behavior ? 2026-12-28

Both bosses now use the normal infected-enemy speed and health behavior in
singleplayer and host-controlled Classic co-op. Both usual Release executables
are rebuilt and installed. Original gameplay retains boss infection immunity.

## Causes and changes

Bosses already gained twice their current health on the first accepted Prion
hit, but their controllers and animations were excluded from the second infected
update. Their controllers also never ran the normal Prion health drain. During
the summoned-enemy waiting phase they could select a nearby enemy without firing.
The HUD still used a 3,000-HP scale after infection raised full health to 6,000,
so its bar could remain full while damage was being taken.

The shared living-infected gate now covers both bosses in current Classic
revision 12, for solo and co-op controller/animation updates. Health still doubles
once (cap 32,767); existing player credit and infection provenance are retained.
Bosses use the normal period-30 drain outside hurt animation, evaluated at their
accelerated controller rate. They continue firing at the ordinary nearest-hostile
target during the summon wait. An explicit `prion_wait` marker prevents these
extra volleys from skipping the initial summon or repeatedly spawning its group.
Bosses stay anchored; this changes attack/turn/animation speed, not locomotion.

Lethal damage or drain now enters the death controller from every live phase.
Pending hurt flags are processed while turning, and the attached infection effect
ends normally. Both HUD styles use the infected 6,000-HP scale; the uninfected
3,000-HP scale remains exact. Normal-enemy Prion targeting and damage are unchanged.

## Compatibility

Revision 11 retains its previous boss infection, scheduling, and drain behavior.
SSACSP15 and SSACOR13 still bind revision 11. Current custom packages use SSACSP16;
original descriptors without rescue use SSACOR17. Rescue descriptors 14/15/16
retain their existing embedded revision field and encode 12 for current launches.
New Classic co-op sessions require updated peers; guest catalogue probes retain
all older policies. `prion_wait` is included only in revision-12 canonical digests
and is checked before co-op traversal. Command/lobby wire layouts, save/settings
formats, 60 Hz simulation, static App, renderers, assets and audio are unchanged.

## Verification

Each Windows build passes 28,829 new assertions: both bosses, all six Classic
difficulties, solo and both co-op observers. Real player-fired Prion infects the
boss; its real projectiles damage an enemy in all 36 cases. Tests cover doubled
controller/animation updates, health drain, 18 direct-damage deaths, 18 drain
deaths, all six live phases, effect cleanup, observer digests, invalid state
rejection, and old/current package round trips. The same bounded native test
passes Linux ASan/UBSan with leak detection (28,829 assertions).

Each build also passes the expanded hidden-gameplay suite (167,039 checks), normal
Prion targeting (8,951), original boss composition (97,763), Classic HUD (394,370),
and enemy balance (4,378,425). Main-build ordinary co-op Prion tests pass 44
observer/map cases and 31,680 solo-comparison steps. Both broad co-op frontend
suites pass, including catalogue compatibility, hosting/joining, host rules,
renderers, retry/respawn, transitions, and checked original-campaign exits.
All 58 shared HUD captures match between builds. All 11 recorded protected inputs,
including the eight root profile/save files and ROM, remain unchanged.

Evidence, before/after sources and binaries, initial failures and final logs are
in `build/boss-prion-2026-12-28`. The first controller iteration, fixture repairs,
rejected historical Prion package and sanitizer dependency setup failures are
retained rather than overwritten. See the validation JSON for exact commands.
The final Prion test checks damage to a naturally displaced enemy; boss deaths
are separately verified. Test placement/chase speed is controlled and player god
mode protects the fixture; no manual campaign, physical input/display, real LAN,
listening, full-engine sanitizer coverage or measured-FPS claim is made.
