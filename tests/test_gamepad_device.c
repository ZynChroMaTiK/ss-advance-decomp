#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "ssa/gamepad_device.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"gamepad line%d: %s (%s)\n",__LINE__,#x,SDL_GetError());exit(1);}}while(0)
static unsigned checks;
int main(void){
    SsaGamepadDevice device={0};SsaGamepadState state;CHECK(ssa_gamepad_device_open(&device));
    CHECK(!(SDL_WasInit(0)&(SDL_INIT_AUDIO|SDL_INIT_VIDEO)));
    for(unsigned family=0;family<2;++family){
        SDL_VirtualJoystickDesc desc;memset(&desc,0,sizeof desc);desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;desc.naxes=SDL_CONTROLLER_AXIS_MAX;desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;
        desc.vendor_id=(Uint16)(family?0x054c:0x045e);desc.product_id=(Uint16)(family?0x05c4:0x028e);
        desc.name=family?"Virtual PlayStation test":"Virtual Xbox test";
        desc.button_mask=(1u<<SDL_CONTROLLER_BUTTON_MAX)-1;desc.axis_mask=(1u<<SDL_CONTROLLER_AXIS_MAX)-1;
        int index=SDL_JoystickAttachVirtualEx(&desc);CHECK(index>=0 && SDL_JoystickIsVirtual(index));
        SDL_Joystick *joy=SDL_JoystickOpen(index);CHECK(joy);
        device.scanned=0;CHECK(ssa_gamepad_device_poll(&device,0,&state) && state.connected);
        CHECK(state.family==family);
        for(unsigned b=0;b<=SDL_CONTROLLER_BUTTON_DPAD_RIGHT;++b){
            CHECK(SDL_JoystickSetVirtualButton(joy,(int)b,1)==0);
            CHECK(ssa_gamepad_device_poll(&device,0,&state) && state.buttons==(1u<<(b+1)));
            CHECK(SDL_JoystickSetVirtualButton(joy,(int)b,0)==0);
        }
        CHECK(SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_LEFTX,-22000)==0);
        CHECK(SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_RIGHTY,24000)==0);
        CHECK(SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767)==0);
        CHECK(ssa_gamepad_device_poll(&device,0,&state) && state.left_x==-22000 && state.right_y==24000 && state.right_trigger==32767);
        CHECK(ssa_gamepad_device_poll(&device,4,&state) && !state.connected);
        device.scanned=0;CHECK(ssa_gamepad_device_poll(&device,0,&state) && state.connected);
        SDL_JoystickClose(joy);CHECK(SDL_JoystickDetachVirtual(index)==0);
        CHECK(ssa_gamepad_device_poll(&device,0,&state) && !state.connected && !state.buttons && !state.left_x);
    }
    ssa_gamepad_device_close(&device);CHECK(!device.initialized && !device.controller);
    printf("Virtual Xbox/PlayStation: %u checks passed.\n",checks);return 0;
}
