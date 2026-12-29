# Slow boss Prion drain ? 2026-12-29

Current Classic bosses lose one HP per five active seconds under Prion, about
20 times slower than the prior rate. The initial drain also waits the full interval.
Normal enemies keep their period-30 drain. Both usual Windows Release games are
rebuilt and installed.

The shared policy helper selects period/countdown 599 for infected D7/D8 bosses
in revision 13. The existing drain decrements below zero; with two controller
updates per 60-Hz simulation tick, that means 600 steps / 120 steps per second.
Boss hurt animation still suspends drain; native pause suspends simulation.
Co-op validates the exact revision/type period and rejects an excessive countdown.
Doubled health, fast AI/animation, enemy attacks, lethal damage, infection effect,
corpse handling and the corrected HUD scale are unchanged.

Revision 12 keeps its period-30 boss drain and active AI; revision 11 keeps its
older infection behavior. Current custom descriptors use SSACSP17; non-rescue
original descriptors use SSACOR18. SSACSP16/SSACOR17 still mean revision 12.
Existing rescue descriptors retain their embedded revision byte, with 13 for
current launches. Catalogue probes retain all older policies. Updated peers are
needed for the new Classic policy; no command, save, settings or wire layout changes.

Each build passes 31,536 boss Prion assertions, including both bosses, all six
Classic difficulties, solo and both co-op observers. Added timing checks verify
no early drain, one HP after 300 active frames, another after the next 300, and
native pause stability. Existing 36 damage cases and 18 drain/18 direct-damage
boss deaths pass. The expanded hidden suite passes 224,531 assertions, including
162 old/current boss scenarios. Normal Prion targeting passes 8,951 checks;
enemy balance passes 4,378,425. Both co-op frontend suites pass catalogue/host/guest,
renderer, lifecycle and progression checks. Main-build normal co-op Prion passes
44 observer/map cases and 31,680 singleplayer comparison steps. The new boss test
also passes Linux ASan/UBSan with leak detection (31,536 assertions).

All 11 protected files, including the eight root save/profile files and ROM, match
before the work. Previous reports and evidence remain unchanged. Before/after
sources, executables, commands and logs are retained in the dated build directory.
No manual campaign, physical input/display, real LAN, full-engine sanitizer or
new FPS claim is made. The no-Vulkan tests were executed directly.
