# Host-owned co-op lobby — 2026-12-23

The Windows multiplayer menu now opens **Deathmatch / Co-op** after **Host**.
Deathmatch retains its arena settings and countdown. Co-op has Campaign,
Friendly fire, UDP port and Create lobby. The compiled campaign determines
the required roster size and map list; these are not guest-selectable rules.

Guests use the common **Join** page. It detects the host's session type on the
entered UDP port. A co-op guest receives the host's campaign identity, title,
team size and Friendly fire setting, plus an automatically assigned free slot.
Host is slot 0. Guests have no mode, Friendly fire or slot controls in the lobby.
They may locate a matching local campaign ZIP when their cached selection does
not match. Wrong or cancelled selections retain the previous package. No ROM,
campaign or other asset bytes are transferred.

Only the host can start, after every authored slot is occupied and every guest
has matched the campaign. A full co-op lobby does not start automatically.
Departures before Start free the slot and disable Start until a replacement is
ready. Cancel and post-session return lead to Multiplayer. A stale invalid address on
the Join page cannot prevent creating a host. Connected lobbies
can wait while people choose files; the initial configuration timeout and the
existing transport disconnect timeouts still apply. A window timer services
the reliable lobby during the native modal file picker.

## Implementation and boundaries

`coop_lobby.c` uses a new compatibility domain, `0x53434c01`, over the existing
ordered reliable UDP transport. Host configuration (`C`), guest profile/content
readiness (`P`), host roster (`L`) and host launch (`G`) have bounded canonical
encodings. Invalid guest data disconnects that guest without publishing their
settings or invalidating the other waiting players. A guest cannot send a valid
host Start or change host configuration. Names and colors are lobby profiles.

The lobby retains the original socket, peer identities, acknowledgements and
pending reliable messages when the checked owner adopts it. The host queues
each launch marker before that peer's checked descriptor. Guests stop consuming
lobby messages immediately at launch. The existing checked admission then
compares the actual campaign, ROM, roster and Friendly fire descriptors before
any simulation input. The adopted stream retains the lobby peer-to-slot mapping
and rejects a new slot claim during admission. There is no second port, socket rebinding gap or
unreliable final launch packet.

The old direct admission and checked-open APIs retain their wire domains and
message formats. The new lobby requires matching new clients. Common Join
probes the existing arena protocol and new co-op lobby independently, then
closes the unused attempt. The acceptance relay now tracks those probes by
domain; it still drops and duplicates the same five packet classes.

Ten existing production files changed, and three lobby source/header files were
added. No rendering algorithm, gameplay tick, weapon cadence, muzzle, cannon
fuse, audio cleanup ownership, ROM, installed pack, save, palette or exclusion
changed. `App` remains in static storage. Individual R respawn with inventory,
self-damage, Friendly fire, and unanimous retry/advance/completion decisions
retain their previous behavior. Original/GBA, Software and Vulkan remain
available, including the build with `SSA_VULKAN=OFF`.

## Reproduction

Build main Release, the isolated `tests/coop_acceptance` project, and a fresh
Vulkan-disabled project with the game, `ssa_coop_frontend_check`,
`ssa_menu_presentation_win32_check` and `ssa_screen_effects_win32_check` targets.
The main build also includes `ssa_coop_lobby_check`, the multiplayer menu,
arena selector and Windows multiplayer tests. Run the 37 focused CTests. Run
CTest and the verifier sequentially: both exercise the legacy deathmatch
fixture, which binds the same fixed test port.

Run `scripts/verify-coop-lobby.py --evidence-dir <fresh-directory> --native
build/native-windows/Release`. Its other defaults point at the dated isolated
acceptance/no-Vulkan builds and copies of the sealed December 22 audit fixtures.
It checks source and executable hashes across the run and does not update old
prerequisite reports. The Linux component commands and logs are retained under
`build/coop-lobby-2026-12-23`.

## Evidence

The final gate passes 37 focused CTests and six separate-process campaign
teams: 44 Windows peers, 2/4/16 players, both Friendly fire settings, 3,182 ticks
per team, and unchanged completion/combat assertions. Each Friendly fire-on
team loses and duplicates a hello, acknowledgement, command, checksum and vote.
Guest options remain read-only; native input covers the mode selector, bad and
cancelled files, port validation, a stale invalid Join address while hosting,
explicit host Start, leave/rejoin, respawn, veto, retry, advance and completion.

Strict Linux GCC ASan/UBSan/leak checks pass 319,133 lobby assertions, 334 legacy
admission cases, 559 relay cases and the 64-team checked-transport suite. The
slot-binding regression fails with its guard deliberately removed and passes
with the production guard. Original/Software frontend checks also pass with
Vulkan compiled out. Existing menu presentation checks pass 1,136/700 checks;
pause checks pass 1,366/908; exact fade matrices pass 32,114,160/15,116,985 checks
with/without Vulkan. No new rendering performance measurement is claimed.

The accepted raw report is
`build/coop-lobby-2026-12-23/final-checks-04/validation.json`, copied unchanged to
`analysis/coop-lobby-validation.json`. Supplemental CTest/sanitizer checks and
source preservation are hashed in the dated `supplemental-validation.json` and
`preservation-final.json`. The inventory confirms 1,712 previously sealed files
are unchanged, including 779 historical analysis files; the prior main game
executable is saved byte-for-byte. The declared production edits are excluded
from that unchanged-file claim.

Final acceptance is recorded separately in
`analysis/coop-lobby-validation.json`. Hidden Windows tests substitute the file
picker and drive native keyboard/window messages. The small frontend lifecycle
fixture uses controlled state; the six separate-process campaign teams do not
edit live gameplay. Vulkan presentation checks enable synchronization
validation. These are not physical LAN, monitor, manual picker, listening,
full-engine sanitizer or new frame-rate claims.

The initial executable-link failure (the game was running), stale fixture
rejection, strict-compiler diagnostics and verification-runner format rejection
remain in the dated directory. A development six-team run completed all routes
but failed its source-stability guard after the unconfigured-peer timeout was
tightened. A later verification was interrupted to add the stale-Join-address
host regression; another was interrupted to enforce inherited slot bindings.
A concurrent CTest/verifier run collided on the legacy deathmatch test port;
the separate rerun passes. These diagnostics are not the accepted final report. Before executables, old fixtures,
logs and historical reports are preserved. The earlier audit reports remain
valid for their sealed snapshots; their current-source guards are intentionally
not relaxed for this later feature.
