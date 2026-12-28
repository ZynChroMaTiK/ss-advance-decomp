/* Exact GBA C, verified through decomp.wtf. Addresses remain 32-bit values;
 * this is recovery code, not the Windows port's host allocator. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

u32 sub_080033D8(u32 requested)
{
    MemoryArena *arena;
    u32 size, result, available;
    size = (requested + 3) >> 2 << 2;
    arena = D_03004318;
    result = arena->low;
    available = arena->available;
    arena->low = result + size;
    arena->available = available - size;
    return result;
}
