#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "ssa/gamepad_device.h"
#include <string.h>
#include <stdio.h>
int ssa_gamepad_device_open(SsaGamepadDevice *d){
    if(!d || d->initialized)return 0;
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    if(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)<0)return 0;
    SDL_GameControllerEventState(SDL_DISABLE);SDL_JoystickEventState(SDL_DISABLE);
    d->initialized=1;return 1;
}
void ssa_gamepad_device_close(SsaGamepadDevice *d){
    if(!d)return;
    if(d->controller)SDL_GameControllerClose((SDL_GameController *)d->controller);
    if(d->initialized)SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    memset(d,0,sizeof *d);
}
int ssa_gamepad_device_poll(SsaGamepadDevice *d,unsigned preference,SsaGamepadState *out){
    if(!d || !out || !d->initialized || preference>4)return 0;
    memset(out,0,sizeof *out);SDL_GameControllerUpdate();
    if(d->controller && (d->preference!=preference || !SDL_GameControllerGetAttached((SDL_GameController *)d->controller))){
        SDL_GameControllerClose((SDL_GameController *)d->controller);d->controller=NULL;d->scanned=0;}
    uint32_t now=SDL_GetTicks();
    if(!d->controller && (!d->scanned || (uint32_t)(now-d->scan_at)>=500)){
        d->scanned=1;d->scan_at=now;d->preference=preference;
        unsigned ordinal=0;int count=SDL_NumJoysticks();
        for(int i=0;i<count;++i)if(SDL_IsGameController(i)){
            ++ordinal;if(preference && ordinal!=preference)continue;
            d->controller=SDL_GameControllerOpen(i);if(d->controller)break;
        }
    }
    /* Peep does not pump the native window queue. Device notifications must
     * not accumulate, and the Win32 frontend remains its sole message owner. */
    SDL_Event events[16];while(SDL_PeepEvents(events,16,SDL_GETEVENT,SDL_JOYAXISMOTION,SDL_CONTROLLERDEVICEREMAPPED)>0){}
    if(!d->controller)return 1;
    SDL_GameController *c=(SDL_GameController *)d->controller;
    out->connected=1;out->instance_id=(uint32_t)SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c))+1;
    SDL_GameControllerType type=SDL_GameControllerGetType(c);
    out->family=type==SDL_CONTROLLER_TYPE_PS3 || type==SDL_CONTROLLER_TYPE_PS4 || type==SDL_CONTROLLER_TYPE_PS5?SSA_PAD_PLAYSTATION:SSA_PAD_XBOX;
    const char *name=SDL_GameControllerName(c);snprintf(out->name,sizeof out->name,"%.63s",name?name:"Controller");
    for(unsigned i=0;out->name[i];++i)if((unsigned char)out->name[i]<32 || (unsigned char)out->name[i]>126)out->name[i]='?';
    for(unsigned i=0;i<=SDL_CONTROLLER_BUTTON_DPAD_RIGHT;++i)if(SDL_GameControllerGetButton(c,(SDL_GameControllerButton)i))out->buttons|=1u<<(i+1);
    out->left_x=SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_LEFTX);out->left_y=SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_LEFTY);
    out->right_x=SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_RIGHTX);out->right_y=SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_RIGHTY);
    int left=SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_TRIGGERLEFT),right=SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    out->left_trigger=(uint16_t)(left<0?0:left);out->right_trigger=(uint16_t)(right<0?0:right);return 1;
}
