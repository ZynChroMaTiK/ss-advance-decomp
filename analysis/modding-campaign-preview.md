# Custom campaign preview and checkpoints

Implemented 2026-10-24. SLADE's **Compile Campaign Preview** builds a bounded
linear campaign from the existing static multi-sector map profile. The native
frontend advances when the living player enters the named exit sector, carries
or resets inventory, and saves a separate map-entry checkpoint. This is a
development ZIP profile, not the complete `.ssamod` loader or frozen v1 contract.

## Authoring and launch

1. Create maps using the [static map profile](modding-map-preview.md), all with
   the project's single shared palette and one texture family per map.
2. Create a Campaign definition. Put map IDs in `maps` in play order and set
   `entryMap` to the first. Set `inventoryCarry` true or false.
3. Give each map definition exactly one exit, for example
   `"exits": {"leave": "demo:map/second"}`. The last map uses
   `"exits": {"leave": "end"}`.
4. In each map, select the exit sector and set its SSA property
   `user_ssa_exit` to `leave`. Exactly one sector must name that exit; it cannot
   contain the player start. Save map edits and project entries.
5. Choose **SSA > Compile Campaign Preview**, select the campaign, and save
   the development `.zip` outside the authoring project.

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-campaign path/to/project --campaign-id demo:campaign/main --output build/my-campaign.zip
./build/native-windows/Release/ssa_native_game.exe orig/SSA.gba --campaign-preview build/my-campaign.zip
```

Run `python scripts/test-campaign-preview.py` after building to regenerate
`build/ssa-campaign-preview.zip` and its editable
`build/ssa-campaign-preview.ssaproj`. Import the latter in SLADE to inspect a
two-map example. These fixtures contain generated artwork/geometry; the game
still uses the user's unchanged ROM for base runtime resources.

## Progress and persistence

The session starts at the first map or resumes its saved map entry. Entering an
exit sector advances to the next map; the terminal `end` exit records completion
and closes the preview. Escape closes it. Death also closes it; relaunch resumes
the entry checkpoint. There is no mid-map/world-state save or automatic respawn
UI in this profile. A completed campaign reports completion on later launches;
`--campaign-new` explicitly restarts and replaces its checkpoint.

`inventoryCarry: true` preserves weapons, ammunition, score, weapon selection,
Colt state and third-person preference. A new map resets health to 100 and armor
to zero. Pending weapon acquisition queues and the original NETRICSA journal
are cleared. With carry disabled, the next map uses fresh starting inventory;
score and third-person preference persist. Custom initial loadouts remain rejected.

Default checkpoints are `campaign-checkpoints/<archive-sha256>.ssacp`, relative
to the working directory. `--campaign-save-dir directory` selects another
directory. The full deterministic compiled ZIP is hashed: any content change,
including a title change, intentionally starts separate progress. There is no
checkpoint migration across builds in this profile. Original saves, settings,
scores and multiplayer preferences are disabled for these sessions.

Writes use a private temporary file, flush, and atomic replacement. An exclusive
session lock prevents concurrent writes to the same checkpoint. Corrupt,
incompatible or unreadable checkpoints fail without automatic replacement.
Failed replacement retains the previous checkpoint and stops the preview.
Smoke runs disable persistence unless an explicit save directory is supplied.

## Admission and binary layout

All maps are validated before the first one starts. Each retains the existing
static-map geometry, texture, BSP and count limits. Campaigns admit 1..16 unique
maps in a linear route. The native loader independently checks route ordinals,
exit sector bounds, exclusion of the start sector and identical world palettes
across all maps. A positive-height portal is not proof that a player can traverse
it; author playtesting remains necessary. Exit detection runs after simulation
ticks and ends catch-up stepping before the handoff.

The outer ZIP is at most 64 MiB and uses canonical ordered STORED entries:
`campaign.bin`, `campaign.json`, `maps/000.zip`, and subsequent zero-padded maps.
Inner map ZIPs retain the 8 MiB admission limit. Compression, encryption, links,
extra entries, comments, extra fields, descriptors, ZIP64, duplicate entries,
CRC disagreement and trailing data are rejected. The exact JSON profile line is
`{"format":"ssa.campaign-preview","version":1}` followed by LF.

All integers below are little-endian. `campaign.bin` contains:

| Offset | Field |
| --- | --- |
| 0 | Eight-byte `SSACAMP1` signature |
| 8 | Map count, u16 |
| 10 | Inventory carry, u16 boolean |
| 12 | Reserved zero, u32 |
| 16 | Campaign ID, 128-byte NUL-padded printable ASCII |
| 144 | Campaign title, same encoding |
| 272 | Map records, 136 bytes each |

Each record contains a 128-byte map ID, u16 exit sector, u16 next ordinal
(`0xffff` for the final map), and u32 reserved zero. IDs and titles have 1..127
characters. IDs follow the authoring namespace/path grammar. Titles are limited
to printable ASCII only in this development cache. The cache is generated;
authoring uses JSON, indexed PNG and plain `.udmf` source maps (legacy source-map ZIPs remain readable).

The checkpoint is exactly 128 bytes: `SSACPS01` at 0, archive SHA256 at 8,
map index u16 at 40, completion byte at 42, zero at 43, weapon ownership u16 at
44, signed health/armor halfwords at 46/48/50, ten signed ammo halfwords at 52,
score u32 at 72, then selected/previous weapon, third-person, alternate weapons,
dual Colts, selected/previous variant and two Colt round counters at 76..84.
Bytes 85..123 are zero; CRC32 over bytes 0..123 is stored at 124. Decoding validates
identity, length, CRC, reserved fields, completion/index and inventory selections
before changing the session. Checksums detect corruption, not authenticity.

## Scope and evidence

This implements campaign ordering, one sector-entry exit per map, inventory
handoffs, completion and isolated entry checkpoints. It does not implement
branches, chapters/cutscenes, variables, unlocks, loadouts, custom actors/colliders,
scripts, fences, tracker playback, custom NETRICSA, dependency/override resolution
or general `.ssamod` export/loading. Unsupported map/campaign execution fields
are rejected. The frontend suppresses inherited original map music; XM playback
is pending. The earlier preview's base HUD/weapon palette limitation still applies.

`test_campaign_compiler.py` covers deterministic output, route and marker
validation, missing starts, carry policy and failed-export preservation.
`test_campaign_preview.c` walks both maps through real native input for carry
and reset policies (104 ticks each), checks handoff failure, map-entry resume,
completion and malformed checkpoints/packages. The Windows script additionally
tests persistent second-map resume, replay, corruption, concurrent locks,
replacement failure, content identity and original-profile sentinels. See
[recorded campaign results](modding-campaign-preview-validation.json).

No original campaign playthrough or manual editor/play session is required or
claimed. The separate SLADE, static-map, room and focused native suites provide
regression evidence. The subsequent [package linker](modding-package-resolution.md)
adds build-time dependency/override resolution and logical-entry identity in
version 2 bundles. General runtime package loading and asset execution adapters
remain pending; this document describes the unchanged version 1 profile.

The completed validation pass built the Windows game and SLADE variant, passed
all 63 Python authoring tests and the native SLADE save/compile integration
(including exit-marker save/reload), and passed all 16 focused native regressions.
Both earlier map/room suites passed. The campaign core also compiled under GCC
C11 with `-Wall -Wextra -Wpedantic -Werror`. The packaged editor backend's campaign
listing and compilation produced the same bytes as the reference compiler;
nine deliberately malformed campaign packages were rejected.
