# Hidden achievements and Classic boss Prion — 2026-12-26

Five hidden awards append stable saved IDs33–37, bringing the catalogue to20.
Every locked hidden row/detail uses the identical grey question-mark badge and
concealed grey text. Names, requirements, mode labels and artwork appear only on
unlock; locked hidden toasts are refused. Existing15 icons/toasts remain exact.
The revealed badges retain16x16 footprints, one-pixel frames and the eight-color
palette. A temporary grey glyph palette is restored after each synchronous draw.

The final corrected barrier location is **Temple Of Herkat Lower**, not Amon
Thule: map1, raised128-unit floor lift6/sector73. The observer requires an entry
from the front or side stairs and an exit north into74 while the barrier is still
raised. The other location is **Slave Compound**, map3: cross lip66 beside secret
switch566, then fall below the upper walkway into47. Consecutive live-player
positions are sampled at successful simulation ticks; loading, large position
jumps, walking, wrong-side entry, lowered barriers, custom maps and deathmatch
do not qualify. These checks never alter movement, scripts, gates or level data.

Boss infection is available only in the current **Classic enemies** policy, in
singleplayer and host-controlled co-op. Original and all earlier admitted balance
revisions retain immunity. A living Syrian Sphinx or Wolfiator can receive flag400
and the attached Prion effect, including while hurt; current health doubles once,
saturating at32,767. Further hits cannot stack. Existing converted targeting and
boss phase/death controllers continue; bosses retain their ordinary scheduler
rate in both SP and co-op. The new effect ends on lethal damage. Co-op validates
the new legal boss state. Successful hits increment a presentation-only counter
for the canonical shooter; the local observer reads only its own slot. The counter
is excluded from world digests and gameplay decisions.

The other events are an accepted no-target Time Strike gesture and a successful
non-XM to XM Settings commit. Held/blocked inputs, valid targets, failed audio
setting changes and simply opening a profile already set to XM do not award them.
The XM check uses an offline mixer without a device, thread or playback. No music
files, mapping, rendering or audio synchronization were changed.

Persistence stays64-byte SSACHV01/02, retaining retired bits and strict reserved
fields. New high-bit unlocks useV2; no legacy statistic implies a hidden unlock.
Atomic concurrent merges preserve hidden bits. New Classic packages use
SSACSP15/SSACOR13, explicitly binding revision11. SSACSP14/COR12 remain revision10;
older versions keep their prior semantics. Guests probe the retained revision10
identity as well as the new one. Existing lobby/command/session wire layouts are
unchanged. Revision10 shotgun tuning remains active in revisions10 and11.

## Verification

Both Release games and focused checks build. Per build:4,348 tracker assertions,
47 storage checks,3,902,593 menu checks,77,018 native menu checks,95,218 hidden-gameplay
checks and41,996 shotgun regressions pass. Hidden gameplay covers90 boss scenarios
(two bosses, Original/previous/current policies, every admitted difficulty, SP
and both co-op observers), repeated hits, health saturation, death/effect cleanup,
local credit and observer digest equality. Six real jump routes and six walking
negative routes pass, using controlled initial placement/heading with normal native
movement. Frontend checks pass124,485 with Vulkan /86,073 without Vulkan, including
actual Time Strike input, local credit, settings failure/commit and resident toasts.
The broader balance regression passes4,378,425 assertions. Main native co-op frontend
passes host/join, retained revision probes, loaded-content matching, rules, controls,
solo lobbies, retry/respawn, completion and controlled original-map exits:84 renderer,
140 resident and686 borrowed-world checks. This gate preceded the final isolated
Classic hurt-state eligibility refinement; final native boss tests cover that change.

Four Linux ASan/UBSan/leak component suites pass: tracker4,348; menus1,406,463;
Classic contact392; legacy projectile component37,132. The legacy component checkpoint
preceded the last Classic-only hurt-state refinement, covered by the final contact
suite. No full-engine sanitizer, full CTest, campaign playthrough, physical display/
input/LAN/listening or FPS claim is made.

67 shared cross-build images match exactly;15 retained toasts and30 retained detail
icons match the previous release. All five concealed detail captures are identical.
All527 protected ROM/assets/save/config inputs and2,192 earlier sealed achievement
artifacts match their baselines. Before sources and both games, failed diagnostics,
fresh authored boss fixtures, captures, tests and final binaries are preserved in
`build/hidden-achievements-2026-12-26`. `seal.py --check` is read-only.
