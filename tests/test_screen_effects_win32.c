/* Real launcher presentation clock and native pause input during reveals. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
static void observed_present(void);
static int observed_upload(SsaVulkanRenderer *v,void *w,const uint32_t *p,unsigned x,unsigned y,unsigned sync)
{int ok=ssa_vulkan_present(v,w,p,x,y,sync);if(ok==1)observed_present();return ok;}
static int observed_device(SsaVulkanRenderer *v,void *w,SsaPcRenderer *r,unsigned sync)
{int ok=ssa_vulkan_present_device(v,w,r,sync);if(ok==1)observed_present();return ok;}
#define ssa_vulkan_present observed_upload
#define ssa_vulkan_present_device observed_device
#define wmain embedded_screen_effects
#include "../platform/win32/game.c"
#undef wmain
#undef ssa_vulkan_present
#undef ssa_vulkan_present_device
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"screen effects line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static App *observed;
static unsigned reveal_presents,repeated_ticks,last_tick;
static unsigned death_presents,repeated_death_steps,last_death_step,death_tick_value;
static void observed_present(void)
{
    if(observed && observed->death_active){
        if(death_presents){CHECK(observed->game->frame_game.counter==death_tick_value);
            if(last_death_step==observed->death_fade)++repeated_death_steps;}
        death_tick_value=observed->game->frame_game.counter;last_death_step=observed->death_fade;++death_presents;
    }
    if(observed && observed->level_revealing){
        /* Drain both interval boundaries; queued work cannot escape timing. */
        if(!reveal_presents || !observed->level_fade)
            CHECK(!observed->vulkan || ssa_vulkan_flush(observed->vulkan));
        unsigned tick=observed->game->frame_game.counter;
        if(reveal_presents && last_tick==tick)++repeated_ticks;
        last_tick=tick;++reveal_presents;
    }
}
static void show(App *a)
{CHECK(render(a));HDC dc=GetDC(a->window);CHECK(dc && present(a,dc));ReleaseDC(a->window,dc);}
static void key(App *a,unsigned code)
{SendMessageW(a->window,WM_KEYDOWN,code,0);SendMessageW(a->window,WM_KEYUP,code,0);
 if(a->failed)fprintf(stderr,"key=%u renderer=%u screen=%u map=%u death=%u reveal=%u health=%d error=%u\n",
    code,a->settings.renderer,a->screen_active,a->map_active,a->death_active,a->level_revealing,a->game->players[0].inventory.health,a->game->error_line);
 CHECK(!a->failed);}
