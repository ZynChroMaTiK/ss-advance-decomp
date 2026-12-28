#ifndef SSA_PLAYER_COLORS_H
#define SSA_PLAYER_COLORS_H
#include <stdint.h>
enum { SSA_PLAYER_SHIRTLESS=16, SSA_PLAYER_COLORS=17 };
/* Original blue/green/red/white, then twelve shaded shirt variants. RGB555. */
static inline uint16_t ssa_player_color(unsigned color) {
    static const uint16_t colors[16]={0x7d08,0x03e0,0x211f,0x7fff,
        0x2108,0x03ff,0x021f,0x6018,0x7fe0,0x5dff,0x1570,0x5294,
        0x03f0,0x4b20,0x4804,0x02b8};
    return color==SSA_PLAYER_SHIRTLESS?0x5bbf:colors[color&15];
}
static inline const char *ssa_player_color_name(unsigned color) {
    static const char *names[16]={"Blue","Green","Red","White","Black","Yellow","Orange","Purple",
        "Cyan","Pink","Brown","Grey","Lime","Teal","Navy","Gold"};
    return color==SSA_PLAYER_SHIRTLESS?"Shirtless":names[color&15];
}
static inline unsigned ssa_player_overlay(unsigned animation,unsigned color) {
    return color<4?animation+5*(color+1):animation>=101 && animation<=105 && color<16?
        142+5*(color-4)+animation-101:animation;
}
#endif
