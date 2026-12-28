/* Original two-ended GBA arena setup. Address fields remain 32-bit values;
 * this is not the Windows port's heap allocator. */
typedef struct MemoryArena {
    u32 low, high, available;
    u8 flags, low_depth, high_depth, padding;
    u32 low_saved[8];
    u32 high_saved[8];
} MemoryArena;
extern MemoryArena *D_03004318;

void sub_08003348(u32 base, u32 size)
{
    u32 aligned = ((base + 3) >> 2) << 2;
    u32 capacity = (size >> 2) << 2;
    D_03004318 = (MemoryArena *)(unsigned long)aligned;
    aligned += 0x50;
    capacity -= 0x50;
    D_03004318->low = aligned;
    D_03004318->available = capacity;
    D_03004318->flags = 0;
    D_03004318->low_depth = 0;
    D_03004318->high_depth = 0;
    D_03004318->high = D_03004318->low +
        (((D_03004318->available + 3) >> 2) << 2);
}
