# Host co-op difficulty — 2026-12-25

Host co-op > Settings now offers the original three difficulty labels: Tourist,
Bring It On! and Serious!!!. Bring It On! (internal Normal, value1) remains the
default. Left/right, confirm and mouse clicks cycle the choice. Deathmatch's
settings are unchanged. The matched lobby displays the chosen difficulty beside
the starting map. Captures show the new row using the existing fonts and columns.

The host seals difficulty into the campaign descriptor. Guests match the host's
choice independently of their local singleplayer or previous co-op setting.
SSACSP04 packs start map in bits0..15, rules in16..23 and difficulty in24..31.
SSACOR02 packs rules in0..15 and difficulty in16..31. Both accept difficulty0..2
and reject unsupported bits/versions. Existing SSACSP01/02/03 and SSACOR01 inputs
retain implicit Normal and their existing launch behavior. Legacy launch, rule
and roster APIs preserve explicit difficulty when present. Identity calculations
retain their existing algorithms/domains; lobby and command wire layouts do not
change. New frontend co-op sessions require updated peers.

Entry construction applies difficulty to the existing gameplay damage rules.
Original ROM maps also choose the same difficulty-specific starting inventory as
singleplayer on later maps; level0 keeps its original New Game inventory. Custom
campaigns retain authored loadouts. Retries, roster reductions, respawns and map
transitions preserve the choice. Session validation rejects a live world with a
different difficulty. Existing co-op lifecycle and local audio ownership remain.

Validation:

- Main and fresh no-Vulkan Release games/checkers build successfully. The first
  link was blocked by the running game; after the user closed it, linking passed.
  The initial diagnostic is retained in `build-main-01.log`.
- The first host-rule runner mistakenly supplied the lifecycle fixture, which
  lacks the second-Colt pickup required by that suite. It passed all16 policies
  before failing the pickup-presence assertion. `validate-resume.py` uses the
  established host-menu weapon fixture; both final35113-check runs pass without
  game/test-assertion changes. The failed log and original runner are retained.
- The dedicated difficulty suite passes2407 checks in each native build and on
  Linux under ASan/UBSan/leak checking. It covers descriptor round trips,
  distinct choices, legacy behavior, malformed fields, subset/map/rule retention,
  combat damage, checked retry/advance/respawn and peer agreement. All12 original
  levels, all3 difficulties and both observers match singleplayer inventories.
- Native menu tests cover default selection, cycling, pointer activation,
  guest restrictions and unchanged deathmatch settings. Linux sanitizer menu
  tests also pass. Existing host-rule and loaded-catalog checks pass in both builds.
- Both full co-op frontend runs pass host/guest adoption, smaller-roster sealing,
  countdown/control/pause/rendering checks, solo flows and19 controlled original
  script exits across the3 difficulties. Loaded Karnak adopts Serious!!! from
  a host with capacity4 while a guest starts on Tourist; the sealed two-player
  session agrees. Disabled-content rejection remains intact.
- Both deathmatch frontends retain their existing synchronized gameplay and local
  audio checks. Vulkan validation and synchronization validation report no errors.

The JSON report records commands, outcomes, hashes and exact preservation counts.
All8631 prior historical files and523 protected inputs match the initial baseline.
`scores.dat` changed at23:18:49 UTC, before the successful rebuild began at23:20:11
and the first test at23:21:09, while the previous game was open/being closed. The
exact writer is not independently attributed. The score file is retained, with
before/current hashes, timestamps and an untouched copy in `retained/`. The first
preservation failure is archived; `preservation-final.json` records this explicit
pre-test exception. No score/preferences are restored or discarded.
Evidence, before files, captures and diagnostics live in
`build/coop-difficulty-2026-12-25`. `seal.py --check` verifies without rewriting.
The intermediate frontend run predates the added loaded-campaign difficulty
assertions; final runs include them. Old reports and sealed evidence remain intact.

These are controlled native/loopback tests, including explicit hazard and original
script-exit injection. They do not establish physical display/input/LAN/listening,
input-only campaign completion, full-engine sanitizer or full-CTest acceptance,
or a new performance claim. All renderer implementations,60Hz simulation,
projectile repairs, static App, local audio, ROM/mods/saves remain intact.
