# PC UDP competitive multiplayer

Matched replacement packs (2026-11-07): `--host`/`--join` plus `--arena-mod`
supports one explicit original graphics/XM/SFX replacement pack in the four
original arenas. Native version/mode/capability and full SHA-256 content agreement
must pass before play. Stock arenas retain their old isolation and protocol;
opt-in sessions use a separate compatibility domain. Custom arenas and co-op
remain pending. See the [launch and agreement contract](multiplayer-mod-compatibility.md)
and [validation report](multiplayer-content-validation.json).

Custom arena preview networking (2026-11-07): `--arena-preview compiled.zip` with
Host/Join now plays the bounded authored geometry/scenery subset using separate
mode-2 agreement and immutable admitted bytes across menu re-entry. Two/four real
processes synchronize; changed starts/artwork reject before play. Runtime mod
packaging, source/editor launch and gameplay placements remain pending; co-op is
still unsupported. See [custom arena launching](custom-arena-network.md).

Admission hardening (2026-10-27): incomplete handshakes use a bounded64-entry
challenge table; only valid READY allocates a guest transport slot. Challenges
expire after10s, are scoped to IP+port and responses are capped at32 per250ms
(at most16 retries). Preserve multiple clients behind one IP. Pending expiry
does not emit a player disconnect. Packet layout and compatibility0x5353410F
are unchanged. Native transport, admission and1/4/16-player arena checks pass;
see [audit repairs](pc-port-audit-repairs.md).

Implemented in the current source tree, 2026-10-23. This is an experimental
playable host/join path, not part of the previously published Beta 1 archive.
No ROM instructions run and no ROM data is sent over the network.

Vertical mouse range (2026-10-24): the production sampler accumulates signed32
pitch, including movement while input submission is backpressured. The session
used to reject anything outside signed16, which made arena_tick return a fatal
error for a fast vertical sweep. Encoding now saturates pitch to -32768..32767;
yaw retains its modulo65536 behavior. Submission normalizes the host's own input
through the same decoder as remote input and leaves the caller's sample intact.
Each limit exceeds the complete native pitch span of29128, so this preserves
the resulting clamped view angle for every legal starting pitch. Ordinary wire
values and compatibility0x5353410F are unchanged.

Session regressions send both int32 extremes, signed16 boundaries, just-outside
values, +/-65536, zero and small motion through1/4/16-player lossy sessions.
The hidden Windows frontend also feeds extreme relative motion to the production
sampler for host and guest, checks both peers reach the same aiming limits and
checksums, and verifies GBA mode still suppresses vertical aim. See
multiplayer-mouse-validation.json for build and validation results.

Lobby admission (2026-10-24): incomplete UDP handshakes may reserve transport
slots without joining the lobby. Capacity now counts accepted players, so a
guest in a higher transport slot can use an available seat. Lobby snapshots
use dense row IDs while preserving host transport order, names and colors.
The existing match-start compaction assigns final player IDs. Full lobbies
and active matches still reject additional guests; incomplete-handshake expiry
does not cancel the accepted roster's countdown.

Regression coverage reserves slot0 with an unanswered handshake, admits a real
guest in slot1 to a two-player lobby, checks both roster views, waits through
the orphan's timeout and automatic countdown, then exchanges60 agreed input
frames under the compacted player IDs. Extra joins during the full lobby and
running match must leave both accepted peers connected. The old implementation
fails while polling the legitimate guest. The packet layout, decoded row-ID
bounds and compatibility0x5353410F are unchanged; fixed-roster CLI admission is
unchanged. See multiplayer-admission-validation.json for validation results.

Queued weapon selection (2026-10-24): multiple local wheel/hotkey events before
the next submission now build on the unsent selection, instead of repeatedly
starting from the canonical requested weapon. Repeated Colt keys toggle the
pending single/dual variant; Q can cancel a pending handoff. Unowned or empty
weapons cannot overwrite a valid queued choice. Availability checks are shared
with canonical selection, which still occurs only through agreed input.
No prediction of already-submitted commands was added; packet layout and
compatibility0x5353410F remain unchanged.

The regression fails on the previous implementation's second wheel event.
It exercises local players0 and15 in two independent16-player worlds, with
enhanced weapons on/off, reverse wrapping through UMT/cannon, whole wheel laps,
unavailable hotkeys and Q cancellation. Queuing leaves canonical state and
checksums unchanged; each final handoff is compared over120 agreed ticks.
See multiplayer-queued-selection-validation.json for validation results.

