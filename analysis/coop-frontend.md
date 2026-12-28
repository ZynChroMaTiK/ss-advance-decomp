# Co-op campaigns on Windows

The current Windows source build exposes co-op through **Multiplayer → Co-op
campaigns**. This experimental mode passed [uninterrupted campaign
acceptance](coop-acceptance.md) on Windows loopback with 2, 4 and 16 players.

## Prepare the campaign

Give each player the same build and compiled co-op ZIP. Each player needs their
own identical supported ROM. The game sends no assets. To author the ZIP, use
the [spawn plan format](coop-admission.md#authoring) with a separate start for
each player on every map. For example, from the repository root run

```powershell
python editors/slade-ssa/backend/ssa_tool.py compile-coop C:\Mods\MyCampaign --campaign-id example:campaign/main --source C:\Mods\spawns.json --output C:\Build\coop-preview.zip
```

Select the outer ZIP directly. Leave its embedded campaign and spawn plan
together. The picker checks the package before replacing the in-memory selection.
Cancelling or selecting an invalid file leaves the previous choice intact.
Choose the file again to pick up a rebuild. No installation or save is required.

## Start a team

1. Run `play-native.cmd`, open **Multiplayer → Co-op campaigns** and select
   **Campaign**. Each player chooses the same ZIP. The screen shows its title,
   map count and required roster of 2 to 16 players.
2. Set **Mode** to **Host** on one PC and **Join** on all others. Everyone
   sets the same UDP port (1–65535) and **Friendly fire** setting. Friendly
   fire defaults to off. Self-damage stays enabled.
3. Guests enter the host's numeric IPv4 address and choose distinct **Start
   slot** values from 1 through the last authored slot. The host owns slot 0.
   Use the arrow keys to change options and Enter to edit or confirm fields.
4. Select **Host campaign**, then **Join campaign** on each guest. Have
   everyone ready before starting. Admission has a 30-second deadline.
   The overlay shows progress as slots match. Play starts on the first map
   once all slots are present and the initial game states agree.

Esc cancels admission. For a mismatch, compare the campaign, ROM and Friendly
fire setting. Check the address, port and guest slots before trying again.
A lost player, an expired wait or conflicting game states stops the session.
Return to setup and start a new team. There is no late join or reconnect.

## Play and make team decisions

- Move with WASD, turn with the mouse, fire with the left mouse button, jump
  with Space, use with E and select weapons with 1 through 0. H toggles the
  local camera.
- After an individual death, press **R** once the death delay passes. If
  the authored start is blocked, clear it and press R again. Respawning
  retains current weapons and ammo.
- If everyone dies, the map freezes. **Enter** votes to retry with the
  team's map-entry inventories. At an exit, Enter votes to advance or,
  on the last map, finish. **N** declines. Each vote binds for that attempt.
  Every player must respond within the voting deadline of 30 seconds.
  A decline or failed load keeps the prior map frozen for another attempt.
- During play, **Esc** opens a leave prompt. **Y** ends the session for
  everyone. **N** or **Esc** stays. The simulation continues with neutral
  local input while the prompt is open or the window is unfocused.
- After completion or a session error, **Enter** or **Esc** returns to
  setup. The ZIP and settings stay available for another session in this
  process. If Windows is still releasing audio, press Esc to retry cleanup.

## Integration and verification

[The Windows frontend](../platform/win32/game_coop.inc) keeps the menu game
separate from the [checked owner](coop-checked.md). Only the draw callback
borrows the current world. Window repaints reuse completed pixels while voting,
loading or waiting. The owner handles commands, verification, votes and
[optional 48 kHz audio](coop-checked-audio.md). Menu audio is muted while
co-op owns playback. The sound and music levels follow the player's settings
across map changes and retries. An audio failure is local.

Build the Windows Release game and `ssa_coop_frontend_check`. The gameplay
music test supplies the two compiled campaign fixtures. Run from the root

```powershell
python scripts/test-coop-gameplay-music.py
python scripts/test-coop-frontend.py
python scripts/test-coop-frontend.py --audit-only
```

The [launcher test](../tests/test_coop_frontend.c) drives two hidden windows
in one process with keyboard and focus messages over UDP loopback. It supplies
file paths in place of the Windows common dialog. It exercises 16-slot setup,
a switch to two players, invalid selection, corrected port, cancelled admission,
Friendly fire mismatch, departure and rejoin in a fresh session. It then
tests a requested respawn, team wipe, veto, retry, advance, completion and
return. The host uses Software and zero-volume waveOut. The guest uses Original
and silent playback. The test controls placement, floors, death timing, focus
and the clock. It does not establish physical LAN operation, manual file picker
behavior or uninterrupted gameplay.

The [report](coop-frontend-validation.json) binds the build, sources and
fixtures. The audit checks those inputs and the prior regression evidence.
The setup capture is in `build/coop-frontend/setup.bmp`.
