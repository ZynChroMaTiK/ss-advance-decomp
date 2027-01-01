#ifndef SSA_INTERMISSION_H
#define SSA_INTERMISSION_H
#include "ssa/native_completion.h"
#include "ssa/pause.h"
#include "ssa/map_view.h"
#include "ssa/ui_overlay.h"
/* Stable presentation owner; borrows the game's assets/math. Free or
 * reset before destroying that game. No gameplay fields are changed here. */
typedef struct SsaIntermission {
    const SsaNativeGame *game;
    SsaCompletion tally;
    SsaPause pause;
    SsaWeaponObject objects[84];
    SsaSpriteDispatch sprites;
    SsaSpritePool pool;
    SsaSpriteCache cache;
    SsaSpriteOam oam;
    SsaHudNotice notice;
    SsaHudSpriteState hud,bonus;
    unsigned loaded,completion,frame,commands[8],command_count,error_line;
    unsigned final_visible_ticks;
    SsaMapView text;
    unsigned classic;
    uint16_t background_palette[256]; /* Completion's original final grayscale BG palette; OBJ stays colored. */
    SsaUiOverlay pause_layer;
    unsigned layer_frame,layer_selection;
} SsaIntermission;
int ssa_intermission_init(SsaIntermission *,const SsaNativeGame *,unsigned language,unsigned completion);
/* Pause input uses packed edges; completion uses held bit1 and pressed bit1.
 * Fresh completion presses settle the current bonus in full. The final text
 * stays readable for180 visible ticks; automatic advance waits for music.
 * Fresh confirm after60 visible ticks dismisses even while music is playing.
 * voice_finished is the original music-player completion status (or1 without
 * audio). The legacy argument name does not imply recorded speech.
 * Returns1 active,0 finished,-1 error. Commands serviced by host each tick. */
int ssa_intermission_step(SsaIntermission *,uint32_t held,uint32_t pressed,unsigned voice_finished);
/* Original glyph/number sprites, or main-menu fonts for Classic HUD, over a
 * PC/reference frame (live for multiplayer). Completion captures must render
 * with background_palette and no gameplay HUD. Preserves resolution; draw never advances time. */
int ssa_intermission_overlay(SsaIntermission *,const uint32_t *,unsigned width,unsigned height,uint32_t *);
/* Live multiplayer pause, reused between UI ticks. No world pointer in the layer. */
const SsaUiOverlay *ssa_intermission_pause_layer(SsaIntermission *);
/* Native240x160 pointer cells; selection changes only on real enabled rows.
 * Returns packed confirm edge on click,0 otherwise. */
uint32_t ssa_intermission_pointer(SsaIntermission *,int x,int y,unsigned click);
#endif
