/* Exact GBA C, verified through decomp.wtf. The cursor is a 32-bit GBA
 * address, then reused for the final halfword bound; this is not host code. */
typedef struct CoveredSpan { s16 first, last; } CoveredSpan;
extern CoveredSpan *D_03003F48;

s32 sub_08000CEC(u16 first, u16 last) {
    u32 cursor = (u32)D_03003F48;
    s16 end = (s16)last;
    if (((CoveredSpan *)cursor)->last < end) {
        do { cursor += 4; } while (((CoveredSpan *)cursor)->last < end);
    }
    {
        s32 bound = (u32)first << 16;
        first = ((CoveredSpan *)cursor)->first;
        if (bound >= (s32)((u32)first << 16)) {
            bound = (u32)last << 16;
            cursor = (u16)((CoveredSpan *)cursor)->last;
            if (bound <= (s32)(cursor << 16)) return 0;
        }
    }
    return 1;
}
