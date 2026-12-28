# Private co-op original sound replacements

This milestone extends entry 17's private co-op preview and PCM consumer. Overall
delivery remains **17/18**. It does not expose a playable co-op launch mode.

## Authoring and admission

Use the existing `mod.json` `sounds` mapping, existing `ssa.sound` definitions and
mono signed-16 WAV assets. `compile-coop` accepts these root mappings alongside a
standalone campaign and the existing spawn plan. Dependencies, overrides and
root graphics remain excluded. The later [gameplay music](coop-gameplay-music.md)
extension also accepts a soundtrack bank. The two layouts below describe
packages without that optional bank.

An export without mappings remains the exact two-member ZIP. A nonempty mapping
adds the canonical stored regular member `original-sounds.bin`, compiled by
the existing original sound compiler. Source snapshots, folder/GRO equivalence,
source/plan change detection and atomic output publication remain in force.
The three entries sort as `campaign.zip`, `original-sounds.bin`, `spawns.bin`.

The optional member uses existing `SSASFX01`: nonempty, at most 110 sorted unique
original IDs (0..109), at most 32 MiB, bounded sample rates, length, gain, priority
and voice limits. Every sample must have flags zero: mono PCM, with spatial and
loop behavior selected by the original engine. Stereo, authored looping and
nonpositioned definitions are rejected. Unmapped IDs use the ROM.

The outer archive retains canonical order, CRCs, matching local/central headers,
regular stored files and exact EOF. The legacy limit is 65 MiB; a three-member
archive permits 97 MiB while retaining the separate 64 MiB campaign and 32 MiB
bank limits. No extraction, ZIP64, compression, extras, links or extra members.

Legacy identity is SHA-256 of `SSACOOP1 || SHA256(campaign) || SHA256(spawns)`.
Banked identity is SHA-256 of `SSACOOP2 || SHA256(campaign) || SHA256(spawns) ||
SHA256(bank)`. Domains are eight ASCII bytes. The spawn header still binds only
the unchanged campaign payload. A bank change therefore changes the admitted
session identity without changing campaign or spawn bytes. This is private
content identity, not implemented co-op network agreement.

Admission copies the encoded bank into owned storage before publication. Caller
bytes may be released after success. Failure/cancellation frees provisional bank
and campaign storage and leaves output untouched. Two additional cancellation
checkpoints surround bank decoding; legacy checkpoint ordering is unchanged.

## Playback and lifetime

Each newly prepared PCM mixer borrows the session preview's immutable bank. This
includes late attachment, detach/reattach, successful retry and map advancement.
Mixers are freed before their owning preview. Cancelled preparation retains the
old world, bank, mixer, transport and generation. There is no live bank mutation
or independent replacement setting; each existing original-sound consumer still
requires its own opt-in.

Footsteps, player, enemy, mover, hurt and detached effect sources use the common
original-song lookup, preserving native source identity, spatial falloff, loop
policy, voice limits and priority. Authored event sounds and ambient emitters
submit their own PCM and remain separate. XM map/event music is also independent.
No gameplay serial, combat, input, save, network protocol or launch UI changes.

## Validation

`scripts/test-coop-sound-replacements.py` runs authoring/export tests, independent
native admission checks, then all seven existing audio consumer gates with both
a complete 110-slot bank and a sparse 55-slot bank. The sparse bank exercises ROM
fallback alongside replacements. A test-only oracle bank hook supplies the same
samples to independent reference mixers; production independently owns/adopts
the bank from its ZIP and never reads that environment variable.

The native checks cover owned bytes, unchanged legacy payload and identity,
changed bank identity, cancellation at every checkpoint, malformed bank/archive
rejection and PCM attachment after caller bytes are overwritten. Existing audio
gates retain their PCM, quiet-world, loop, muted history, retry/advance,
cancellation, respawn, overflow, source retirement and rendering assertions.

Fixtures use synthetic PCM and controlled game states; they are not listening
tests or uninterrupted campaign playthroughs. Native visual particle lifetimes,
gameplay music/device integration, network admission/simulation, player-facing
launch and end-to-end co-op validation remain. The roadmap's audio substep stays
unchecked.

The [validation report](coop-sound-replacements-validation.json) passes three
authoring tests, 26 malformed bank/archive cases and every admission cancellation
checkpoint (nine legacy and eleven banked in the two-map fixture). The 14 audio
suite runs cover 2,424 fixture cases and 1,822,272 PCM comparisons across 2/4/16
players, BSP/convex/wide maps, all three renderers and 8000/44100/48000 Hz output.
The deliberately mismatched oracle detects a PCM difference. Both 55-file backend
distributions match the source. No installed pack, ROM or save was changed.

All 57 Windows targets build. Strict GCC checks pass for changed production and
test files; the earlier capture ASan/UBSan suites pass again. Legacy co-op,
actual SLADE control/encounter editing, audio, arena, browser and multiplayer
regressions pass, followed by the complete source/executable evidence audit.
