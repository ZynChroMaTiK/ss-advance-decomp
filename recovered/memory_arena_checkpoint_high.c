/* Exact GBA C, verified through decomp.wtf. Original checkpoint depth is a
 * byte and has no bounds guard; valid callers must stay within eight slots. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

void sub_080033FC(void)
{
    MemoryArena *arena = D_03004318;
    u8 depth = arena->high_depth++;
    arena->high_saved[depth] = D_03004318->high;
}
