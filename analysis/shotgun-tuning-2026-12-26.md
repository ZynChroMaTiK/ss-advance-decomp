# Classic shotgun knockback tuning — 2026-12-26

The shared scoped hitscan path now applies one-third of the former shotgun force and caps small-body scaling at the 32-radius / 120-height reference. A 40-damage Original hit adds at most 8 units/tick, down from 24; all 14 Enhanced pellets (70 damage) add at most 14, down from 42. Heavier eligible bodies still receive proportionally less force. Difficulty and overkill retain the same impulse policy.

Enemies with collision radius greater than 50 receive no shotgun impulse. Stock Werebull, Bladder Beast, Reptiloid and Gunrilla are excluded; bosses retain their existing exemption. Kamikaze, Methug Soldier/Commander, Cyclops, Arachnoid and Hermit Crabuloid remain eligible. The threshold uses gameplay dimensions, unaffected by cosmetic sprite replacements. Existing momentum from other sources is preserved.

Both weapon modes use this path in singleplayer and co-op. Damage, cadence, horizontal-only motion, wall handling, pain immunity and lethal corpse motion remain unchanged. Dying kamikazes retain their stationary explosion animation. Players, arenas and other weapons remain exempt. All ten archived explosion profiles and the strengthened werebull reference kick match exactly.

Revision 10 is bound by SSACSP14 / SSACOR12. SSACSP13 / SSACOR11 retain revision 9, including stationary dying kamikazes and its original shotgun force. Older policies remain available, with explicit guest-catalog candidates. No entity/save/command layout changed. New-policy co-op sessions require updated peers.

Both Release games rebuild. Each build passes 40,980 shotgun, 16,259 werebull, 46,996 kamikaze-chain, 12,354 blast and 4,378,425 enemy-balance checks. Corpse checks pass 10,086 main / 10,079 no-Vulkan assertions. The native co-op frontend passes, including the new/old catalog revision identities. Four fresh Linux ASan/UBSan/leak component suites pass. Stock-size, exact threshold, live/lethal, pre-existing momentum, six-difficulty and Original/Enhanced checks are included. The detailed JSON records protected-input and historical-archive preservation.

The initial locked-executable link and the stale rejection-fixture diagnostic remain archived. That fixture now assigns the complete old two-digit descriptor version instead of only its last digit; rejection assertions remain intact. Fresh Linux compilation also encountered an existing partial-initializer warning in runtime_mod.c. The isolated build retains it as a warning with -Wno-error=missing-field-initializers; production source and sanitizer checks are unchanged. Initial/final build logs are retained.

Evidence is in build/shotgun-tuning-2026-12-26. seal.py --check verifies it without rewriting. The regenerable sanitizer build directory is excluded from the seal; its checked executables, flags, cache and logs are included. No rendering/FPS, physical display/LAN/listening, full-engine sanitizer or complete campaign acceptance claim.
