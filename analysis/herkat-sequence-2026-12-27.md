# Herkat Lower: ordered side-step skip

The requested method is valid. Read-only inspection of the ROM-derived geometry
shows courtyard8 at floor0 bordering side steps69/70 at floor64, which border
the switch-side area74 at floor0. The middle barrier73 is at floor128, but is not
needed for the skip. Native movement diagnostics on both sides reproduce
8 -> 69/70 -> 74 while the barrier stays raised, with no sample in73. Walking
cannot climb the initial64-unit rise. Reverse jumps74 -> 69/70 -> 8 also work,
so the first-visit latch is necessary to prevent a return trip from qualifying.

The achievement now follows the requested sequence:

1. Observing courtyard8 arms the approach.
2. Entering69 or70 records the side-step stage. The same local structure's
   interior71/72 and central73 are permitted transit, but73 is never required.
3. The first entry into74 awards only after the ordered sequence, while the
   barrier remains raised and the existing continuity/eligibility checks pass.
4. Any first arrival in74 ends detection for that level attempt, including normal
   arrivals without the skip. Returning to8 cannot rearm it. A new level attempt
   clears the latch through the existing tracker reset; co-op respawn does not.

Returning to8 before ever reaching74 starts the approach again and requires a
fresh side-step entry. Leaving the local structure, death, invalid samples or a
discontinuity cancels the partial route. A discontinuous arrival in74 still
closes the attempt. There is no unnecessary128-height or sector73 condition.

`SsaAchievementTracker.barrier_seen` is transient local observer state, outside
saved achievement data, gameplay state and network messages. Production changes
are limited to `src/achievements.c` and `include/ssa/achievements.h`. Slave Compound,
other awards, rendering, simulation, audio and maps are unchanged. This supersedes
the narrower central-barrier/edge fix, whose evidence remains historical.

Both Release games build. Each build passes9,978 tracker assertions and105,877
hidden-gameplay assertions, including42 movement cases across solo and both co-op
observers, plus the existing90 boss cases. Native movement verifies both forward
side skips, both reverse-and-return trips, side starts lacking a courtyard visit,
walking negatives and the unchanged Slave Compound jump. Unit cases also cover
normal-route detours, lowered barriers, dropped samples, invalid positions,
custom/DM exclusion, optional central-block traversal, first-visit blocking and
new-attempt reset. The new forward-route regression fails the saved previous
implementation and passes under Linux ASan/UBSan with leak detection.

Evidence is in `build/herkat-sequence-review-2026-12-27`, including the eight-route
pre-change geometry diagnostic, before sources/binaries and final validation.
This is controlled native movement, not a physical-input or full-campaign claim.
