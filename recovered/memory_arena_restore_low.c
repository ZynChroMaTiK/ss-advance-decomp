/* NONMATCHING: decomp.wtf score45 (98.2%); index/address registers differ.
 * Excluded from exact totals. No original checkpoint bounds guard. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

void sub_080033A4(void)
{
    MemoryArena *arena = D_03004318;
    u32 previous = arena->low;
    u8 depth = --arena->low_depth;
    arena->low = arena->low_saved[depth];
    D_03004318->available += previous - D_03004318->low;
}
