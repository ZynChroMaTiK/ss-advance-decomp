# Co-op original Prion

Entry17 remains partial; 17/18 retained roadmap features are delivered.
Private traversal now executes all ten original weapons. Weapon7 uses its native
69 projectile and conversion/E2 attachment for the already admitted CD, CE, D0
and D5 enemies. Other original controllers are still rejected. No new weapon,
enemy AI, attack, authored effect, command, package, wire or save format is added.

## Native conversion policy

An enabled agreed fire command with current/requested/newly selected weapon7
latches private `coop_prion_controls` and the existing projectile phase for the
attempt. Pause and rejected batches do not latch; disabled fire is discarded.
Admission checks the native policies and canonical entity/player bindings before
the first intent as well as subsequent updates. Old readiness helpers retain
their narrower masks; stored Prion fire needs the admitted Prion policy.

The native PC nearest-hostile selector is shared between the original dispatcher
and private co-op through `enemy_hostile_internal.h`, without changing its rules.
It uses living canonical health, body-center 3D distance at1/256-unit precision,
active-pool order for ties, and original navigation reset/target timing. Enabling
Prion changes the prior co-op XY/lowest-player-slot targeting to this native
policy for the rest of the attempt, including before the first conversion lands.
Single-player comparisons start with enabled Prion intent at tick0 so both worlds
use the same policy from their first enemy phase.

Converted enemies are not assigned to a player faction. They may target living
players or other original enemies; unconverted enemies can select converted ones.
Existing native melee protections, contact victim selection, Prion speed policy,
double controller/animation updates, health drain, pain, death and group release
remain. Enemy attacks have their original uncredited campaign rewards, independent
of the player-versus-player Friendly fire setting. Ordinary self-damage and the
existing Friendly fire policy for player weapons are unchanged.

Original projectile69 keeps player owner/source and weapon metadata0. Collision
with an eligible unconverted enemy sets flag0x400, period30 and the native health
boost capped at32767. Repeat conversion neither boosts again nor adds an overlay.
Player/wall contacts terminate without conversion or damage. E2 retains zero
owner/weapon and an owned converted actor attachment. It follows that actor and
releases when the native hidden/death state requires it, before actor retirement.
Admission permits both initial animation5b period5 and its native terminal
period255/done254 state; it rejects foreign, retired or unsupported attachments.
Cannon contact also admits native69 projectile health as it already did65/67.

The original mutable pool scheduler handles projectile creation/removal and
swap-last ordering. Full-pool Prion firing spends no ammo and leaves no buffered
shot. If a real projectile reaches an enemy while no E2 slot fits, conversion and
health boost still apply; the visual allocation is optional, as in native play.
Sounds and particle presentation remain quiet at this private boundary. Unexpected
native failure poisons the entry; partial ticks are not retried automatically.

Explicit session retry clears conversion, effects and private policy/attack flags
and restores the accepted entry. Its two cancellation checkpoints preserve the
old fatal world, including live conversion and attachment state. The existing
session generation/tick and progression guards remain.

## Validation

Build `ssa_coop_prion_check` and run `python scripts/test-coop-prion.py`.
The dedicated gate checks44 observer/map cases,31680 independent full single-player
scheduler steps,176 shots,88 conversions and308 pause/preflight guards. It compares
inventory, native weapon and actor animation, body movement, health/drain,
conversion flags, source identity and reward counters. Profiles cover2/4/16
players, BSP/convex/wide maps and Original/Software/Vulkan rendering.

Additional cases cover44 actual teammate collisions with both Friendly fire
settings;3 repeated-conversion/health-saturation cases;3 converted melee cases;
3 native death/overlay cleanups;3 live-conversion fatal retries and6 cancellations;
3 full-pool/failed-overlay allocations; 3 simultaneous-team firing cases; and3 actual cannon/Prion projectile contacts.
The capacity fixture parks genuine rockets, uses native release, and checks that
released space does not replay an empty-pool click. Simultaneous players use
clear radial sight lines and produce only one conversion/overlay per victim.

These are controlled comparisons, not uninterrupted playthroughs. Baselines reset
actor positions to authored points in both worlds. Separate melee cases place
actors at contact; direct original player damage initiates the cleanup checks.
Retry fixtures use a separate private void-floor hazard. Capacity fixtures use
god mode and authored health30000; conversion itself supplies the32767 cap.
No new damage, spawn-clearance or targeting rule is introduced for a fixture.

The validation report binds the original native Prion targeting (8843 checks),
special weapon (32410 checks) and all four arena regressions. All44 Windows
targets built. Strict GCC syntax and component ASan/UBSan gates passed:
combat26435, pickup10015, enemy-control202356, weapon164997 and projectile37132
assertions. Prior co-op/editor/audio/arena/browser/multiplayer regressions and
evidence audits passed;55 backend files still match both distributions. The existing full native-game sanitizer portability limitation is
unchanged; component sanitizers are not a full-game sanitizer claim.

Remaining work includes the other original enemy controllers, individual player
lifecycle, remaining audio/device integration, network admission and launch.
All33 excluded features, Asterion, installed packs, ROM and saves are preserved.
