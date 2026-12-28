# Custom arena preview networking

Entry 16 remains **partial**. The geometry/scenery arena preview now has a real
Windows Host/Join path, a separate content-agreement mode and repeatable menu
re-entry. The [item extension](custom-arena-items.md) adds original pickups and
original item-pad schedules. [Saved folder/GRO source launch](custom-arena-source.md)
is now available through `--arena-source` and an explicit `--arena-id`.
Runtime mod registration and SLADE compile/play controls remain unfinished. The delivered
roadmap total remains **16/18**; co-op remains unsupported.

## Compile and play

Author a map using the existing type-2 **Arena respawn start** placements and the
[native arena-preview restrictions](custom-arena-preview.md), then compile from
the saved source folder:

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-arena C:\Mods\MyArena --map-id myarena:map/first --output C:\Mods\arena-preview.zip
```

Host a two-player match:

```powershell
.\play-native.cmd --host 2 --arena-preview C:\Mods\arena-preview.zip
```

Join from another machine, substituting the host's address:

```powershell
.\play-native.cmd --join 192.168.1.20 --arena-preview C:\Mods\arena-preview.zip
```

Every peer must use matching compiled content and the same compatible game build
and pinned ROM. The host's player count must fit the map's admitted capacity.
`--port`, `--name`, `--color`, `--frag-limit` and renderer controls retain their existing
meaning. A single-player host can be used for an arena playtest.

After leaving the match, Host/Join retains this selected arena. The map row and
lobby identify **Custom arena**; the original-map selector is fixed in this mode.
An excessive player limit reports the arena's capacity without silently changing
the setting. Host cancellation and a subsequent match retain the agreement gate.
Relaunch the process to select revised content or return to ordinary arena launch.

`--arena-preview` requires Host/Join and cannot combine with `--mod`, `--arena-mod`,
campaign/map previews, source-cache options, alternate original arenas, installed
mod browsing or save-file overrides. It accepts only the compiled private arena
ZIP. This is not a new `.ssamod` runtime package kind. The original replacement
path remains `--arena-mod`; ordinary stock arena launching remains unchanged.

## Admission, identity and lifetime

The frontend reads at most 8 MiB, checks measured length including growth/truncation
and I/O failure, and invokes full native arena admission before opening networking.
It retains its own immutable bytes for the entire process. Initialization and
menu re-entry use that copy, even if the source file is later removed or edited.
No file path or file handle is borrowed during play. There is no arena live reload,
content download, automatic fallback or implicit replacement stack. Profiles,
scores and campaign progress are not written by this launch mode.

The logical identity is:

```text
SHA256("SSAARP01" || SHA256(map.wod) || SHA256(preview.json)
                   || SHA256(scene.bin) || SHA256(starts.bin))
```

It is exposed only after native validation. The member order, names and STORED
ZIP structure still follow the private preview contract. ZIP timestamps are
excluded from identity; changing geometry, palettes, artwork/animation bytes or
starts changes identity. This does not relax archive admission or make arbitrary
ZIP repacking legal. ROM validation still occurs before any frontend peer session.

## Separate agreement mode

Custom previews use the existing opt-in transport domain and reliable 49-byte
`M` message, with its fixed 48-byte descriptor:

| Field | Custom arena preview |
| --- | --- |
| Version | 1 |
| Mode | 2 (`SSA_MP_CUSTOM_ARENA`) |
| Capabilities | 16 (`SSA_MP_MAP`), or 48 with the original arena item extension |
| Offset 12 word | Admitted player limit, 1..16 |
| Identity | All 32 bytes of the native logical identity |

Mode 1 original replacement packs retain a zero word at offset 12 and their
existing capability bits. Their descriptor bytes and the stock arena compatibility
constant are unchanged. Unknown modes/bits/versions, invalid capacities and
cross-mode or content disagreement fail before gameplay. Guest configuration and
lobby snapshots independently enforce the admitted player limit and map mode.

Custom sessions reserve protocol map slot **16**; it is never passed to a ROM map
loader. Original sessions still accept only slots 12..15. The frontend dispatches
slot 16 through the custom arena initializer. Existing input sequencing,
loss/reordering handling, readiness, checksums, rules and roster behavior are
shared; no new weapon, AI or pickup mechanics are introduced.

As with the existing UDP transport, this detects mismatched honest clients; it is
not authentication or anti-cheat attestation. It does not enable co-op or authorize
campaign controllers. Those require separately designed/admitted behavior.

## Validation

Build `ssa_native_game`, `ssa_custom_arena_session_check` and
`ssa_custom_arena_win32_check`, then run
`python scripts/test-custom-arena-network.py`. The
[delivery report](custom-arena-network-validation.json) records:

- Mode/capability/capacity admission, original-mode isolation, forged configuration
  rejection, 1/4/16-peer loss/reordering sessions, countdowns and roster departures.
- Hidden real Windows menus: fixed map selection, capacity errors, Host/Join,
  cancellation and two successive 180-tick matches. The guest's temporary source
  file is removed immediately after admission; its later matches still use the
  same owned bytes. No installed mod browser, profile writes or live reload.
- Separate two- and four-process matches, mixing Original/Software/Vulkan
  rendering, reaching 180 synchronized ticks per peer. Changed starts or animated
  material pixels fail on both peers before play, with explicit diagnostics.
- Identical logical content with different ZIP timestamps agrees. Invalid previews,
  excessive capacity, missing Host/Join and mixed launch modes are rejected.
- All 52 backend files still match native and SLADE distributions.

Stock arena sessions, original replacement-pack agreement, hidden Windows
multiplayer menus and the native custom-arena foundation regressions also pass.
These are local UDP tests, not a physical LAN/Internet certification or manual
campaign playthrough. Asterion, installed packs, ROM, saves and all 33 exclusions
remain preserved.