Failure diagnostics (2026-10-24): the transport now distinguishes a received
departure from its ten-second inactivity timeout in local events. The arena
retains the first failure: departure, timeout, no simulation progress despite
heartbeats, checksum disagreement, invalid session data or socket failure.
In particular, the packet-dispatch wrapper cannot overwrite a detected checksum
disagreement with a generic protocol error. Subsequent polls retain the reason.
The Windows frontend displays the corresponding short message after returning
to Multiplayer, including when its local pause menu was open. CLI stderr uses
the same explanation. Message storage remains valid after session destruction.

This is host diagnostic state only: no packet layout, timeout, admission policy,
simulation rule or compatibility ID changed (still0x5353410F). A build mismatch
that prevents the handshake remains a timeout; the port does not claim to know
why an unanswered packet was lost. No new exact-C recovery is implied.

Validation extends transport/session tests with clean departures while waiting,
loading and playing, retained lobby guests, unanswered incompatible handshakes,
heartbeat-only stalls, malformed control messages and persistent desync reasons
under lossy/reordered1/4/16-player traffic. Both suites pass ASan+UBSan with leak
detection enabled. The real hidden Windows frontend checks peer departure while
paused, complete overlay cleanup, settings restoration and the returned menu
message. See multiplayer-diagnostics-validation.json for build/check results.

Target usernames use the presentation-only sight ray, including walls, vertical
aim and GBA auto-aim. A living opponent under the crosshair shows a centered
green small-font label above pickup notices, with no interference with their
timers. Classic places it above the weapon selector as well. All three renderers
share the indexed overlay; Original and Classic HUDs are supported. Names and
the target ID are presentation snapshots, excluded from lockstep checksums.
The label clears when aiming away, on death, and at match end. Focused arena
tests cover both local IDs, HUDs, aim modes, first/third person, simultaneous
pickup text, palette colors and checksum stability. The frontend test verifies
that the canonical session names reach both players' rendering snapshots.
With Classic HUD, the same sight contact colors the crosshair by player health:
green at60HP or above, yellow at25-59HP, red at1-24HP, and neutral without a
living target. Player health uses the normal100HP baseline; overheal stays green.
Boundary/overheal/death tests cover both local IDs, aim modes and camera modes,
including the rendered crosshair palette and unchanged simulation checksum.

Living arena players carry a render-only overhead badge using the original
pickup animation/frame for their equipped weapon. Chainsaw has no pickup;
its badge uses the original NETRICSA art reduced to32/16px and mapped to the
world palette. Badges render at half pickup scale, anchored24 world units above
the player body's height (lowered from48 to sit closer to the head).
The badge changes when the equipped weapon changes, is always hidden for the
local player (including third-person and reflections), and disappears on death. GBA, Software and Vulkan use
the same detached source above the player's height; normal wall clipping,
mip selection and water reflection apply. No pickup entity, collision body or
network state is added. The GBA collector retains its original32-projection
budget. Focused arena coverage checks all ten weapon mappings and GBA projection,
death visibility, first/third-person visibility and checksum stability.

## Playing

The main-menu Multiplayer entry now opens Join, Host and Player configuration.
Host chooses the arena (original localized names), Min players, Max players,
kills1-100 and UDP port. Both counts include the host and stay within1-16,
with Min <= Max; defaults are2/4. Wait players has been removed. Start game
is enabled once the minimum is present. Filling Max players starts the same
10-second countdown automatically; an existing countdown is never reset.
Clicking Start begins a host-timed10-second countdown with replicated status
and audio cues, then automatically locks the roster and enters the match fade.
Any lobby departure cancels the countdown. If enough players remain, Start is
available again; another click or refilling Max restarts the countdown. Players may join up to Max
before roster lock. The CLI still waits for its exact requested count without
this menu gate. There are no late joins after the roster is locked.

Join accepts a typed numeric IPv4 address and port. Username and color are editable
with mouse/keyboard. Escape/cancel and disconnect return to Multiplayer rather than
closing the executable; campaign settings are restored. Host departure ends the
session. Other peers may leave/rejoin before Start; departures during a match
still end the session.

