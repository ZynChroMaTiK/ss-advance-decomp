/* Exercise actual launcher input and CPU menus after device presentation. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include <stdint.h>
static uint64_t uploaded_hash;
static unsigned uploads;
static uint64_t pixels_hash(const uint32_t *pixels,size_t count)
{
    uint64_t hash=UINT64_C(14695981039346656037);
    for(size_t i=0;i<count;++i){hash^=pixels[i]&0xffffff;hash*=UINT64_C(1099511628211);}return hash;
}
static int checked_upload(SsaVulkanRenderer *v,void *window,const uint32_t *pixels,unsigned w,unsigned h,unsigned vsync)
{
    int result=ssa_vulkan_present(v,window,pixels,w,h,vsync);
    if(result==1){uploaded_hash=pixels_hash(pixels,(size_t)w*h);++uploads;}return result;
}
#define ssa_vulkan_present checked_upload
#define wmain embedded_menu_presentation
#include "../platform/win32/game.c"
#undef wmain
#undef ssa_vulkan_present
static unsigned checks,frames,cycles;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"menu presentation line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void key(App *a,unsigned code)
{SendMessageW(a->window,WM_KEYDOWN,code,0);SendMessageW(a->window,WM_KEYUP,code,0);CHECK(!a->failed);}
static uint64_t show(App *a,unsigned cpu_screen)
{
    CHECK(render(a));unsigned before=uploads;uint64_t presents=a->swapchain_presents;
    DisplayFrame selected;CHECK(display_frame(a,&selected));
    if(selected.source==DISPLAY_PC){
        CHECK(selected.pc.owner==&a->renderer && selected.width==a->renderer.width && selected.height==a->renderer.height);
        DisplayFrame wrong=selected;wrong.pc.owner=NULL;CHECK(!display_materialize(a,&wrong));
        ++a->bitmap.bmiHeader.biWidth;CHECK(!display_frame(a,&wrong));--a->bitmap.bmiHeader.biWidth;
        if(selected.pc.state==SSA_PC_FRAME_DEVICE)CHECK(!selected.pixels && !display_pixels(a));
        else CHECK(selected.pixels==a->renderer.pixels);
    }else CHECK(selected.pixels && !selected.device_faded);
    HDC dc=GetDC(a->window);CHECK(dc && present(a,dc));ReleaseDC(a->window,dc);++frames;
    if(a->vulkan && (a->settings.renderer==SSA_RENDER_VULKAN || presents)){
        CHECK(a->swapchain_presents==presents+1);
        if(cpu_screen){CHECK(uploads==before+1);CHECK(uploaded_hash==pixels_hash(a->back_pixels,(size_t)a->back_width*a->back_height));}
    }else CHECK(uploads==before && a->swapchain_presents==presents);
    return cpu_screen?pixels_hash(a->back_pixels,(size_t)a->back_width*a->back_height):0;
}
static void pause_ticks(App *a,unsigned count)
{for(unsigned i=0;i<count;++i)CHECK(intermission_tick(a));CHECK(render(a));}
int wmain(int argc,wchar_t **argv)
{
    CHECK(argc==2 || (argc==3 && !wcscmp(argv[2],L"--no-vulkan")));
    FILE *f=_wfopen(argv[1],L"rb");uint8_t *rom=malloc(0x800000);
    CHECK(f && rom && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    WNDCLASSEXW wc={0};wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;
    CHECK(RegisterClassExW(&wc));
    for(unsigned mode=0;mode<(argc==3?2u:3u);++mode)for(unsigned vsync=0;vsync<2;++vsync){
        static App a;memset(&a,0,sizeof a);a.rom=rom;a.rom_size=0x800000;a.mute=a.no_music=1;
        a.settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a.settings.renderer=mode;a.settings.vsync=vsync;
        a.original_renderer=mode==SSA_RENDER_GBA;a.render_width=321;a.render_height=217;a.smoke_presentation=1;
        a.settings.music_volume=a.settings.sound_volume=0;a.game=calloc(1,sizeof *a.game);CHECK(a.game);
        ssa_multiplayer_defaults(&a.multiplayer);
        if(mode==SSA_RENDER_VULKAN){a.vulkan=ssa_vulkan_open();CHECK(a.vulkan);}
        CHECK(ssa_native_game_init_campaign(a.game,rom,0x800000,0,1,NULL)==1 && ssa_native_game_step(a.game)==1);
        a.bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a.bitmap.bmiHeader.biWidth=240;a.bitmap.bmiHeader.biHeight=-160;
        a.bitmap.bmiHeader.biPlanes=1;a.bitmap.bmiHeader.biBitCount=32;
        a.window=CreateWindowExW(0,CLASS_NAME,L"Hidden menu presentation",WS_OVERLAPPEDWINDOW,0,0,641,379,NULL,NULL,wc.hInstance,&a);CHECK(a.window);
        show(&a,0);key(&a,VK_ESCAPE);CHECK(a.screen_active);pause_ticks(&a,32);
        uint32_t tick=a.game->frame_game.counter;uint64_t paused=show(&a,1);
        key(&a,VK_DOWN);pause_ticks(&a,1);CHECK(a.intermission->pause.selection==1);
        CHECK(show(&a,1)!=paused && a.game->frame_game.counter==tick);
        key(&a,VK_ESCAPE);pause_ticks(&a,1);CHECK(!a.screen_active && !a.menu_active);
        CHECK(ssa_native_game_step(a.game)==1);show(&a,0);CHECK(a.game->frame_game.counter==tick+1);
        key(&a,VK_ESCAPE);pause_ticks(&a,32);key(&a,VK_DOWN);pause_ticks(&a,1);
        key(&a,VK_RETURN);pause_ticks(&a,1);CHECK(a.screen_active && a.intermission->pause.selection>=2);show(&a,1);
        key(&a,VK_UP);pause_ticks(&a,1);CHECK(a.intermission->pause.selection==2);
        key(&a,VK_RETURN);pause_ticks(&a,1);
        for(unsigned i=0;a.screen_active && i<180;++i)pause_ticks(&a,1);
        CHECK(!a.screen_active && a.menu_active);
        for(unsigned i=0;i<40;++i)CHECK(ssa_menu_step(a.menu,0)==1);
        for(unsigned attempt=0;a.menu->page!=SSA_MENU_MAIN && attempt<4;++attempt){
            key(&a,VK_ESCAPE);CHECK(ssa_menu_step_input(a.menu,a.menu_pressed,0)==1);a.menu_pressed=0;
            CHECK(menu_action(&a));for(unsigned i=0;i<40;++i)CHECK(ssa_menu_step(a.menu,0)==1);
        }
        CHECK(a.menu->page==SSA_MENU_MAIN);
        uint64_t menu=show(&a,1);CHECK(menu!=paused);
        unsigned selection=a.menu->selection;
        key(&a,VK_DOWN);CHECK(ssa_menu_step_input(a.menu,a.menu_pressed,0)==1);a.menu_pressed=0;
        CHECK(menu_action(&a) && a.menu->selection!=selection);
        uint64_t moved=show(&a,1);CHECK(moved!=menu);menu=moved;
        /* The notice is drawn through GDI into the composed image, then must
         * reach the same Vulkan window presentation as the menu itself. */
        a.menu_notice="Menu presentation regression";a.menu_notice_ticks=60;
        CHECK(show(&a,1)!=menu);
        CHECK(SetWindowPos(a.window,NULL,0,0,801,601,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER));show(&a,1);
        if(a.vulkan){/* Changing the scene renderer must not abandon the window presenter. */
            a.settings.renderer=SSA_RENDER_SOFTWARE;show(&a,1);
            a.settings.renderer=SSA_RENDER_GBA;a.original_renderer=1;show(&a,1);
            a.settings.renderer=SSA_RENDER_VULKAN;a.original_renderer=0;show(&a,1);
            CHECK(display_mode_apply(&a,SSA_DISPLAY_FULLSCREEN));show(&a,1);
            CHECK(display_mode_apply(&a,SSA_DISPLAY_WINDOWED));show(&a,1);
        }
        if(a.vulkan){CHECK(ssa_vulkan_flush(a.vulkan));CHECK(!ssa_vulkan_validation_errors(a.vulkan));}
        ssa_vulkan_present_reset(a.vulkan);CHECK(DestroyWindow(a.window));
        if(a.back_original)SelectObject(a.back_dc,a.back_original);
        if(a.back_bitmap)DeleteObject(a.back_bitmap);if(a.back_dc)DeleteDC(a.back_dc);
        ssa_pc_renderer_free(&a.renderer);ssa_vulkan_close(a.vulkan);ssa_native_game_free(a.game);
        free(a.game);free(a.menu);free(a.intermission);free(a.screen_backdrop);free(a.screen_pixels);++cycles;
    }
    CHECK(UnregisterClassW(CLASS_NAME,wc.hInstance));free(rom);
    printf("{\"result\":\"pass\",\"checks\":%u,\"cycles\":%u,\"presented_frames\":%u,\"cpu_vulkan_uploads\":%u}\n",checks,cycles,frames,uploads);return 0;
}
