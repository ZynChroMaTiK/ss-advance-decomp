# Alternate enemy balance and Extras layout — 2026-12-25

Options > Extras > Enemy balance now offers Original (default) and Alternate.
Host Co-op > Settings adds Alternate enemies. The host controls co-op gameplay;
guests adopt the admitted setting even when their local Extras preference differs.
Deathmatch ignores the campaign option.

Original mode preserves existing simulation behavior. The alternate mode uses
authored enemy health at every difficulty instead of the original outgoing-damage
difficulty multipliers. Its initial tuning is:

| Relative to authored values | Tourist | Bring It On! | Serious!!! |
| --- | ---: | ---: | ---: |
| Enemy damage to players | 50% | 75% | 125% |
| Horizontal movement speed | 85% | 100% | 115% |
| Ranged attack intervals / live boss animation periods | 125% | 100% | 80% |
| Tommy Gun / Minigun damage received by bosses | 75% | 50% | 40% |

Integer damage/period scaling rounds upward, retaining nonzero small values.
Damage uses wide intermediates and saturates on overflow. The two boss types
retain every shot, summon phase, group release and death event. Death and pain
animations keep their original timing. Automatic-weapon armor is applied per hit,
without a new shared invulnerability window. Normal-difficulty controlled shots
reduced Tommy damage from882 to462 and Minigun damage from1176 to588 over the same
42 shots against either boss, with unchanged ammunition use. Colts and shotguns
retain their normal-difficulty damage. Other weapon cadence, projectiles and fuses
are unchanged. Player armor, god mode, self/friendly/environmental player damage
and the fixed60Hz clock retain their existing policies. Movement scaling does not
replace pathfinding, turning or vertical physics; contact timing can vary with routes.

The shared damage, enemy-controller and weapon runtime handles solo and co-op.
Bosses are recognized independently of the original ten-type hit-statistics lookup.
Co-op projectile damage retains the stored shooter type after a shooter slot is
retired/reused. View-only settings never mutate the host's balance policy. Session
validation rejects policy mismatches; enabled-mode digests include the policy.
Disabled-mode digest ordering remains unchanged.

Settings v25 keeps the16-byte format and adds byte11 bit6. Older versions default
to Original and still reject previously reserved bits. Campaign rule16 is separate
from the unchanged deathmatch rule mask. SSACSP05 and SSACOR03 encode it with the
existing rules/difficulty/map layout; old descriptor meanings and rejection remain.
Rule/map/roster APIs retain the policy. Enabled sessions need updated peers.
Guest content matching now probes all32 campaign rule sets at three difficulties,
without reloading maps per candidate. Lobby and command wire layouts are unchanged.

Extras order: Enemy balance, Enhanced weapons, Vertical aim, Jump, Third-person;
then one blank row; then HUD, Automap, In-game NETRICSA, Weapon bobbing, Keep corpses.
Rows remain8 pixels high. The gap is not selectable/clickable; keyboard navigation
skips it. Existing translations, values and logical field IDs remain independent
of display order. Localized pointer/keyboard tests and actual Windows HUD selection
were updated to the new coordinates; final captures are in the evidence directory.

Validation: main/all and fresh no-Vulkan builds;45 final CTests; both co-op and
deathmatch frontend variants; both Windows settings/HUD and localized menu checks;
both115560-check balance suites and2407-check original difficulty suites. Linux
ASan/UBSan/leak component checks exercise the same balance, difficulty, settings
and menu fixtures. Balance cases include real weapon traces with controlled boss
bodies, full controlled phase/death sequences for both bosses at all difficulties,
two canonical observers, retries/respawns/advances, and120 simulation ticks per
original level at all three difficulties. These are functional/determinism checks,
not a full input-only campaign playthrough or subjective balancing acceptance.
No physical display/input/LAN/listening, new FPS or full-engine sanitizer claim.

Preserve all evidence under build/enemy-balance-2026-12-25, including failed tests,
the initial missing boss-source handling, incomplete new test fixtures, the failed
guest match and its executable, and pre-reorder sources/executable/captures. The
first guest-match failure occurred after the rules-on capture: the old candidate
catalog enumerated only16 rule sets. Assertions/deadlines were retained when fixed.
The initial Linux build rejected an omitted initializer for the new movement field.
Its default zero is now explicit in the co-op frame; Windows behavior is unchanged.
Both builds, balance suites and CTest were rerun after that portability fix. Earlier
successful frontend binaries are retained under before-explicit-zero.
ROM/mods/soundfont/saves and prior archived reports remain untouched; exact hashes,
commands, outputs and preservation counts are recorded in the validation JSON.