The address and username values use the small font. Large-font rows use the main
menu's two-pixel inset on the8px grid; centered actions also snap horizontally.
Host limits accept numeric text with the usual cursor/deletion controls. Enter,
Escape or changing fields commits/clamps player count to1–16 and kills to1–100;
empty/zero becomes1. Pending text stays separate from the valid saved config.
Left/Right still cycles limits until typing or Home/End starts text editing.

`multiplayer.dat` stores username, color, last address, port, map, min/max players,
kill limit and host rules in a separate64-byte, versioned, checksummed record.
Version4 stores Min players in byte58; v1-v3 migrate to min(2, saved Max).
Max remains byte7 and rules byte57. The former Wait players byte56 is ignored.
Versions1/2 retain the old rules (third-person allowed, other extras off).
Writes are atomic; `--save-file` gives it a sibling `.multiplayer` file,
and Clear Data resets it.
Original16-byte settings and campaign save formats remain unchanged.


```
play-native.cmd --host 2 --arena 0 --port 25600 --frag-limit 20 --name "Sam"
play-native.cmd --join 192.168.1.100 --port 25600 --name "Brian"
```

Host count includes the host and ranges from one to sixteen. Use `--host 1` for solo arena practice. Arena indices0–3 map
to original map indices12–15. Frag limit is1–100, default20. The port defaults
to25600. Join accepts numeric IPv4. All participants load before the first
simulation tick. Only the host needs a UDP firewall exception/port forward;
Internet guests use its public IPv4 address. NAT traversal/UPnP, DNS/IPv6,
matchmaking, reconnect, late joins, host migration and a dedicated-server
executable are not implemented. The host is also a player.

Original arena spawn markers, multiplayer weapon initialization, pickup respawn
tables, frag credit, death animation and automatic respawn run through the native
game. All ten weapon runtimes are indexed by canonical player ID. Each player retains their selected Original or Classic HUD for the session. Host game > Settings toggles vertical aim,
third-person permission, jump and Enhanced weapons; the four flags are replicated
in lobby status and final match configuration. The defaults retain the previous
rules: third-person allowed, the other three off. GBA-rendered players retain
original auto-aim even when vertical aim is permitted. Their aim mode is sent
with input so every peer simulates it identically. Existing PC weapon fixes and
cadence remain. Graphics, FOV, sensitivity and audio remain local preferences;
H chooses the local camera only when permitted by the host. These session overrides
do not rewrite settings or campaign saves. Automap is unavailable during a match.
Esc/P opens the local Resume/Quit menu over the live world. The menu consumes
local gameplay controls but continues submitting neutral lockstep commands;
simulation, audio, damage and respawning continue for everyone. It never sets
the shared pause flag or sends music pause/resume commands. Its own60Hz clock
continues while waiting for peer input. Quit requires Yes confirmation and
returns to Multiplayer; disconnect also clears the overlay. Any participating
player's departure still ends the match.

Match entry fades the menu/lobby to black over30 presentation ticks (0.5s),
presents black before arena construction, then fades in over30 synchronized
simulation ticks after all participants report ready. Network polling continues
throughout; transition commands are neutral and capture resumes on completion.
Both solo (Min players1) and multiplayer lobby starts use this transition. CLI
entry starts at the black-to-arena phase. Campaign fade state remains separate.

Enhanced weapon state is indexed by canonical player ID: dual-Colt ownership,
variants, hand animations, magazines, clocks and reloads are independent for each
player. Pickup upgrade notifications run on every peer for every player, while
sounds and HUD notices remain observer-local. Remote reload sounds are spatial.
Rules, aim pitch/mode and enhanced weapon state are included in consistency hashes.
The12-byte command carries variant, manual reload and free-aim bits in byte11.

Classic HUD score panels show local kills and the match leader's kills.
Campaign NETRICSA unread notices/cues are suppressed in arenas; held Tab/N
continues to show the multiplayer scoreboard. The hidden frontend regression
runs a Classic host against an Original guest and checks synchronized gameplay,
GBA/software/Vulkan rendering, pause/scoreboard overlays and saved preferences.

## Lobby roster

