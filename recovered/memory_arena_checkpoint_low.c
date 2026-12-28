/* Exact GBA C at08003384, verified through decomp.wtf. The original byte
 * checkpoint depth has no bounds guard; valid callers stay within eight slots. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

void sub_08003384(void)
{
    MemoryArena *arena = D_03004318;
    u8 depth = arena->low_depth++;
    arena->low_saved[depth] = D_03004318->low;
}
