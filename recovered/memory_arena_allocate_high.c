/* Original GBA high-end allocation. Arithmetic wraps at 32 bits; the original
 * routine performs no capacity checks. Not the native PC heap allocator. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

u32 sub_08003444(u32 requested)
{
    u32 size = ((requested + 3) >> 2) << 2;
    MemoryArena *arena = D_03004318;
    u32 result = arena->high - size;
    arena->high = result;
    arena->available -= size;
    return result;
}
