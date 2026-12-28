Achievement catalogue reduction (2026-12-26)

Removed12 awards, leaving16: All Kleer!, Aggressive Pacifist, all five health/armor awards, both attack-count awards and all three death/respawn awards. Definitions, icons and rules for removed entries are gone. Frontend samples no longer contain attack serials, health values or armor values, and the tracker no longer maintains shot totals, death transitions or close-call state. A living-player boolean remains solely for the existing level-completion eligibility check.

The active catalogue has16 dense menu rows while keeping its original saved IDs0,2,3,4,5,6,7,8,9,14,15,22,23,24,25,27. Never reuse retired IDs. Menu/detail/icon lookup and notification queues distinguish row numbers from saved IDs. Retired bits neither count nor display nor notify, including bits merged from an older running process. The64-byte SSACHV01 format is unchanged: legacy retired bits and dormant shot/death slots round-trip without resetting remaining progress. New observations never increment those counters. Atomic writes, concurrent delta merging, nonblocking locking and corruption preservation remain intact.

Removed names:
- All Kleer!
- Minor Setback
- Frequent Dier
- Enough Lead for Everyone
- Maximum Pleasure
- One HP and a Dream
- Aggressive Pacifist
- Health Insurance
- Walking Safe
- I Meant to Do That
- The Second Encounter
- Ready for Battle!

Remaining names:
- The First Encounter
- Large Numbers
- Mental's Guest List
- Groovy!
- Sam I Am
- Serious Company
- Who Wants Some?
- You Da Man!
- Seriously Serious
- Double the Gun, Double the Fun
- Just What I Always Wanted
- You May Be Big, But I'm Serious
- No Time for This
- Another Serious Encounter
- Participation Trophy
- Party of One

Both Release games and ten focused Windows checks pass (core, storage, menu, frontend and general menu in each build). The core suite exercises all16 unlocks, retained rules, excluded attempts, counter wrapping/saturation, frozen old-format profile bytes and retirement masks. The frontend verifies read-only worlds, local observations, inactive removed stat tracking, stale/mixed notification queues and GBA/Software/Vulkan composition without forced device readback. Linux ASan/UBSan/leak tracker and menu component checks pass.

All53 current capture triplets match across Linux/main/no-Vulkan. The16 remaining full toasts and32 opaque detail icons match the prior version exactly. Full historical detail images have a different background animation phase because fewer navigation steps are needed; the failed overly broad comparison and its diagnosis are preserved. Five-row spacing, transparent NETRICSA frames and complete right/bottom grid lines remain intact. All527 current protected inputs and1,189 prior sealed artifacts match.

Evidence, initial diagnostics, before/after sources and executables are in build/achievement-prune-2026-12-26; seal.py --check is read-only. This is focused achievement/UI/storage/render/component validation, not a full suite, campaign, physical display/input or FPS claim.
