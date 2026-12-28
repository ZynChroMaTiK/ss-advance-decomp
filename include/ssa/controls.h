#ifndef SSA_CONTROLS_H
#define SSA_CONTROLS_H
#include <stdint.h>
#include <stddef.h>
/* Device-independent actions. Backends translate into this vocabulary; it does
 * not alter simulation commands or bind a future Vita port to Win32 keys. */
enum SsaControlAction {
    SSA_CTL_FORWARD,SSA_CTL_BACKWARD,SSA_CTL_LEFT,SSA_CTL_RIGHT,SSA_CTL_FIRE,
    SSA_CTL_JUMP,SSA_CTL_USE,SSA_CTL_RELOAD,SSA_CTL_PREV,SSA_CTL_NEXT,SSA_CTL_LAST,
    SSA_CTL_VIEW,SSA_CTL_MAP,SSA_CTL_SCORE,SSA_CTL_PAUSE,SSA_CTL_ZOOM_IN,SSA_CTL_ZOOM_OUT,
    SSA_CTL_WEAPON1,SSA_CTL_WEAPON2,SSA_CTL_WEAPON3,SSA_CTL_WEAPON4,SSA_CTL_WEAPON5,
    SSA_CTL_WEAPON6,SSA_CTL_WEAPON7,SSA_CTL_WEAPON8,SSA_CTL_WEAPON9,SSA_CTL_WEAPON10,SSA_CTL_ACTIONS
};
/* Keyboard tokens are virtual-key values on Windows. Mouse tokens are separate. */
enum {SSA_CTL_MOUSE1=256,SSA_CTL_MOUSE2,SSA_CTL_MOUSE3,SSA_CTL_MOUSE4,SSA_CTL_MOUSE5,
    SSA_CTL_WHEEL_UP,SSA_CTL_WHEEL_DOWN,SSA_CTL_TOKENS,SSA_CONTROLS_BYTES=192};
enum SsaPadButton {SSA_PAD_NONE,SSA_PAD_SOUTH,SSA_PAD_EAST,SSA_PAD_WEST,SSA_PAD_NORTH,
    SSA_PAD_BACK,SSA_PAD_GUIDE,SSA_PAD_START,SSA_PAD_L3,SSA_PAD_R3,SSA_PAD_L1,SSA_PAD_R1,
    SSA_PAD_UP,SSA_PAD_DOWN,SSA_PAD_LEFT,SSA_PAD_RIGHT,SSA_PAD_L2,SSA_PAD_R2,
    SSA_PAD_MOVE_UP,SSA_PAD_MOVE_DOWN,SSA_PAD_MOVE_LEFT,SSA_PAD_MOVE_RIGHT,SSA_PAD_BUTTONS};
enum {SSA_PAD_XBOX,SSA_PAD_PLAYSTATION,SSA_PAD_VITA};
typedef struct SsaControls {
    uint16_t keys[SSA_CTL_ACTIONS][2];
    uint8_t pad[SSA_CTL_ACTIONS];
    uint8_t enabled,device,sensitivity_x,sensitivity_y,deadzone,invert_y,swap_sticks,invert_mouse,labels;
} SsaControls;
typedef struct SsaControlState {
    uint8_t down[SSA_CTL_TOKENS],blocked[SSA_CTL_TOKENS];
    uint32_t pad_down,pad_blocked,held;
} SsaControlState;
typedef struct SsaGamepadState {
    int16_t left_x,left_y,right_x,right_y;
    uint16_t left_trigger,right_trigger;
    uint32_t buttons; /* bit SsaPadButton; bit0 is unused. */
    unsigned connected,family;
    uint32_t instance_id; /* Local hotplug identity; never saved or networked. */
    char name[64];
} SsaGamepadState;
void ssa_controls_defaults(SsaControls *);
int ssa_controls_valid(const SsaControls *);
int ssa_controls_equal(const SsaControls *,const SsaControls *);
int ssa_controls_encode(const SsaControls *,uint8_t *,size_t);
int ssa_controls_decode(SsaControls *,const uint8_t *,size_t);
/* Assigning a used input removes its old binding. Zero means unbound. */
int ssa_controls_bind(SsaControls *,unsigned action,unsigned slot,unsigned token,unsigned gamepad);
void ssa_controls_key(SsaControlState *,unsigned token,unsigned down);
void ssa_controls_pad(SsaControlState *,uint32_t buttons);
uint32_t ssa_controls_resolve(const SsaControls *,SsaControlState *,unsigned enabled);
void ssa_controls_block(SsaControlState *);
uint32_t ssa_controls_pad_buttons(const SsaControls *,const SsaGamepadState *);
void ssa_controls_look(const SsaControls *,const SsaGamepadState *,double *x,double *y);
const char *ssa_controls_action_name(unsigned);
void ssa_controls_key_name(unsigned,char *,size_t);
const char *ssa_controls_pad_name(unsigned,unsigned family);
#endif