The lobby lists joined usernames with outlined color swatches, including the
host. Two small-font columns fit all16 players above the countdown and actions;
long names use an ellipsis. Black swatches retain a visible grey outline.
Clients send their profile reliably while waiting, before loading/ready. Lobby
status includes slot IDs, names and colors (maximum445 bytes); updates handle
joins, departures, replacements and changes without restarting the countdown.
The lobby accessor skips vacant slots; final match IDs still compact at roster
lock. This presentation list does not mark anyone gameplay-ready.

Validation covers16 peers through lossy/reordered relays, removal of a middle
slot, replacement identity/color with black, and the existing compact-roster
match start. Hidden Windows host/guest checks verify matching names/colors;
16-entry and long-name screenshots live under `build/net-check/lobby-roster-*.bmp`.

## Usernames and scoreboard

`--name "Your name"` sets a name of up to24 printable ASCII characters (the
original game font). Leading/trailing spaces are trimmed; omitted/blank names
use `Player N`. Names are distributed reliably before the match starts. The
host remains a player; the CLI requested count must be present before starting.
The menu host instead starts with its currently connected players.
There are still no late joins, including after starting a solo match.

Hold **Tab** or **N** to show the live NETRICSA scoreboard; release to close.
The world continues running, with no music restart or input pause. It lists
all participants' color, username, kills and deaths, sorted by kills descending,
then deaths ascending and stable player ID. Your row is white. The original
blue/green/red/white overlays remain unchanged. Twelve more colors are generated
from the white shirt overlays: black, yellow, orange, purple, cyan, pink, brown,
grey, lime, teal, navy and gold. They retain every original animation/direction,
mip level, origin and transparent texel; tinted shading is quantized to the current
level's original256-color world palette. Resources142–201 hold the variants;
resource IDs0–141 remain ROM assets. Player body animations101–105 use the same
shared overlay selection in GBA, Software, Vulkan and reflected scene draws.
Swatches and names use the same sixteen-color definitions. Color is reliably
replicated with names before starting and never changes canonical gameplay IDs.
CLI `--color 0..15` also selects these variants. Duplicate colors are permitted.
Deaths include environmental deaths/suicides and persist through respawning.
At the frag limit, the native win hook freezes gameplay and the frontend opens
final standings automatically, including the winner, colors, names, kills and
deaths. Enter or Esc returns to Multiplayer and restores local preferences.
Results replace an open local pause menu, release mouse capture and remain
visible without holding Tab. Neutral network ticks and checksum verification
continue until departure; the existing disconnect policy still ends the session
for the other peers. This is native PC presentation using the ROM font, not a
claim of recovered original multiplayer results-screen parity.

The hidden Windows regression reaches the win hook from a controlled winning
score with both HUD styles, checks pause cleanup and neutral frozen ticks,
renders results through GBA/Software/Vulkan when available, exercises all16 rows
with a maximum-length name, and verifies both Enter and Esc return paths.

## Networking design

`net.c` owns nonblocking Winsock/POSIX UDP, fifteen peer slots, random client
nonces/host session tokens, endpoint and compatibility validation, a ten-second
connection timeout and heartbeats. Reliable stop-and-wait messages are limited
to setup/control. Sequenced datagrams carry repeated batches of gameplay input;
their explicit acknowledgement positions recover loss without retransmitting
obsolete state. The maximum packet is1056bytes, below the usual Ethernet MTU.
The connection token rejects stale-session packets; this is not encryption or
user authentication. Use with trusted peers.

`arena_session.c` implements a host relay with deterministic ordered simulation:
one command per player per60Hz tick, a64-tick bounded history and up to five
redundant frames per packet. No machine invents input for a missing player. Each
can queue up to four local ticks, keeping latency bounded without an unbounded
fire/action queue. A missing peer can stall the match; there is no client
prediction or rollback. High-latency links may run slower. A fifteen-second
simulation progress timeout also catches connected but stalled peers.

The host assigns player0 to itself and players1–15 to guests. The simulation
applies every player's hits locally from the agreed commands. This replaces
the original serial-link damage/pickup request boundary; it does not run
independent single-player worlds or merely draw remote ghosts. Value-only
consistency hashes cover player state, weapons, health/ammo, frags, active entity
order/bodies/animation, respawn timers and mover records. They also cover
projectile source IDs, flight/credit metadata and Time Strike clocks, automatic
weapon cadence, pickup respawn schedules, the pool's live free suffix, sector
heights, mover hazards, switch latches and script state. These fields can alter
future hits, spawns or geometry even while current positions still agree.
Local audio cooldowns, palette flashes, names/colors and unused pool/projectile
storage are excluded. A mismatch ends the
session instead of continuing with diverged combat. No native struct layouts,
pointers or object addresses are used on the wire. The protocol compatibility
constant is now0x5353410C (`SSA_ARENA_PROTOCOL`) for expanded simulation checksums;
it must change when simulation/wire behavior changes; matching release
labels alone are not a substitute for identical builds.

