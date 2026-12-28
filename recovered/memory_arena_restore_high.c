/* NONMATCHING: decomp.wtf score50 (97.5%); initial pointer/index registers
 * differ. Excluded from exact totals. No original checkpoint bounds guard. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

void sub_0800341C(void)
{
    MemoryArena *arena = D_03004318;
    u32 previous = arena->high;
    u8 depth = --arena->high_depth;
    u32 restored = arena->high_saved[depth];
    u32 delta = restored - previous;
    D_03004318->high = restored;
    D_03004318->available += delta;
}
