/* Actual discovery and UI-driven source/package arena sessions. */
#define wmain embedded_arena_selection_entry
#include "../platform/win32/game.c"
#undef wmain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"arena selection line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void row(App *a,unsigned page,unsigned selection){a->menu->page=a->menu->draw_page=page;a->menu->selection=selection;a->menu->fading=a->menu->fade_volume=0;}
static void key(App *a,unsigned value){CHECK(ssa_menu_step(a->menu,value)==1);CHECK(menu_action(a));if(a->menu_active)CHECK(ssa_menu_step(a->menu,0)==1);}
static void wait_browser(App *a){uint64_t deadline=GetTickCount64()+90000;
    while(a->mods_loading && GetTickCount64()<deadline){++a->menu_wait_ticks;CHECK(browser_poll(a));Sleep(2);}CHECK(!a->mods_loading && a->mod_library->ok);}
static void choose(App *a,unsigned choice){row(a,SSA_MENU_MULTIPLAYER,3);key(a,SSA_MENU_CONFIRM);CHECK(a->menu->page==SSA_MENU_ARENAS);
    a->menu->selection=choice;key(a,SSA_MENU_CONFIRM);CHECK(a->menu->page==SSA_MENU_MULTIPLAYER && a->browser_arena_choice==choice);}
static void start(App *a,int host){row(a,host?SSA_MENU_HOST:SSA_MENU_JOIN,host?6:2);key(a,SSA_MENU_CONFIRM);}
int wmain(int argc,wchar_t **argv){App *a[2]={calloc(1,sizeof(App)),calloc(1,sizeof(App))};WNDCLASSEXW wc={0};uint8_t *owned[2]={0};wchar_t guest_path[MOD_PATH],host_path[MOD_PATH];
    CHECK(argc==7 && a[0] && a[1] && read_rom(a[0],argv[1]));a[1]->rom=a[0]->rom;a[1]->rom_size=a[0]->rom_size;
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    for(unsigned i=0;i<2;++i){App *p=a[i];p->rom_path=argv[1];p->mods_directory=argv[2+i];p->game=calloc(1,sizeof(*p->game));p->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;
        p->settings.renderer=i?SSA_RENDER_VULKAN:SSA_RENDER_GBA;p->settings.display_mode=SSA_DISPLAY_WINDOWED;p->original_renderer=!i;p->difficulty=1;p->startup_test=1;p->no_music=1;
        p->render_width=320;p->render_height=240;if(i){p->vulkan=ssa_vulkan_open();CHECK(p->vulkan);}
        CHECK(p->game && ssa_native_game_init_campaign(p->game,p->rom,p->rom_size,0,1,NULL)==1);CHECK(ssa_win32_audio_open(&p->audio,p->rom,p->rom_size,0,1,0));
        swprintf(p->profile.path,32768,L"selection-profile-%u.dat",i);swprintf(p->multiplayer_path,32768,L"selection-multiplayer-%u.dat",i);
        p->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);p->bitmap.bmiHeader.biWidth=240;p->bitmap.bmiHeader.biHeight=-160;p->bitmap.bmiHeader.biPlanes=1;p->bitmap.bmiHeader.biBitCount=32;
        p->window=CreateWindowExW(0,CLASS_NAME,L"Hidden arena selection",WS_OVERLAPPEDWINDOW,0,0,640,480,NULL,NULL,wc.hInstance,p);CHECK(p->window);
        ssa_multiplayer_defaults(&p->multiplayer);p->multiplayer.players=p->multiplayer.min_players=2;
        CHECK(begin_menu(p) && browser_begin(p));wait_browser(p);
        CHECK(p->mod_library->view.arena_count==(i?1:2));
    }
    wcscpy_s(guest_path,MOD_PATH,a[1]->mod_library->arenas[0]);wcscpy_s(host_path,MOD_PATH,a[0]->mod_library->arenas[0]);
    row(a[0],SSA_MENU_MULTIPLAYER,3);CHECK(render(a[0]) && snapshot(a[0],L"arena-multiplayer.bmp"));key(a[0],SSA_MENU_CONFIRM);
    CHECK(render(a[0]) && snapshot(a[0],L"arena-selection.bmp"));
    choose(a[0],2);start(a[0],1);CHECK(!a[0]->arena && !a[0]->arena_preview && strstr(a[0]->menu->net_status,"up to 1"));
    choose(a[0],1);choose(a[1],1);CHECK(!a[0]->arena_preview && !a[1]->arena_preview);
    CHECK(CopyFileW(argv[5],guest_path,FALSE));start(a[1],0);CHECK(!a[1]->arena && !a[1]->arena_preview && strstr(a[1]->menu->net_status,"changed"));
    CHECK(CopyFileW(argv[4],guest_path,FALSE));
    /* Normal profiles are enabled to prove custom play does not write multiplayer preferences. */
    for(unsigned i=0;i<2;++i)a[i]->profile.enabled=1;
    for(unsigned round=0;round<2;++round){
        snprintf(a[0]->menu->multiplayer.port,sizeof a[0]->menu->multiplayer.port,"%u",(unsigned)wcstoul(argv[6],NULL,10));start(a[0],1);CHECK(a[0]->arena && a[0]->browser_arena_owned);owned[0]=a[0]->arena_preview;
        if(!round){CHECK(multiplayer_leave(a[0],NULL));CHECK(a[0]->arena_preview==owned[0] && a[0]->browser_arena_choice==1);start(a[0],1);CHECK(a[0]->arena);}
        snprintf(a[1]->menu->multiplayer.port,sizeof a[1]->menu->multiplayer.port,"%u",ssa_arena_port(a[0]->arena));strcpy(a[1]->menu->multiplayer.address,"127.0.0.1");start(a[1],0);CHECK(a[1]->arena && a[1]->browser_arena_owned);owned[1]=a[1]->arena_preview;
        uint64_t deadline=GetTickCount64()+20000;
        while(GetTickCount64()<deadline && (a[0]->menu_active || a[1]->menu_active)){
            for(unsigned i=0;i<2;++i){CHECK(multiplayer_poll(a[i]));if(a[i]->arena_transition==1)CHECK(multiplayer_transition_tick(a[i]));}Sleep(1);}
        for(unsigned i=0;i<2;++i){CHECK(!a[i]->menu_active && a[i]->game->room_preview && a[i]->game->arena_mode);
            CHECK(ssa_arena_info(a[i]->arena).content_verified && a[i]->arena_preview==owned[i]);a[i]->arena_test_frames=180;}
        if(!round){CHECK(DeleteFileW(guest_path) && DeleteFileW(host_path));}
        deadline=GetTickCount64()+15000;
        while(GetTickCount64()<deadline && (a[0]->arena_ticks<180 || a[1]->arena_ticks<180)){
            for(unsigned i=0;i<2;++i)CHECK(multiplayer_tick(a[i])>=0);Sleep(1);}
        CHECK(a[0]->arena_ticks==180 && a[1]->arena_ticks==180 && ssa_native_game_arena_checksum(a[0]->game)==ssa_native_game_arena_checksum(a[1]->game));
        for(unsigned i=0;i<2;++i){CHECK(render(a[i]) && !IsWindowVisible(a[i]->window));live_reload(a[i],0);CHECK(!a[i]->reload_clock_reset);
            a[i]->arena_test_frames=0;CHECK(multiplayer_leave(a[i],NULL) && a[i]->arena_preview==owned[i] && a[i]->browser_arena_choice==1);}
    }
    choose(a[0],2);start(a[0],1);CHECK(!a[0]->arena && a[0]->arena_preview==owned[0] && strstr(a[0]->menu->net_status,"up to 1"));
    choose(a[0],0);choose(a[1],0);CHECK(!a[0]->arena_preview && !a[1]->arena_preview && !a[0]->menu->net_custom_arena);
    for(unsigned i=0;i<2;++i)a[i]->profile.enabled=0;
    start(a[0],1);CHECK(a[0]->arena && !ssa_arena_info(a[0]->arena).content_required);CHECK(multiplayer_leave(a[0],NULL));
    choose(a[1],1);start(a[1],0);CHECK(!a[1]->arena && !a[1]->arena_preview && strstr(a[1]->menu->net_status,"unavailable"));
    /* Disabled selections and rescans require explicit reselection, never stock fallback. */
    choose(a[0],2);unsigned owner=a[0]->mod_library->view.arenas[1].mod;a[0]->mod_library->view.mods[owner].enabled=0;a[0]->menu->mod_changed=1;CHECK(browser_actions(a[0]));
    CHECK(a[0]->browser_arena_choice==UINT_MAX);start(a[0],1);CHECK(!a[0]->arena && strstr(a[0]->menu->net_status,"enabled"));
    CHECK(browser_reload(a[0],SSA_MENU_MULTIPLAYER,0));wait_browser(a[0]);CHECK(a[0]->browser_arena_choice==UINT_MAX);start(a[0],1);CHECK(!a[0]->arena);
    choose(a[0],0);choose(a[1],0);
    /* Single-player entry retires a still-owned arena selection, without requiring Original first. */
    choose(a[0],1);start(a[0],1);CHECK(a[0]->arena && multiplayer_leave(a[0],NULL) && a[0]->browser_arena_owned);
    CHECK(a[0]->mod_library->view.campaign_count==1 && browser_start(a[0],0,0));CHECK(a[0]->browser_session && !a[0]->arena_preview && !a[0]->browser_arena_choice);
    CHECK(CopyFileW(argv[4],guest_path,FALSE));choose(a[1],1);start(a[1],0);CHECK(a[1]->arena && multiplayer_leave(a[1],NULL) && a[1]->browser_arena_owned);
    a[1]->menu->level=1;CHECK(finish_menu(a[1]) && !a[1]->arena_preview && !a[1]->browser_arena_choice && !a[1]->game->arena_mode && !a[1]->game->room_preview);
    for(unsigned i=0;i<2;++i){App *p=a[i];release(p);browser_close(p);CHECK(ssa_win32_audio_close(&p->audio));DestroyWindow(p->window);
        ssa_native_game_free(p->game);free(p->game);ssa_campaign_preview_free(&p->custom_campaign);ssa_pc_renderer_free(&p->renderer);if(p->vulkan)ssa_vulkan_close(p->vulkan);
        free(p->screen_backdrop);free(p->screen_pixels);free(p->intermission);free(p->menu);free(p->netricsa);if(p->back_dc){SelectObject(p->back_dc,p->back_original);DeleteObject(p->back_bitmap);DeleteDC(p->back_dc);}}
    free(a[0]->rom);free(a[0]);free(a[1]);UnregisterClassW(CLASS_NAME,wc.hInstance);
    puts("PASS arena selection: actual menus/discovery, source-package agreement, capacity/changed-file rejection, cancel/rejoin after deleted content, two 180-tick matches, Original/Vulkan, explicit original return, disabled/rescan blocking, original/custom campaign retirement, no arena reload");return 0;
}
