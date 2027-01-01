# Classic Hermit Crabuloid rocket reactions

Player rocket splash could leave a burrowed Hermit Crabuloid idle after
damage. The active controller handled the hit flag, but the underground
states never consumed it. The original failure reproduced with a wall hit
at tick 187 in the two-player melee test room, at both 0 and 35 HP.

Classic revision 15 starts a forced exposure period only when a player
rocket explosion actually reduces a live crab's health. A lethal hit takes
the ordinary death path on the next enemy update, before contact or hiding.
Survivors interrupt burrowing or idle hiding and surface even outside normal
proximity range. Further hits during emergence can kill the crab without
restarting the animation. A survivor gets 120 active movement ticks above
ground before the usual distance check can send it back into hiding.
The existing per-actor timer is available between spawning and death because
this species has no ranged cooldown. The death routine replaces it with the
usual corpse lifetime.

New Classic co-op sessions require updated peers. Custom sessions use
SSACSP19 and original campaign sessions use SSACOR20. Rescue sessions keep
their packed revision field. SSACSP18 and SSACOR19 keep revision 14. The
original gameplay option and older simulation rules retain their behavior.

Both Release builds passed 13,614 assertions each in ssa_classic_crab_check
using orig/SSA.gba and the melee-2-6.zip fixture from scripts/test-coop-melee.py.
Tests include a real weapon shot, both co-op observers, kill attribution,
trigger release, emergence, reburrowing, repeated splash, corpse removal,
unowned rockets, cannon blasts and prior behavior. Evidence including the
before failures, generated fixtures and builds is in build/classic-crab-2027-01-01.
