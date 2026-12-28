# Co-op campaign entry admission

This document describes entry 17's initial admission milestone: a private source
compiler and independent native reader for explicit team starts on every campaign
map, extended with optional original SFX and XM replacement banks. The
[Windows launcher](coop-frontend.md) accepts the compiled ZIP directly under
**Multiplayer → Co-op campaigns**. The [campaign acceptance tests](coop-acceptance.md)
use this compiler for the full 2, 4 and 16 player runs.

The subsequent [frozen-entry milestone](coop-entry.md) can now construct independent
tick-zero native worlds from this admission result. It does not enable simulation
or a playable co-op session.

This milestone preserves an existing compiled single-player campaign byte for
byte and adds a separate spawn plan. It does not add an arena mode, runtime mod
kind, protocol capability, save format, AI behavior or gameplay scripting.
Original enemy/pickup definitions, geometry, scenery, palette, audio and story
remain the campaign's existing content.

## Authoring

Create a separate JSON spawn plan and run:

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-coop C:\Mods\MyCampaign --campaign-id example:campaign/main --source C:\Mods\spawns.json --output C:\Build\coop-preview.zip
```

Saved folders and editable GRO sources are supported. Output must be outside the
source and cannot overwrite the plan. The compiler accepts standalone campaigns
and optional existing root `sounds` and `soundtrack` mappings. Dependencies,
overrides and root graphics remain excluded. Existing campaign/map compilers remain
authoritative. No new registered asset type or map placement type is introduced.

Example plan (coordinates must match the actual maps):

```json
{
  "format": "ssa.coop-spawns",
  "version": 1,
  "campaign": "example:campaign/main",
  "players": 2,
  "maps": {
    "example:map/first": [
      {"x": 128, "y": 128, "angle": 0},
      {"x": 320, "y": 128, "angle": 90}
    ],
    "example:map/second": [
      {"x": 128, "y": 128, "angle": 0},
      {"x": 128, "y": 320, "angle": 180}
    ]
  }
}
```

The plan is bounded to 64 KiB and rejects duplicate JSON keys and unknown fields.
It names exactly every campaign map, with the same 2..16 player slots on each map.
Array order is the canonical player-slot order. Slot 0 must retain that map's
original start position and native heading. Coordinates are integral source-map
units, floor-relative; angles are integers 0..359 in the existing map convention,
compiled to the original 8-bit heading. Native admission derives floor height.

Starts must be strictly inside one sector, with 48 units of boundary clearance,
and separated by at least 96 units on one axis. They must occupy dry, stationary,
non-exit sectors and clear all authored scenery cylinders using the existing
32-unit player radius. The initial profile conservatively reserves 256 units on
one axis from every original actor or pickup, including dormant actors. This is
an entry-admission restriction, not a change to collision or pickup behavior.
Future runtime enemy/player collision checks remain necessary.

Compilation uses a frozen source snapshot, checks the complete campaign and
rechecks source and plan before atomic output publication. Failed compilation or
stale inputs preserve an existing output. Source artwork, geometry and definitions
are never edited by this command.

## Private compiled representation

The outer ZIP contains two required files and up to two independent audio banks.
The writer stores regular files in lexicographic order.

| Entry | Contents |
| --- | --- |
| `campaign.zip` | Unchanged canonical single-player campaign preview, at most 64 MiB |
| `original-music.bin` (optional) | Existing `SSAXMR01` original soundtrack replacements, at most 64 MiB |
| `original-sounds.bin` (optional) | Existing `SSASFX01` original sound replacements, at most 32 MiB |
| `spawns.bin` | `SSACSP01` team-start data, at most 4,144 bytes |

The outer limit starts at 65 MiB. An SFX bank adds 32 MiB to the limit and
a soundtrack bank adds 64 MiB. Both together allow up to 161 MiB.
Native admission rejects extra/duplicate
members, links, compression, descriptors, ZIP64, comments, hidden trailing bytes,
inconsistent directories and bad CRCs. It never extracts files.

`spawns.bin` is little-endian: eight-byte magic `SSACSP01`, `uint16` map count,
`uint16` player count, zero `uint32`, then the SHA-256 of the exact `campaign.zip`
bytes. Each map row contains its existing 128-byte zero-padded campaign map ID
followed by one eight-byte record per player: signed `int16 x`, signed `int16 y`,
`uint16 heading` (0..255), and zero `uint16`. Map rows follow campaign order.
There are no implicit starts, extra respawn pools, scripts or inferred formation.

`ssa_coop_preview_load_controlled` first performs full native campaign admission,
then independently validates every start against admitted native map geometry,
surfaces, movers, scenery and actors. It owns the campaign, copied spawn table and
any admitted audio banks. Rejection or cancellation leaves the output unchanged.
Already-loaded geometry is
reused for start queries rather than rebuilding topology per player.
The [checked owner](coop-checked.md) binds the entire private package identity
during admission. SHA-256 hashes the eight literal ASCII domain bytes with no
terminator, then the raw SHA-256 digests of the following files in order.

| Banks | Domain | Digest order | Bytes before hashing |
| --- | --- | --- | --- |
| Neither | `SSACOOP1` | campaign, spawns | 72 |
| SFX | `SSACOOP2` | campaign, spawns, SFX | 104 |
| Soundtrack | `SSACOOP3` | campaign, spawns, soundtrack | 104 |
| Both | `SSACOOP4` | campaign, spawns, SFX, soundtrack | 136 |

The first two identities retain their original encoding. Changing a valid
secondary heading or even an unused soundtrack entry changes identity.
Ordinary map, arena and campaign readers reject the outer co-op preview.
See [gameplay music](coop-gameplay-music.md) for selection and playback rules.

## Verification and remaining work

Run `python scripts/test-coop-admission.py` after building
`ssa_coop_preview_check` and `ssa_native_game`. The gate covers source validation,
stale source/plan rejection, atomic output preservation, folder/GRO equality,
exact campaign bytes, 2/4/16-slot BSP/convex/wide admission, malformed containers and spawn data,
cancelled loads, identity changes and isolation from existing readers. No game is
initialized by the co-op reader. See [validation evidence](coop-admission-validation.json).

Nine source tests and 67 native malformed-preview cases pass, with nine
cancellation checkpoints for each profile. The existing native arena selection
gate still completes two synchronized matches and original/custom campaign return;
the normal campaign browser regression also passes. All 55 backend files match
the native and SLADE distributions. No co-op multiplayer playthrough is claimed.

The next milestone must establish a shared campaign simulation with canonical
player slots while preserving original enemy controllers. Decisions about
authority, inventory/rewards, exits, death and team retry must be explicit and
tested before network or frontend exposure. Mid-level saves, branching, persistent
authored variables, general scripting, new AI and other scrapped features remain
excluded. Asterion, installed packs, the original ROM, user saves and the later
showcase are untouched.
