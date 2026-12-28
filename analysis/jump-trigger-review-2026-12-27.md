# Hidden jump locations and Herkat edge fix

The user reported that Herkat Lower did not unlock and requested both jump
locations on maps. Two overview/close-up diagrams are generated from the existing
ROM-derived map atlas, without changing geometry or using a generated illustration:

- `build/jump-trigger-review-2026-12-27/herkat-lower-trigger.png` (also SVG)
- `build/jump-trigger-review-2026-12-27/slave-compound-trigger.png` (also SVG)

Herkat Lower uses the raised block in the first large courtyard: sector73,
X[-192,192], Y[448,704], height128. Enter from courtyard8 or side steps69/70
while jumping, then cross the Y448 edge into sector74 toward the button at
(0,-32). The barrier must remain raised. The normal tested jump uses the side
steps; the direct low-ground frontal attempt in the diagnostic did not reach
the top.

Slave Compound uses the raised lip beside the secret health switch at
(2432,-736). Cross from the upper walkway49 over lip66 (Y[-640,-512], height480),
across the outer strip of49, then into lower sector47 past Y-320. Unlock waits
until feet fall below the walkway height416. The exact tested route is X1024.
The button itself is not the trigger. Its health pickup is elsewhere on the map.

## Reproduced defect and repair

Using normal native movement from controlled starting positions, the previous
code unlocked the Herkat jump from either side and after waiting on the top.
However, after reaching the top, moving eight units left to X-192 assigned the
player to stair69 while their body still overlapped the block. The observer
cleared its armed state; continuing along that edge into74 produced no unlock.
This is a reproduced plausible cause, not confirmation of the user's exact route.

Only `src/achievements.c` changes production behavior. Keep an already armed
crossing through69/70 while feet remain at least128 high. Landing on the lower
stairs, returning to courtyard8, discontinuities, lowered barriers and ordinary
routes remain excluded. Actual entry over73 is still required. The Slave Compound
trigger, IDs, saves, gameplay, renderers, audio and network formats are unchanged.

## Validation

Both Release executables rebuilt successfully. Each build passes4,660 achievement
tracker checks and99,239 hidden-gameplay checks. Native movement coverage expands
from12 to36 cases: both side approaches, both edge-skimming routes, a lower-side
detour and Slave Compound, including walking negatives, in solo and both co-op
observer slots. Existing90 boss-infection scenarios per build also pass.

The new tracker regression fails the saved before source at the expected edge
assertion. The corrected source passes the same4,660 checks under Linux
ASan/UBSan with leak detection. The prior hidden-achievement evidence seal verifies
all955 files unchanged. No full campaign, full CTest/full-engine sanitizer,
physical display/input/LAN/listening or renderer performance claim is made.

Before source/tests/games and route diagnostics, new tests/logs and the diagram
generator are retained in `build/jump-trigger-review-2026-12-27`. Only the local
plotting dependencies are installed beneath that new evidence directory.
