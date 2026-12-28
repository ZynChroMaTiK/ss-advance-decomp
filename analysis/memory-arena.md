# Original memory arena recovery

The GBA game uses a two-ended arena selected by the pointer at03004318.
This pass recovers its allocation/checkpoint helpers as C. The Windows port
continues to use host allocations; none of these recovery files is linked into
the native game, and multiplayer compatibility remains0x5353410F.

## Layout and behavior

The original header occupies0x50 bytes. Offsets0/4 hold the low/high cursors;
offset8 holds available bytes. Initialization clears byte0C. Bytes0D/0E
hold the low/high checkpoint depths. Eight low checkpoints begin at10 and
eight high checkpoints begin at30. Addresses and arithmetic remain32-bit.

| Routine | Behavior | Matching status |
| --- | --- | --- |
| 08003348 | Align/select the arena, reserve header, initialize cursors and depths | Exact,60 bytes |
| 08003384 | Advance the byte depth; save low cursor in the previous slot | Exact,32 bytes |
| 080033D8 | Round requested bytes up to four, return old low cursor, advance low, subtract available | Exact,36 bytes |
| 080033FC | Advance the byte depth; save high cursor in the previous slot | Exact,32 bytes |
| 080033A4 | Decrement low depth, restore low, add released bytes to available | Nonmatching, score45/98.2% |
| 0800341C | Decrement high depth, restore high, add released bytes to available | Nonmatching, score50/97.5% |
| 08003444 | Round request up to four, subtract high/available, return new high | Exact,32 bytes; previously matched machine draft |

The original code has neither capacity checks nor checkpoint-depth guards.
The low allocator rounds with unsigned `(requested + 3) >> 2 << 2`, including
32-bit wraparound. Restore routines preserve the original arithmetic and global
pointer rereads. These are recovered contracts, not a proposed host allocator.

Initialization03348 rounds the base address up to four bytes and the supplied
size down to four, then reserves the80-byte header. It does not additionally
subtract the base-alignment adjustment or guard undersized regions. Low starts
after the header; high starts after the available space. Both checkpoint depths
are cleared, while header padding and saved checkpoint slots remain untouched.
The high allocator03444 uses the same unsigned request rounding as low allocation,
subtracts that amount from high/available, and returns the new high cursor.

Graphics loading uses the high checkpoint pair around temporary buffers; the
call at15888, for example, saves the cursor, calls the already matched high-end
allocator03444, decompresses data, transfers it through DMA, then restores it.
Low-end allocation is also called by map, entity, player and renderer setup.

## Evidence

The actual decomp.wtf compiler/judge accepted03348,03384,033D8 and033FC at score0. The
formatted files in `recovered/` were recompiled independently at score0. The
new readable unsigned03444 also passes the judge at score0; because its machine
draft was already exact, it adds no function or bytes to recovery totals. The
restore candidates differ in register allocation and remain excluded from
exact recovery totals and the exported C set. CE hurt resume13438 remains at
score40/98.2% after further targeted attempts; no native enemy behavior changed.

`tests/test_recovered_memory_arena_rom.py` compiles the seven recovery files on
the host with UndefinedBehaviorSanitizer and compares complete header bytes,
surrounding canaries and allocation return values against isolated original ROM
calls. It covers4,096 randomized/directed cases per function, all eight valid
checkpoint slots, unsigned allocation edge cases, and512 nested sequences for
each end using the actual recovered low/high allocators. Another512 sequences
initialize the arena, interleave allocations at both ends, and restore all
checkpoints in both orders. Every call checks the full header and surrounding
bytes, selected global pointer and allocation result. Initialization uses an
exclusively reserved low host page mapped at the same numeric address in Unicorn;
all four base alignments, header padding, saved slots, undersized lengths and
32-bit size wraparound are included. No graphics-loader integration is claimed.

All56,832 comparisons pass with UBSan. The result and source hashes are in
`recovered-memory-arena-validation.json`. Reproduce with:

```powershell
wsl -d Ubuntu -- bash -lc 'cd /mnt/c/SeriousEngine/Coding/ss-advance-decomp && .venv-linux/bin/python tests/test_recovered_memory_arena_rom.py'
```

The complete export rebuild is byte-identical to the pinned ROM with no fallback:
88 of527 catalogued functions,3,346 of87,680 catalogued bytes (3.82%). Discovery
is incomplete, so this percentage is not whole-game decompilation coverage.

The low checkpoint was admitted through split_function only after its behavior
was compared directly with the ROM. The importer initially omitted the two-byte
alignment and referenced literal after its return, yielding a26-byte target and
a false score300 size mismatch. The bounded fix is preserved in
`patches/decomp-wtf-gba-literal-padding.patch` and applied idempotently by
`scripts/patch_luvdis.py`. It includes zero alignment only when followed by a
recognized literal pool and never crosses the next known function. Seven cases
exercise the actual importer, with storage stubbed, in
`tests/test_gba_candidate_literal_pool.py`.

`scripts/repair_memory_checkpoint_catalogue.py` repairs only the previously
imported03384 entry, checking the pinned ROM, old target bytes, referenced pool
and next function before extending its target26->32 bytes. It does not mark a
match: the subsequent real compile_and_diff establishes that independently.
The failed truncated-target attempt remains recorded. Four more low-restore
forms did not improve its best score45; its claim was released with notes.

Latest setup recovery evidence and live catalogue totals are recorded in
`memory-setup-matching-validation.json`; earlier passes remain in
`memory-low-checkpoint-matching-validation.json` and
`memory-arena-matching-validation.json`. No campaign playthrough, native
gameplay changes, Windows executable rebuild, release, commit or push is part
of this recovery pass.
