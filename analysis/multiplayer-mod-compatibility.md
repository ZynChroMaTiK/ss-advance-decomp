# Multiplayer mod compatibility

Delivered 2026-11-07 for the currently supported **original competitive arenas**.
Every peer explicitly selects one admitted original replacement pack. The session
compares the complete native package identity, agreement version, multiplayer mode
and capability set before exchanging arena configuration or starting gameplay.
Custom arenas and co-op remain separate unfinished roadmap entries. A subsequent
[custom arena preview milestone](custom-arena-network.md) adds a bounded mode-2
Host/Join path. Content comparison does not by itself synchronize new gameplay
or complete either roadmap entry.

## Launching a matched session

On the host:

```powershell
.\play-native.cmd --host 2 --arena 0 --arena-mod "C:\Mods\ArenaArtwork.gro"
```

On the guest, substitute the host's address:

```powershell
.\play-native.cmd --join 192.168.1.20 --arena-mod "C:\Mods\ArenaArtwork.gro"
```

Both use the same compiled logical pack. Editable folders/GRO and already compiled
`.ssamod` packages use the existing source preparation/native admission paths.
Source compilation retains native PID/birth leases. A source archive and a compiled
package can match when they produce exactly the same admitted runtime content.
Reordering ZIP members or changing ZIP timestamps does not change that identity.
Changing manifest bytes (including release/title), artwork, XM or PCM data does.
Dependencies must already resolve to an admitted replacement-only runtime pack.

Use the existing `--port`, `--name`, arena and multiplayer settings. `--arena-mod`
requires `--host` or `--join`; ordinary `--mod` does not implicitly opt into
multiplayer. The selection survives returning to the menu and choosing Host/Join
again; these sessions retain the same agreement gate and show the pack ID in the
lobby. Relaunch to change/remove the selected pack. No separate menu pack picker
or automatic content transfer is provided.

## Supported content and boundaries

- Native `SSA_MOD_GRAPHICS` packages containing original graphics, original XM
  replacements and/or original sound replacements are admitted. Audio-only packs
  work. Campaign packages (including combined campaign/replacement packages),
  legacy texture-only packs and unrecognized modes are rejected by `--arena-mod`
  before networking. Custom previews use the separate `--arena-preview` route.
- Indexed palettes, original target layouts, masks and existing replacement
  limits are unchanged. Derived player shirt colors refresh from replaced white
  artwork before tick zero; original geometry, collision, rules and simulation
  checksums stay unchanged. Original, Software and Vulkan rendering are covered.
- XM uses the existing original targets **110..133**. This does not add arena music
  routing: for example arena level 12 uses ROM song 135 and keeps that fallback.
  Title music 111 and original SFX can use the selected replacements.
- Ordinary arenas retain their old mod isolation. Installed browser stacks do not
  silently join a matched session. Only the explicitly admitted runtime package
  supplies replacements.
- F5 live reload remains unavailable in multiplayer. Content stays fixed for the
  session; no downloads, automatic mismatch repair, saves or checkpoint migration
  are introduced.

## Agreement contract

The stock arena compatibility value remains `0x5353410f`. Opt-in sessions use its
XOR with `SSA_ARENA_CONTENT_DOMAIN` (`0x4d4f4401`) in the existing transport
handshake, isolating them from stock clients. Existing gameplay packet layouts
and deterministic simulation rules are unchanged.

The first reliable application message is byte `M` followed by exactly 48 bytes:

| Offset | Bytes | Value |
| --- | --- | --- |
| 0 | 4 | Little-endian agreement version, currently 1 |
| 4 | 4 | Little-endian mode: 1 = original arena, 2 = custom arena preview |
| 8 | 4 | Little-endian capability bits |
| 12 | 4 | Zero for mode 1; admitted player limit (1..16) for mode 2 |
| 16 | 32 | Full native content SHA-256 identity |

For mode 1, capability bits are graphics=1, XM=2, original sounds=4 and decal
artwork=8. At least one of the first three is required; decals require graphics
and offset 12 stays zero. Mode 2 requires capability 16 (custom map), or 48 with
the [original arena item extension](custom-arena-items.md), and a player limit
of 1..16. Its identity binds all four admitted logical
preview members, as specified in the custom arena guide. Unknown bits, versions
or modes, an all-zero identity, wrong lengths and invalid mode-specific words
fail admission. The descriptor is copied into the session and compared in
full, without truncating the hash. Native package loading first validates payload
hashes, content readers and the pinned ROM; the runtime identity binds the exact
manifest and logical payload under its existing SSAMOD version domain.

Both sides send their descriptor before higher-level configuration. Missing,
duplicate, malformed or different proofs fail the session; reliable controls
cannot bypass the proof. Gameplay submission is unavailable until normal arena
readiness and agreement complete. Pending agreement has a 30-second budget;
arriving in an old idle lobby starts a fresh budget, while another arrival cannot
extend an already pending group. Disconnects clear proof state for that transport
slot. Locked rosters preserve sparse transport-slot membership independently of
dense player numbers.

This is accidental mismatch detection on the existing trusted UDP model, not
authentication or an anti-cheat attestation. A modified client can lie about its
content. Custom arena previews use their own admitted mode 2; additional arena
gameplay and co-op still require appropriate admission/capabilities, complete
content identity and synchronized gameplay validation. They must not claim mode 1.

## Validation

Run `python scripts/test-multiplayer-content.py` after building
`ssa_native_game`, `ssa_multiplayer_content_check` and
`ssa_multiplayer_content_win32_check`. The reproducible
[delivery report](multiplayer-content-validation.json) records executable hashes
and separate-process logs. Coverage includes:

- Every identity byte, capability disagreement, invalid version/mode/reserved
  fields, forged/missing proof, stock isolation, idle lobby joins, departures and
  reliable 1/4/16-player loss/reordering sessions.
- Native admitted versus repacked identity, changed release, audio-only acceptance
  and campaign rejection; all four arenas, exact replacement pixels and derived
  shirts, unchanged simulation checksums and all three renderers.
- Real Windows audio bank installation, title XM dispatch, original PCM dispatch
  and ROM arena-song fallback; menu Host/Join retains agreement on re-entry.
- Separate game processes: folder versus compiled and GRO versus compiled each
  reach 180 synchronized ticks; changed release and changed PCM fail before play.
- All 52 backend files remain identical in the native and SLADE distributions.

Existing stock transport, 1/4/16-player sessions, native arena simulation and
hidden Windows multiplayer-menu regressions also pass. Tests use local UDP and
owned hidden test processes, not a physical LAN/Internet session or manual
playthrough. No installed pack, ROM, save or Asterion content is modified.
