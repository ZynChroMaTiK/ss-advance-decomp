#ifndef SSA_MOD_SCREEN_H
#define SSA_MOD_SCREEN_H
#include "ssa/campaign_screen.h"
enum {SSA_MOD_PANELS=32,SSA_MOD_PANEL_BYTES=20+64+2048+128*128*2};
typedef struct SsaModPanel {unsigned event,map,ticks,song,image;const char *title,*text;const uint8_t *pixels;} SsaModPanel;
typedef struct SsaModScreen {SsaCampaignScreen screen;const SsaModPanel *panel;unsigned count,done;} SsaModScreen;
int ssa_mod_screen_init(SsaModScreen *,const uint8_t *,size_t,unsigned,const SsaModPanel *,unsigned count,unsigned music);
int ssa_mod_screen_step(SsaModScreen *,uint32_t input);
int ssa_mod_screen_draw(SsaModScreen *,uint16_t *);
#endif