Architecture reference: [GZDoom `src/d_net.cpp`](https://github.com/ZDoom/gzdoom/blob/master/src/d_net.cpp),
consulted for ordered tick commands, readiness, retransmission and consistency
checks. The implementation here is original; GZDoom code was not copied.

## Native composition fixes

- Remote hurt cues now pass the original damage sound gate with an independent
  cooldown per victim. Local audio stays centered; remote audio follows source
 32+player ID and the victim's XYZ. A remote hit cannot overwrite the observer's
  hurt palette or suppress another player's cue. Native palette cadence advances
  the remote gates; these presentation values are excluded from shared checksums.
  The original non-arena damage routine and simulation compatibility are unchanged.

- Every agreed arena player command now supplies that player's canonical ID to
  the recovered movement/protection slot, independently of the display-local ID.
  Previously it remained0: original horizontal physics skipped all other
  players, even though their yaw/jump and peer checksums agreed. Tests now require
  actual XY movement from every ID in2/16-player sessions, including after respawn.
- Jump takeoff, landing and walking cues observe each player's own position,
  health and motion snapshot. Local cues remain centered; remote cues use the
  player's spatial source. Arena runtimes opt into the recovered camera's step
  cadence for every player; the default recovered API remains local-only.
  Grounded-motion filtering suppresses airborne/wall-pushing footsteps. Paired
  local-ID0/15 fixtures cover simultaneous jumps, held-input suppression,
  death/respawn, walking and positional routing with matching event counts and
  simulation hashes. These audio snapshots never enter canonical network state.

- Time Strike admits living registered opponents through the native target
  filter, in both free aim and original auto-aim. The recovered controller's
  freeze flag remains enemy-only: players can move away from the falling object.
  The effect retains the casting player's owner ID separately from its target,
  so delayed blast damage credits the correct shooter. Original100-damage
  falloff, GBA cadence and empty-target gesture/no-ammo/no-sound behavior remain.
  Paired-peer tests cover both shooters/views, both aiming modes, empty gestures,
  firing/impact cues, a100HP kill/frag-limit finish and a200HP survivor.

- Match finalization counts pending zero-health deaths before freezing. Players
  whose death animation already began retain their existing count; repeated
  results ticks cannot add another death. The normal lifecycle/respawn timing
  stays unchanged. This fixes the winning victim being absent from final deaths.
  Gameplay loops stop at finish, including doors frozen mid-motion, without
  playing the door's endpoint cue or changing the music track.

- The local player's established frontend/runtime fields remain stable, while
  the other player runtimes, gameplay, slide workspaces, weapon controllers and
  animations have separate stable storage indexed by canonical ID.
- Every weapon controller runs its firing authority branch. PvP damage takes
  the original received-hit branch once, retaining shooter frag attribution.
- Direct cannonball penetration installs the projectile owner/weapon credit
  for that contact under arena_authority, then restores the borrowed credit,
  hit counter and kill counter. Previously the later explosion had attribution
  but the preceding direct hit did not. Original non-arena incoming-credit
  semantics and cannon flight/penetration behavior remain unchanged.
- Original pickup contacts are applied in the agreed entity order, rather than
  issuing serial-link requests. The original timed arena pickup generator runs.
- Colt infinite-ammo normalization applies to all players; local HUD drawing
  cannot mutate only the observer's inventory.
- Initial entity bit80 is canonical across peers because it affects respawn
  timers as well as visibility. Local body hiding is a render snapshot change.
- Respawn effects are queued during the original unlinked-body phase and
  allocated after the frame, when all player/world ownership contracts hold.
  The effect is presented that frame; gameplay respawn ordering stays native.
- Sprite cache and OAM use the actual local player ID. Other players' weapon
  models and screen-space muzzle flashes are hidden only in presentation.
- Each remote player has an independent spatial audio identity. Continuous
  weapon sounds follow that player and stop on release, death or weapon change;
  they cannot stop another player's loop or the local player's sounds.
- The original four-slot HUD score strip is replaced by the NETRICSA scoreboard.
  Arena HUD allocation stays below the original84-object budget with16 weapons.
  Window titles show the local username/kills/deaths and the winner's name.
- Solo arenas explicitly retain competitive damage, automatic respawn and pickup
  schedules. Extra players reuse ROM spawn markers only after deterministic
  clearance and separation checks; their IDs never become enemy entity types.
  Large matches retain those extra clear positions as respawn candidates, so
  occupying all original markers cannot prevent another player from respawning.

## Validation

- Consistency follow-up (2026-10-24): targeted mutations now detect differing
  projectile speed/owner/weapon/source, high64-bit clock halves, automatic-fire
  phase, switch waits, pickup timing, free-slot ordering, canonical body bit80,
  actor parameters, sector heights and script/switch state. Restoring each field
  restores the original hash. Independent allocations/local views hash equally;
  cosmetic changes, hurt flashes and stale/inactive storage do not alter it.
  Full Release build, all16 focused checks and the complete native arena fixture
  under GCC ASan+UBSan pass. Sixteen separate Windows UDP processes complete180
  matching ticks each on arena3 with Vulkan/GBA mixed rendering. Logs:
  `build/net-check/checksum-full-build.log`, `checksum-sanitizer.log`, and
  `build/multiplayer-check/result.json`. This is localhost testing, not a
  physical LAN or Internet session. All peers require compatibility0x5353410C.

- Hurt-audio follow-up (2026-10-24): Release build and all16 focused tests pass.
  Paired16-player worlds with local IDs0/15 receive simultaneous hits on0/1/15;
  cues use centered/local or spatial/remote sources with exact victim XYZ.
  Tests check rapid-hit suppression, matching local/remote cooldowns, unchanged
  observer flashes, zero-damage/protected hits, and complete context restoration
  after a failing sound callback. Actual Colt duels emit ten hurt cues for ten
  hits from both local views. Canonical state hashes remain equal. The original
  combat fixture passes26,435 assertions under GCC ASan+UBSan after updating
  its obsolete five-player rejection case to SSA_MAX_PLAYERS+1. Logs:
  `build/net-check/hurt-full-build.log` and `hurt-combat-runtime.log`.
  Audio routing is checked through event observers, not a listening test.

- Cannon follow-up (2026-10-24): actual Cannon firing from each player ID in
  paired native worlds checks a100HP kill with60 projectile damage remaining,
  exactly one shooter frag/victim death, respawn when the match continues, and
  the frag-limit winner when it finishes. Each pair agrees on all600 ticks;
  the four cases cover4,800 native game ticks. Release build and all16 focused
  tests pass. Compatibility is0x5353410B; all peers need the updated build.
  The original projectile runtime fixture passes37,132 assertions under GCC
  ASan+UBSan, including both incoming-credit cannon cases. Its all-source
  build retains `-Werror`; multiplayer initializer/control-flow warnings were
  corrected and the harness now links libm. Logs are under
  `build/net-check/cannon-{full-build,projectile-runtime}.log`; the refreshed
  report is `analysis/native-projectile-runtime-validation.json`.

- Movement/audio follow-up (2026-10-24): Release build and all16 focused tests
  pass. The complete native audio fixture passes716,288 checks, including
  single-player footsteps/jump/landing and131 audible ROM songs. A separate
 16-process Windows UDP run on arena3 completes180 synchronized ticks per peer
  with Vulkan/GBA mixed rendering. This is localhost validation, not a physical
  LAN, router or Internet test. Logs: `build/net-check/motion-audio-validation.log`
  and `build/multiplayer-check/result.json`.

- `ssa_net_check`: real loopback UDP, lost HELLO/WELCOME/READY/DATA/ACK,
  duplicate suppression,40 ordered echo messages, send backpressure, three
  peers, mismatched compatibility, timeout and explicit disconnect.
- `ssa_arena_session_check`:1,4 and16 players,600 identical input frames each,
  packet-loss/reordering relays, synchronized usernames, rejected invalid names,
  ready/start synchronization, bounded queues and deliberate checksum mismatch.
- Both transport tests also pass GCC ASan+UBSan (`-no-pie`, leak scanning off
  for WSL compatibility). An initial PIE sanitizer startup failure was rerun
  using the project's required non-PIE configuration.
- `ssa_native_arena_check`: all four maps,1/4/16-player capacities, clear spawn
  placement, solo and player16 respawn/death accounting; four-player movement, pickups,
  firing/weapon switches, controlled PvP death and automatic respawn, and2880
  matching simulation ticks from independent local-player views. Drawing at
  different intervals must not change the checksum. A separate Colt duel
  verifies actual hitscan damage/frag credit, respawn and the frag-limit finish
  from both local views. Audio observers verify independent remote weapon
  loops and their stops. Controlled weapon grants exist only in the test.
  Finalization regressions check the winning victim after a real Colt kill and
  respawn, repeated frozen ticks, and16-player mixed pending/already-counted
  deaths from local IDs0/15. A controlled active door must receive exactly one
  loop stop and no restart/endpoint cue while results remain open.
- `scripts/test-multiplayer.ps1 -Players 16 -Arena 3 -MixedRenderers`: sixteen actual
  Windows game processes,180 agreed ticks each, Vulkan host and GBA clients,
  consistent state hashes, successful exit and captured frames. Artifacts are
  under `build/multiplayer-check/`. Solo frontend startup also passes. Tests
  press/release Tab and N while continuing the match and capture the scoreboard.
- `ssa_menu_multiplayer_check`: keyboard/mouse navigation, editable names/IP/ports,
  capacity/color bounds, lobby commands, complete dotted-address rendering and
  profile roundtrip/corruption rejection.
- `ssa_multiplayer_win32_check`: hidden real frontend windows, menu host/join,
  cancel/re-host, click-triggered minimum-player countdown, solo Start gating, persisted identity, restored
  campaign settings and300 agreed ticks with synchronized black/gold models,
  including120 ticks with the host's pause menu open. Checks live GBA/software/
  Vulkan overlays, resized output, neutral input, unchanged shared pause state,
  matching peer checksums, music continuity, resume, quit confirmation and
  disconnect cleanup. The countdown verifies ten cues plus readiness on both
  peers through the silent mixer (no physical audio device).
  Checks every generated animation's geometry and transparency; screenshots and
  color contact sheet live under `build/net-check/`.
- Session tests cover automatic countdown at Max (including solo Max1),
  cancellation/refill restart, and retaining a manual countdown deadline when
  the lobby fills. They cover no automatic countdown after12 seconds above the
  minimum, early/duplicate Start rejection, departure cancellation, min/max
  validation, solo countdown, replicated guest status, and starting below Max
  with a vacant network slot. That compacted roster exchanges60 agreed frames
  with correct identity/colors. Original1/4/16-player lossy traffic still passes.
- Host-rule additions: config v1/v2 migration and v3 roundtrips, all four menu
  toggles, lobby/final rule replication, and input variant/reload/aim flags through
  lossy UDP. The native fixture adds2900 matching ticks with rules off/on,
  independent renderer viewpoints, two-Colt pickups, automatic/manual reload,
  enhanced shotgun, jumping, vertical aim/auto-aim, third-person gating and respawn.
  The hidden frontend checks the click-triggered start, exact half-intensity/black fade
  pixels, host settings overriding both players' preferences, and restoration
  when leaving. Single-player Enhanced weapons regression passes2,328,067 checks.
- The16 focused CTest checks pass, including campaign settings, original and
  Classic HUD rendering, pause/intermission and software scene regressions.

The complete native arena fixture also passes GCC ASan+UBSan, including all
four maps at1/4/16 players.

Pool-pressure follow-up (2026-10-24): full actor/world capacity no longer aborts
an arena on Rocket, Prion or Cannon commit. The attempted firing animation
finishes silently, without ammo/stat changes or delayed click replay. The
policy runs before the recovered constructor and only for ordered arena play
with its native projectile backend. Test-only inert projectiles hold all100
slots while all16 players attempt each weapon; paired views0/15 compare every
pressure/recovery tick. After releasing the fillers, idle frames fire nothing,
then fresh input produces exactly16 shots and spends one round per player.
Compatibility is0x5353410D; all peers need the updated build.
The full Release build and all16 focused checks pass. The expanded native arena
fixture passes GCC ASan+UBSan, as does the original projectile integration
fixture with37,132 assertions, including its unchanged non-arena full-pool
failure contract. Logs: `build/net-check/pool-full-build.log`,
`pool-sanitizer.log`, and `pool-projectile-runtime.log`.

Input-isolation follow-up (2026-10-24): Escape/window focus loss used to clear
accepted weapon buffers only on the observing PC. A new test reproduces an
immediate state-hash mismatch after a real accepted Colt tap during switching.
With arena_authority, OS/menu callbacks now affect input sampling only; the
agreed disabled command clears all three pending-fire buffers during DISTRIBUTE
on every peer. Controls and weapon requests on that disabled command are neutral.
Already-started animations finish normally. Single-player cancellation remains
immediate. Compatibility is0x5353410E; all peers require this build.

Paired16-player tests cover both local IDs0/15, focus loss and explicit disabling,
an older enabled command arriving before cancellation, no delayed fire after
reenabling, fresh-click recovery, and unchanged campaign cancellation. The real
Windows Escape/release path also checks pending buffers before and after agreed
neutral commands while its existing live-pause network session continues.
The full Release build and all16 focused checks pass, including the hidden
Windows two-peer frontend test. The complete native arena fixture also passes
GCC ASan+UBSan. Logs: `build/net-check/input-isolation-full-build.log` and
`input-isolation-sanitizer.log`; focused results are in
`build/native-windows/focused-tests.xml`. The regression failed at the immediate
post-focus checksum assertion before the production fix.

Selector-feedback follow-up (2026-10-24): another player's shots could close the
observer's Classic weapon selector because the HUD compared shared statistics.
Arena clicks also read the unused campaign sample instead of the agreed command.
The HUD now uses its own command and weapon runtime's presentation-only
shot_serial. Each runtime adds only the shot-counter deltas from its own update;
original statistics are untouched. The serial does not gate gameplay and is
excluded from checksums, so compatibility remains0x5353410E.

The regression reproduces the original remote-fire dismissal, then checks paired
16-player local views0/15 while player7 fires, local immediate-click dismissal,
released buffered shotgun fire after switching, natural selector duration and
serial wrap. Assertions verify which player's serial advances; cosmetic checksum
tests also exclude it. No new exact-C recovery is implied.
The full Release build, all16 focused checks,31,086 hidden Windows weapon-wheel
checks and the complete native arena fixture under GCC ASan+UBSan pass. Logs:
`build/net-check/selector-full-build.log`, `selector-sanitizer.log`,
`build/native-windows/focused-tests.xml`; the wheel report is
`analysis/windows-weapon-wheel-validation.json`.

Solo-respawn follow-up (2026-10-24): practice with one player now restores
normal targetability after respawning. Previously its native arena lifecycle
cleared body flag2, but the original frame wrapper only ran the restoring
countdown for player_count>1. Arena runtimes now select an explicit competitive
frame entry point with the actual roster count; campaign/oracle entry points
retain their original behavior. Compatibility is0x5353410F.

The regression fails on the old solo countdown, then verifies identical exact
timer/flag boundaries at1/2/16 players, paired local views, health/equipment/death
accounting, and real hit traces before and after the30-tick restoration boundary.
Query-only shooter identities exercise solo targetability without registering
extra players. The runtime's arena-mode policy is included in consistency hashes
and has an explicit mutation regression. No campaign playthrough or new exact-C
match is involved. The recovered frame path passes11,656 original-ROM comparisons
and14 guard cases; report: `analysis/native-player-frame-validation.json`.
The full Release build, all16 focused checks and the complete native arena
fixture under GCC ASan+UBSan pass. Logs: `build/net-check/respawn-clock-full-build.log`,
`respawn-clock-rom.log`, `respawn-clock-sanitizer.log`; focused results:
`build/native-windows/focused-tests.xml`.

No physical multi-PC LAN or router/Internet session has been tested. No campaign
playthrough or release/push was performed. Manual multiplayer playtesting,
latency tuning and further original competitive UI parity remain follow-up work.

Menu entry exposed two pre-existing presentation assumptions: small-font period
metrics use0xCD as a one-pixel sentinel (now handled consistently in drawing and
measurement), and GBA display composition must omit uninitialized OAM until the
first synchronized game tick. Neither fix advances simulation while waiting.
