# Attached conversion effect

`projectile_effect.c` recovers the complete type-E2 controller at `080113E4`.
It follows the target stored in entity+20: unlink, copy target X/Y, set Z to
target Z + height + 48 units, then insert again. A target with flag20 requests
destruction instead. The native caller defers release until the helper returns.
All position arithmetic wraps to 32 bits. This effect does not apply the
target's periodic health drain or retargeting. Those behaviors belong to the
enemy controller and shared navigation; see `projectile-conversion.md`.

`test-projectile-effect` compares 8,192 complete original executions with native
C under UBSan. The test compares the full entity bytes and callback order/XYZ;
only unlink, insert and release are controlled. Six invalid-input guards,
8,349 callback reentry checks and both callback failure paths also pass.
Earlier effects remain on callback failure. See
`projectile-effect-validation.json` for the source hash and ROM identity.

The caller must retain both entity and target storage, prevent target slot reuse
while attached, and consume the destruction request before releasing either.
No rendering or animation playback is implemented here.

The separate matching candidate `recovered/projectile_effect_follow.c` now
matches `080113E4` exactly: 64 bytes/32 instructions, confirmed through the
actual decomp.wtf `compile_and_diff` on 2026-10-23. The previous 97.9% candidate
loaded the flags before the mask constant. Declaring the target first, then
`register u32 mask = 0x20; mask &= target->flags;` reproduces the original
instruction order using ordinary C. Declaring the mask before the target
moves its initialization too early; changing flag signedness does not help.
No inline assembly or fixed-register extension is used.

The portable native implementation already had the recovered behavior and is
unchanged. Its 8,192 complete-ROM comparisons, 8,349 callback reentry checks,
six guards and two callback failure paths were rerun successfully under UBSan.
The matching C and guarded native adapter remain distinct implementations.

The regenerated export contains 79 C functions and rebuilds the full ROM
byte-for-byte, with no C fallbacks. The previous editable export was archived
by the workspace driver before regeneration. Evidence, candidate hashes and
the unchanged original ROM SHA-1 are in
`projectile-effect-matching-validation.json`.
