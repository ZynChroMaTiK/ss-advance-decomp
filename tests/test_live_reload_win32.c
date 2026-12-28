/* Hidden actual frontend, no user window or installed-source mutations. */
#define wmain embedded_reload_entry
#include "../platform/win32/game.c"
#undef wmain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"frontend reload line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int wmain(int argc,wchar_t **argv){App *a=calloc(1,sizeof *a);WNDCLASSEXW wc={0};uint8_t *old;size_t size;unsigned ticks;SsaNativeGame *same;
    CHECK(argc==8 && a);a->rom_path=argv[1];CHECK(read_rom(a,argv[1]));a->game=calloc(1,sizeof(*a->game));CHECK(a->game);
    a->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a->settings.renderer=SSA_RENDER_SOFTWARE;a->settings.display_mode=SSA_DISPLAY_WINDOWED;
    a->smoke=1;a->render_width=360;a->render_height=240;a->difficulty=1;
    a->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);a->bitmap.bmiHeader.biWidth=240;a->bitmap.bmiHeader.biHeight=-160;a->bitmap.bmiHeader.biPlanes=1;a->bitmap.bmiHeader.biBitCount=32;
    old=reload_read(argv[2],&size);CHECK(old && ssa_native_game_init_room(a->game,a->rom,a->rom_size,old,size)==1);free(old);
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    a->window=CreateWindowExW(0,CLASS_NAME,L"SSA live reload validation",WS_OVERLAPPEDWINDOW,0,0,720,520,NULL,NULL,wc.hInstance,a);CHECK(a->window);
    for(unsigned i=0;i<8;++i)CHECK(ssa_native_game_tick(a->game)==1);same=a->game;ticks=same->frame_game.counter;
    a->reload_preview=argv[3];SendMessageW(a->window,WM_KEYDOWN,VK_F5,0);SendMessageW(a->window,WM_KEYUP,VK_F5,0);
    CHECK(a->game==same && a->game->frame_game.counter==ticks && a->reload_clock_reset && strstr(a->game->notice,"Artwork reloaded"));
    a->reload_preview=argv[4];live_reload(a,0);CHECK(a->game==same && a->game->frame_game.counter==ticks && strstr(a->game->notice,"Ctrl+F5"));
    live_reload(a,1);CHECK(!a->failed && a->game!=same && !a->game->frame_game.counter && strstr(a->game->notice,"restarted"));
    /* A real muted audio thread stays bound while source-backed art changes. */
    CHECK(ssa_win32_audio_open(&a->audio,a->rom,a->rom_size,0,1,0));
    ssa_native_game_free(a->game);CHECK(browser_load_package(a,argv[5],&a->runtime_mod));reload_signature(&a->runtime_mod,a->reload_extras);
    a->custom_campaign=a->runtime_mod.campaign;memset(&a->runtime_mod.campaign,0,sizeof a->runtime_mod.campaign);
    CHECK(ssa_campaign_preview_begin(&a->custom_campaign,a->game,a->rom,a->rom_size)==1);CHECK(custom_campaign_music(a));
    a->custom_campaign_enabled=1;a->reload_preview=NULL;a->reload_source=argv[6];same=a->game;
    for(unsigned i=0;i<8;++i)CHECK(ssa_native_game_tick(a->game)==1);ticks=same->frame_game.counter;
    a->reload_source=argv[4];live_reload(a,0);CHECK(a->game==same && same->frame_game.counter==ticks && strstr(same->notice,"Reload failed"));a->reload_source=argv[6];
    a->reload_extras[0][0]^=1;live_reload(a,0);CHECK(a->game==same && same->frame_game.counter==ticks && strstr(same->notice,"Original replacements changed"));a->reload_extras[0][0]^=1;
    SendMessageW(a->window,WM_KEYDOWN,VK_F5,0);CHECK(a->game==same && same->frame_game.counter==ticks && strstr(same->notice,"Artwork reloaded"));
    /* SSAMENU3 restores the source origin, not an old prepared generation. */
    a->mod_library=calloc(1,sizeof(*a->mod_library));CHECK(a->mod_library);a->mod_library->app=a;
    a->mod_library->cancel=CreateEventW(NULL,TRUE,FALSE,NULL);CHECK(a->mod_library->cancel && browser_parse(a->mod_library,argv[7]));
    CHECK(a->mod_library->view.campaign_count==1 && a->mod_library->sources[0][0]);a->browser_session=1;a->browser_campaign=0;
    a->reload_source=L"missing-direct-source";SendMessageW(a->window,WM_KEYDOWN,VK_F5,0);
    CHECK(a->game==same && same->frame_game.counter==ticks && strstr(same->notice,"Artwork reloaded"));
    EnterCriticalSection(&a->audio.mutex);CHECK(!a->audio.mixer.errors);LeaveCriticalSection(&a->audio.mutex);
    DestroyWindow(a->window);CHECK(ssa_win32_audio_close(&a->audio));browser_close(a);ssa_pc_renderer_free(&a->renderer);ssa_native_game_free(a->game);free(a->game);
    ssa_campaign_preview_free(&a->custom_campaign);ssa_runtime_mod_free(&a->runtime_mod);free(a->rom);free(a);
    puts("PASS hidden WM_KEYDOWN F5, explicit preview restart, native source compilation, active audio ownership, SSAMENU3 browser reload and clock reset");return 0;
}
