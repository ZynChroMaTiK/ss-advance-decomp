#ifndef SSA_GAMEPAD_DEVICE_H
#define SSA_GAMEPAD_DEVICE_H
#include "ssa/controls.h"
typedef struct SsaGamepadDevice {
    void *controller;
    unsigned initialized,preference,scanned;
    uint32_t scan_at;
} SsaGamepadDevice;
/* SDL owns only joystick/controller subsystems. No video, audio, window or
 * renderer ownership. Call on the frontend thread; zero-init before first use. */
int ssa_gamepad_device_open(SsaGamepadDevice *);
void ssa_gamepad_device_close(SsaGamepadDevice *);
int ssa_gamepad_device_poll(SsaGamepadDevice *,unsigned preference,SsaGamepadState *);
#endif
