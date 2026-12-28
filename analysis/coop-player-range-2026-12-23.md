# Host co-op player ranges — 2026-12-23

Host co-op now has **Min players** and **Max players**, with the same numeric
text editing, cursor keys, Backspace/Delete, confirmation and arrow cycling as
host deathmatch. Co-op retains its supported 2–16-player range. Typed values
are clamped on commit, and reducing the maximum also reduces the minimum when
necessary. The six setup rows are Campaign/level, Min players, Max players,
UDP port, Settings and Create lobby. Guests cannot change these host options.

[Captured host setup](../build/coop-player-range-2026-12-23/focused-main-final/frontend/setup.bmp.host-coop.png).

The maximum is lobby capacity. The minimum enables the host's explicit Start
once every connected player has matched the campaign. A full lobby still does
not auto-start. Starting below capacity freezes the connected roster, keeps
each selected player's authored start on every map, compacts slot numbers, and
builds the corresponding launch package independently on every peer. No assets
are transferred. All peers must match the new package before gameplay starts.
Unused slots are absent from the game, respawn and unanimous voting.

The host's min/max preferences remain available after leaving. They are local
setup state, not new fields in existing disk save/profile formats. Campaign
grouping/scrollbars, game rules, Friendly Fire, all renderers, 60 Hz simulation,
weapons, audio ownership and the static launcher App remain intact. The separate
unfinished built-in Advance co-op gameplay adapter remains explicitly unavailable.

## Lobby and package compatibility

Equal limits use the existing C/L/P/G lobby messages byte-for-byte, including
the existing protocol domain and checked transport handoff. Variable ranges
add two explicitly identified messages within that lobby domain:

- `R`: the 165-byte configuration with its first byte set to R, followed by one
  minimum-player byte. The existing player count is the maximum capacity.
- `F`: 35 bytes: F, the little-endian 16-bit connected-slot mask, and the new
  32-byte package identity. It is accepted only once, after the original range
  configuration and content match, with an exact ready roster containing the
  host and this guest. Its population must meet the minimum and be below capacity.

Before F, the host queues the final original roster L for each peer. Peers then
derive the same smaller package, resend the existing P content acknowledgement,
and proceed through the existing G/checked-descriptor ordering on the same UDP
socket. The original C reconfiguration rejection and checked slot-binding guards
remain. Only the explicit F start transition compacts established bindings.
Late joins are rejected while sealing. A participant disconnect or invalid
profile during sealing fails the lobby instead of changing the fixed team.

Range lobbies require peers with this extension. Legacy fixed-size lobbies keep
their existing messages and behavior; an older client cannot silently interpret
R/F as a different legacy message. Runtime campaign, ROM, sound/music banks,
existing SSACSP package formats and gameplay wire formats are unchanged. The
new subset API uses the established spawn/package identity calculation and
does not modify the admitted campaign, starting map or rules.

## Evidence

The first Windows focused run passed numeric editing/clamping, ten lobby teams,
612 catalog checks, and a native 2-of-4 loaded-campaign session with 120 matched
ticks. The catalog checks retain the old starting-map/observer and deterministic
package assertions, and add invalid masks, unchanged campaign data and exact
selected starts on every map. Lobby coverage retains all six legacy teams and
the negative slot-binding fixture, with full range, sparse subset, minimum
readiness, delayed content, late joins and departure during sealing added.

Main Release, fresh no-Vulkan Release and isolated acceptance builds pass.
Final Windows and no-Vulkan focused checks each pass 369,098 lobby assertions,
612 catalog checks, the retained menu/profile checks, and the loaded-campaign
2-of-4 native lifecycle. Linux ASan/UBSan/leak checking also passes the lobby,
catalog/subset and menu components. The broad gate passes all 38 CTests, eight
multiplayer renderer cases, menu/pause/fade timing, Vulkan synchronization and
exact pre-change gameplay captures for GBA, Software and Vulkan.

All six full-roster campaigns pass (2/4/16 players, both Friendly Fire settings,
44 separate Windows peers). Two additional campaigns start below capacity:
2-of-4 and 4-of-16, six more peers, both with Friendly Fire. Every team completes
in 3,208 ticks with matching peers and unchanged combat, positive-ammunition,
respawn, wipe, retry, exit and completion assertions. Each smaller-team run
loses and duplicates both new R/F messages in addition to all five existing
packet-fault categories. The initial smaller-team runner stopped before launch
because the shared evidence inventory expected three package files. The repaired
runner retains all three freshly generated packages and all original assertions;
the failed report and original runner are preserved.

All 524 protected inputs remain unchanged, with no pre-gate profile drift.
Seven production files change; the other 425 files in the prior inventory match.
All 15 before snapshots and 1,304 archived surface/menu artifacts are preserved.
Results are recorded in `coop-player-range-validation.json`. Dated before files,
diagnostics, captures and fresh verification outputs are under
`build/coop-player-range-2026-12-23`. Older evidence remains historical.
These are controlled component, hidden-window and UDP-loopback checks, not
physical-display/LAN, listening, full-engine sanitizer or new FPS claims.
