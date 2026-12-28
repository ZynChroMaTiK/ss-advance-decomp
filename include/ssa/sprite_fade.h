#ifndef SSA_SPRITE_FADE_H
#define SSA_SPRITE_FADE_H
/* Ordered coverage keeps indexed GBA art and GPU resident composition native.
 * Zero preserves the original raster exactly;255 is completely invisible. */
static inline int ssa_sprite_fade_visible(unsigned fade,unsigned x,unsigned y){
    static const unsigned char bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    return !fade || fade<=16u*bayer[(y&3)*4+(x&3)];
}
#endif