static uint32_t faded(uint32_t c,unsigned gain,unsigned scale,unsigned bias)
{uint32_t value=0;for(unsigned s=0;s<24;s+=8)value|=((((c>>s)&255)*gain+bias)/scale)<<s;return value;}
static void images(App *a)
{
    a->level_revealing=a->level_fade=0;a->presentation_alpha=1;
    show(a);CHECK(display_readback(a));
    size_t count=(size_t)a->bitmap.bmiHeader.biWidth*(unsigned)-a->bitmap.bmiHeader.biHeight;
    uint32_t *scene=malloc(count*4);CHECK(scene);memcpy(scene,display_pixels(a),count*4);
    size_t window_count=(size_t)a->back_width*a->back_height;
    uint32_t *window=malloc(window_count*4);
    if(!a->vulkan){CHECK(window);memcpy(window,a->back_pixels,window_count*4);}
    for(unsigned kind=0;kind<2;++kind)for(unsigned step=0;step<=60;++step){
        a->level_revealing=kind==0;a->level_fade=60-step;
        a->death_active=kind==1;a->death_fade=step*0x40;
        unsigned gain=kind?(step==60?0:16-step/4):step,scale=kind?16:60,bias=kind?15:0;
        SsaVulkanTiming before=ssa_vulkan_timing(a->vulkan);
        show(a);HDC dc=GetDC(a->window);CHECK(dc && present(a,dc));ReleaseDC(a->window,dc);
        if(a->vulkan){
            SsaVulkanTiming after=ssa_vulkan_timing(a->vulkan);
            CHECK(a->renderer.device_frame==2);
            CHECK(after.scene_readback_bytes==before.scene_readback_bytes && after.materialize_bytes==before.materialize_bytes &&
                  after.present_upload_bytes==before.present_upload_bytes);
            CHECK(display_readback(a));
        }
        if(a->vulkan || kind){const uint32_t *p=display_pixels(a);
            for(size_t i=0;i<count;++i)CHECK((p[i]&0xffffff)==faded(scene[i],gain,scale,bias));
        }else{
            for(size_t i=0;i<window_count;++i)CHECK((a->back_pixels[i]&0xffffff)==faded(window[i],gain,scale,bias));
            CHECK(!memcmp(scene,display_pixels(a),count*4));
        }
        if(kind && step==60)CHECK(a->death_black);
        if(a->vulkan){/* Readback followed by another present cannot fade twice. */
            dc=GetDC(a->window);CHECK(dc && present(a,dc));ReleaseDC(a->window,dc);
            for(size_t i=0;i<count;++i)CHECK((a->renderer.pixels[i]&0xffffff)==faded(scene[i],gain,scale,bias));
        }
    }
    a->level_revealing=a->level_fade=a->death_active=a->death_fade=a->death_black=0;
    free(scene);free(window);
}
int wmain(int argc,wchar_t **argv)
{
    CHECK(argc>=3);unsigned death_clock=!wcscmp(argv[2],L"death-clock");
    unsigned clock_test=!wcscmp(argv[2],L"clock") || death_clock;
    unsigned no_vulkan=argc>3 && !wcscmp(argv[3],L"--no-vulkan");
    unsigned width=argc==5?_wtoi(argv[3]):321,height=argc==5?_wtoi(argv[4]):217;
    FILE *f=_wfopen(argv[1],L"rb");uint8_t *rom=malloc(0x800000);
    CHECK(f && rom && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    WNDCLASSEXW wc={0};wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;
    CHECK(RegisterClassExW(&wc));
    for(unsigned mode=clock_test?(no_vulkan?0:2):0;mode<(no_vulkan?2u:3u);++mode)
    for(unsigned sync=0;sync<(!wcscmp(argv[2],L"pause")?2u:1u);++sync){
        static App a;memset(&a,0,sizeof a);a.rom=rom;a.rom_size=0x800000;a.mute=a.no_music=1;
        a.settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a.settings.renderer=mode;a.settings.vsync=sync;
        a.original_renderer=mode==SSA_RENDER_GBA;a.render_width=width;a.render_height=height;a.smoke_presentation=1;
        a.settings.music_volume=a.settings.sound_volume=0;a.game=calloc(1,sizeof *a.game);CHECK(a.game);
        ssa_multiplayer_defaults(&a.multiplayer);
        if(mode==SSA_RENDER_VULKAN){a.vulkan=ssa_vulkan_open();CHECK(a.vulkan);}
        CHECK(ssa_native_game_init_campaign(a.game,rom,0x800000,0,1,NULL)==1);
        a.entry.inventory=a.game->players[0].inventory;a.entry.score=a.game->score;a.entry.weapon=a.game->gameplay.weapon.requested;
        a.bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a.bitmap.bmiHeader.biWidth=240;a.bitmap.bmiHeader.biHeight=-160;
        a.bitmap.bmiHeader.biPlanes=1;a.bitmap.bmiHeader.biBitCount=32;
        a.window=CreateWindowExW(0,CLASS_NAME,L"Hidden screen effects",WS_OVERLAPPEDWINDOW,0,0,width+17,height+39,NULL,NULL,wc.hInstance,&a);CHECK(a.window);
        a.smoke=1;a.smoke_present_each=1;a.smoke_frames=90;
        CHECK(begin_level_reveal(&a));
        if(clock_test){
            if(death_clock){a.game->players[0].inventory.health=0;a.game->game.life_game.input_state=4;
                a.game->game.life_game.continue_flag=3;CHECK(begin_death_exit(&a));}
            observed=&a;show(&a);CHECK(run(&a));observed=NULL;
            printf("{\"reveal_presents\":%u,\"same_tick_presents\":%u,\"fade_duration_us\":%llu,\"reveal_ticks\":%u}\n",
                reveal_presents,repeated_ticks,(unsigned long long)a.level_fade_min_us,a.reveal_game_ticks);
            CHECK(!a.level_revealing && a.level_fade_ticks==60 && a.level_fade_min_us>=1000000);
            if(!no_vulkan && width==321){CHECK(repeated_ticks>30 && reveal_presents>90);}
            if(death_clock){printf("{\"death_presents\":%u,\"same_fade_step_presents\":%u}\n",death_presents,repeated_death_steps);
                CHECK(!a.death_active && a.game->game.life_game.continue_flag==2);
                if(!no_vulkan)CHECK(death_presents>90 && repeated_death_steps>30);}
        }else if(!wcscmp(argv[2],L"images")){
            a.smoke=0;images(&a);
        }else{
            a.smoke=0;
            for(unsigned stage=0;stage<3;++stage){
                a.level_revealing=1;a.level_fade=stage==0?60:stage==1?30:1;show(&a);
                unsigned tick=a.game->frame_game.counter;
                key(&a,stage==1?'P':VK_ESCAPE);
                CHECK(a.screen_active && !a.level_revealing && !a.level_fade);
                {size_t n=(size_t)a.screen_width*a.screen_height;unsigned visible=0;
                    for(size_t i=0;i<n;++i)visible|=a.screen_backdrop[i]&0xffffff;
                    CHECK(visible);}
                CHECK(a.game->frame_game.counter==tick);show(&a);
                for(unsigned i=0;i<32;++i)CHECK(intermission_tick(&a));
                key(&a,VK_ESCAPE);CHECK(intermission_tick(&a));
                CHECK(!a.screen_active && !a.level_revealing && a.game->frame_game.counter==tick);show(&a);
            }
            /* An outgoing map fade may be ended into a paused loaded level. */
            CHECK(begin_map(&a));a.map_view->leaving=1;
            key(&a,'P');CHECK(a.screen_active && !a.map_active && !a.level_revealing);show(&a);
            for(unsigned i=0;i<32;++i)CHECK(intermission_tick(&a));
            key(&a,VK_ESCAPE);CHECK(intermission_tick(&a) && !a.screen_active);
            /* Terminal death uses its normal life consumption and retry first. */
            a.game->players[0].inventory.health=0;
            a.game->game.life_game.input_state=4;a.game->game.life_game.continue_flag=3;
            a.game->frame_game.flags|=0x800;
            CHECK(begin_death_exit(&a));a.death_fade=0x400;show(&a);
            key(&a,VK_ESCAPE);CHECK(a.screen_active && !a.death_active && !a.level_revealing);
            CHECK(a.game->players[0].inventory.health>0 && a.game->game.life_game.continue_flag==2);show(&a);
            for(unsigned i=0;i<32;++i)CHECK(intermission_tick(&a));
            key(&a,VK_ESCAPE);CHECK(intermission_tick(&a) && !a.screen_active);
            a.game->players[0].inventory.health=0;
            a.game->game.life_game.input_state=4;a.game->game.life_game.continue_flag=0;
            CHECK(begin_death_exit(&a));key(&a,'P');
            CHECK(a.menu_active && !a.screen_active && !a.death_active && a.menu->page==SSA_MENU_MAIN);show(&a);
        }
        if(a.vulkan){CHECK(ssa_vulkan_flush(a.vulkan));CHECK(!ssa_vulkan_validation_errors(a.vulkan));}
        ssa_vulkan_present_reset(a.vulkan);CHECK(DestroyWindow(a.window));
        /* proc posts WM_QUIT for each destroyed launcher. Each matrix case
         * owns a fresh window/run loop; do not carry its predecessor's quit. */
        {MSG quit;while(PeekMessageW(&quit,NULL,WM_QUIT,WM_QUIT,PM_REMOVE)){} }
        if(a.back_original)SelectObject(a.back_dc,a.back_original);
        if(a.back_bitmap)DeleteObject(a.back_bitmap);if(a.back_dc)DeleteDC(a.back_dc);
        ssa_pc_renderer_free(&a.renderer);ssa_vulkan_close(a.vulkan);ssa_native_game_free(a.game);
        free(a.game);free(a.intermission);free(a.map_view);free(a.menu);free(a.screen_backdrop);free(a.screen_pixels);
    }
    CHECK(UnregisterClassW(CLASS_NAME,wc.hInstance));free(rom);
    printf("{\"result\":\"pass\",\"checks\":%u}\n",checks);return 0;
}
