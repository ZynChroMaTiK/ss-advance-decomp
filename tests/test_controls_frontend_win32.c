/* Hidden native window, deterministic focus and normalized device samples. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "ssa/gamepad_device.h"
static unsigned fake_clock,pad_polls;
static LONGLONG fake_stamp;
static BOOL test_counter(LARGE_INTEGER *out){if(!fake_clock)return QueryPerformanceCounter(out);out->QuadPart=fake_stamp;return TRUE;}
static BOOL test_frequency(LARGE_INTEGER *out){if(!fake_clock)return QueryPerformanceFrequency(out);out->QuadPart=1000000;return TRUE;}
static int test_pad_poll(SsaGamepadDevice *d,unsigned preference,SsaGamepadState *out){
    (void)d;(void)preference;memset(out,0,sizeof *out);++pad_polls;return 1;
}
#define QueryPerformanceCounter test_counter
#define QueryPerformanceFrequency test_frequency
#define ssa_gamepad_device_poll test_pad_poll
static HWND test_foreground;
static HWND controlled_foreground(void){return test_foreground;}
#define GetForegroundWindow controlled_foreground
#define wmain embedded_controls_frontend
#include "../platform/win32/game.c"
#undef wmain
#undef QueryPerformanceCounter
#undef QueryPerformanceFrequency
#undef ssa_gamepad_device_poll
#undef GetForegroundWindow
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"controls frontend line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void key(App *a,unsigned k,unsigned down){SendMessageW(a->window,down?WM_KEYDOWN:WM_KEYUP,k,0);CHECK(!a->failed);}
static void active(App *a){
    a->menu_active=a->screen_active=a->net_active=0;a->captured=1;
    ssa_pc_input_runtime_focus(&a->game->input_runtime,1);ssa_pc_input_runtime_enable(&a->game->input_runtime,1);
    controls_dispatch(a);
}
int wmain(int argc,wchar_t **argv){
    CHECK(argc==3);static App a;a.rom=malloc(0x800000);a.rom_size=0x800000;a.game=calloc(1,sizeof *a.game);a.menu=calloc(1,sizeof *a.menu);CHECK(a.rom && a.game && a.menu);
    FILE *f=_wfopen(argv[1],L"rb");CHECK(f && fread(a.rom,1,a.rom_size,f)==a.rom_size);fclose(f);
    CHECK(ssa_native_game_init_campaign(a.game,a.rom,a.rom_size,0,1,NULL)==1);
    a.settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a.render_width=240;a.render_height=160;a.mute=a.no_music=1;
    CHECK(ssa_native_game_apply_settings(a.game,&a.settings)==1);
    CHECK(ssa_menu_init(a.menu,a.rom,a.rom_size,0)==1);ssa_controls_defaults(&a.controls);
    WNDCLASSW wc={0};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassW(&wc));
    a.window=CreateWindowExW(0,CLASS_NAME,L"Hidden controls fixture",WS_OVERLAPPEDWINDOW,0,0,320,240,NULL,NULL,wc.hInstance,&a);CHECK(a.window);
    a.controls_ready=1;test_foreground=a.window;active(&a);
    CHECK(ssa_controls_bind(&a.controls,SSA_CTL_FORWARD,0,'I',0));
    key(&a,'W',1);CHECK(!(a.game->input.down&SSA_PC_W));key(&a,'W',0);
    key(&a,'I',1);CHECK(a.game->input.down&SSA_PC_W);
    SsaGamepadState pad={0};pad.connected=1;controls_pad_sample(&a,&pad,96,0);pad.left_y=-32768;
    controls_pad_sample(&a,&pad,100,0);key(&a,'I',0);CHECK(a.game->input.down&SSA_PC_W);
    pad.left_y=0;controls_pad_sample(&a,&pad,104,.004);CHECK(!(a.game->input.down&SSA_PC_W));
    CHECK(ssa_controls_bind(&a.controls,SSA_CTL_FIRE,0,SSA_CTL_MOUSE2,0));CHECK(ssa_controls_bind(&a.controls,SSA_CTL_FIRE,1,'F',0));
    SendMessageW(a.window,WM_LBUTTONDOWN,0,0);CHECK(!a.game->input.left_down);SendMessageW(a.window,WM_LBUTTONUP,0,0);
    SendMessageW(a.window,WM_RBUTTONDOWN,0,0);CHECK(a.game->input.left_down);key(&a,'F',1);
    SendMessageW(a.window,WM_RBUTTONUP,0,0);CHECK(a.game->input.left_down);key(&a,'F',0);CHECK(!a.game->input.left_down);
    CHECK(ssa_controls_bind(&a.controls,SSA_CTL_FIRE,1,VK_MENU,0));
    SendMessageW(a.window,WM_SYSKEYDOWN,VK_MENU,0);CHECK(a.game->input.left_down);
    SendMessageW(a.window,WM_SYSKEYUP,VK_MENU,0);CHECK(!a.game->input.left_down);
    for(unsigned renderer=0;renderer<3;++renderer){a.original_renderer=renderer==SSA_RENDER_GBA;
        pad.right_x=32767;pad.right_y=32767;uint32_t reference=0;
        const unsigned rates[]={30,60,120,240,1000};
        for(unsigned r=0;r<5;++r){a.control_fraction_x=a.control_fraction_y=0;a.game->input.pending_yaw=0;a.game->input.pending_pitch=0;
            for(unsigned i=0;i<rates[r];++i)controls_pad_sample(&a,&pad,1000+i,1.0/rates[r]);
            uint32_t yaw=a.game->input.pending_yaw;if(!r)reference=yaw;
            CHECK(yaw>65000 && yaw<66000 && abs((int)yaw-(int)reference)<=a.game->input.yaw_per_count);
            CHECK(a.original_renderer?!a.game->input.pending_pitch:a.game->input.pending_pitch<0);
        }
    }
    pad.right_x=pad.right_y=0;pad.right_trigger=32767;controls_pad_sample(&a,&pad,3000,0);CHECK(a.game->input.left_down);
    SendMessageW(a.window,WM_KILLFOCUS,0,0);test_foreground=NULL;controls_pad_sample(&a,&pad,3004,.004);CHECK(!a.game->input.left_down);
    test_foreground=a.window;active(&a);controls_pad_sample(&a,&pad,3008,.004);CHECK(!a.game->input.left_down);
    pad.right_trigger=0;controls_pad_sample(&a,&pad,3012,.004);pad.right_trigger=32767;controls_pad_sample(&a,&pad,3016,.004);CHECK(a.game->input.left_down);
    pad.instance_id=2;controls_pad_sample(&a,&pad,3018,.002);CHECK(!a.game->input.left_down);
    pad.right_trigger=0;controls_pad_sample(&a,&pad,3019,.001);
    pad.right_trigger=32767;controls_pad_sample(&a,&pad,3020,.001);CHECK(a.game->input.left_down);
    pad.connected=0;controls_pad_sample(&a,&pad,3020,.004);CHECK(!a.game->input.left_down);
    /* Menu navigation and capture use fixed controls even after rebinding. */
    SendMessageW(a.window,WM_MOUSEWHEEL,MAKEWPARAM(0,60),0);CHECK(a.control_wheel==60);
    release(&a);CHECK(!a.control_wheel);a.menu_active=1;a.menu->page=a.menu->draw_page=SSA_MENU_CONTROLS;a.menu->selection=0;a.menu->controls=a.controls;
    memset(&pad,0,sizeof pad);pad.connected=1;controls_pad_sample(&a,&pad,4000,0);
    pad.buttons=1u<<SSA_PAD_DOWN;controls_pad_sample(&a,&pad,4004,.004);CHECK(a.menu_pressed&SSA_MENU_DOWN);
    CHECK(ssa_menu_step(a.menu,a.menu_pressed)==1 && a.menu->selection==1);a.menu_pressed=0;
    controls_pad_sample(&a,&pad,4405,.004);CHECK(a.menu_pressed&SSA_MENU_DOWN);a.menu_pressed=0;
    pad.buttons=0;controls_pad_sample(&a,&pad,4409,.004);CHECK(!a.menu_held_keys);
    a.menu->page=a.menu->draw_page=SSA_MENU_KEYS;a.menu->selection=SSA_CTL_FIRE;a.menu->control_capture=1;
    key(&a,'G',1);CHECK(!a.menu->control_capture && a.menu->controls.keys[SSA_CTL_FIRE][0]=='G');key(&a,'G',0);
    key(&a,VK_DELETE,1);CHECK(!a.menu->controls.keys[SSA_CTL_FIRE][0]);key(&a,VK_DELETE,0);
    a.menu->page=a.menu->draw_page=SSA_MENU_PAD_BINDINGS;a.menu->control_capture=1;a.menu->control_capture_ready=0;
    pad.buttons=1u<<SSA_PAD_SOUTH;controls_pad_sample(&a,&pad,4500,0);CHECK(a.menu->control_capture);
    pad.buttons=0;controls_pad_sample(&a,&pad,4504,.004);CHECK(a.menu->control_capture_ready);
    pad.buttons=1u<<SSA_PAD_EAST;controls_pad_sample(&a,&pad,4508,.004);CHECK(!a.menu->control_capture && a.menu->controls.pad[SSA_CTL_FIRE]==SSA_PAD_EAST);
    /* Real right-button messages reverse the hovered value; capture still
     * receives Mouse2 instead of treating it as a menu action. */
    a.menu->page=a.menu->draw_page=SSA_MENU_CONTROLS;a.menu->selection=3;a.menu->level_scroll=0;
    a.menu->settings.mouse_sensitivity=9;a.menu_pressed=0;
    {RECT bounds;int x,y,w,h;CHECK(GetClientRect(a.window,&bounds));
        CHECK(ssa_ui_viewport(bounds.right,bounds.bottom,240,160,&x,&y,&w,&h));
        LPARAM at=MAKELPARAM(x+100*w/240,y+92*h/160);
        SendMessageW(a.window,WM_RBUTTONDOWN,0,at);SendMessageW(a.window,WM_RBUTTONUP,0,at);
        CHECK(a.menu_pressed==SSA_MENU_LEFT);CHECK(ssa_menu_step(a.menu,a.menu_pressed)==1);a.menu_pressed=0;
        CHECK(a.menu->settings.mouse_sensitivity==8);
        a.menu->page=a.menu->draw_page=SSA_MENU_KEYS;a.menu->selection=SSA_CTL_FIRE;a.menu->control_slot=0;a.menu->control_capture=1;
        SendMessageW(a.window,WM_RBUTTONDOWN,0,at);SendMessageW(a.window,WM_RBUTTONUP,0,at);
        CHECK(!a.menu->control_capture && a.menu->controls.keys[SSA_CTL_FIRE][0]==SSA_CTL_MOUSE2 && !a.menu_pressed);
    }
    /* Atomic file round trip and malformed-file preservation, isolated path. */
    wcscpy_s(a.controls_path,32768,argv[2]);a.profile.enabled=1;controls_change(&a);
    SsaControls read;ssa_controls_defaults(&read);CHECK(ssa_win32_controls_read(&read,a.controls_path) && ssa_controls_equal(&read,&a.controls));
    f=_wfopen(a.controls_path,L"wb");CHECK(f && fwrite("bad",1,3,f)==3);fclose(f);
    CHECK(!ssa_win32_controls_read(&read,a.controls_path) && ssa_controls_equal(&read,&a.controls));
    CHECK(ssa_win32_controls_write(&a.controls,a.controls_path));a.profile.enabled=0;
    /* High-resolution polling advances while the coarse millisecond clock stays
     * unchanged, and an early poll does not touch the backend. */
    fake_clock=1;fake_stamp=10000;a.gamepad_attempted=1;a.control_frequency.QuadPart=a.control_clock.QuadPart=0;
    controls_poll(&a,5000);CHECK(pad_polls==1);
    fake_stamp+=1000;controls_poll(&a,5000);CHECK(pad_polls==1);
    fake_stamp+=3000;controls_poll(&a,5000);CHECK(pad_polls==2 && a.control_poll_at==5000 && !a.game->frame_game.counter);
    fake_clock=0;
    a.captured=0;CHECK(DestroyWindow(a.window));CHECK(UnregisterClassW(CLASS_NAME,wc.hInstance));
    ssa_pc_renderer_free(&a.renderer);ssa_native_game_free(a.game);free(a.menu);free(a.game);free(a.rom);
    printf("Controls frontend: %u checks passed; hidden windows and injected input.\n",checks);return 0;
}
