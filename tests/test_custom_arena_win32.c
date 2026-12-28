/* Real hidden menu windows and immutable custom-map session ownership. */
#define wmain embedded_custom_arena_entry
#include "../platform/win32/game.c"
#undef wmain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"custom arena frontend line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void row(App *a,unsigned page,unsigned selection){a->menu->page=a->menu->draw_page=page;a->menu->selection=selection;a->menu->fade_volume=a->menu->fading=0;}
static void key(App *a,unsigned value){SendMessageW(a->window,WM_KEYDOWN,value,0);SendMessageW(a->window,WM_KEYUP,value,0);
    CHECK(ssa_menu_step(a->menu,a->menu_pressed)==1);a->menu_pressed=0;CHECK(menu_action(a));if(a->menu_active)CHECK(ssa_menu_step(a->menu,0)==1);}
static int test_content_read(App *a,const wchar_t *path,int package){
    if(!package)return arena_preview_read(a,path);
    a->arena_mod_enabled=1;return browser_load_package(a,path,&a->runtime_mod) && arena_package_adopt(a);
}
int wmain(int argc,wchar_t **argv){App *a[2]={calloc(1,sizeof(App)),calloc(1,sizeof(App))};WNDCLASSEXW wc={0};uint8_t *owned[2];uint8_t identities[2][32];
    int package=argc==6 && !wcscmp(argv[5],L"--package");
    CHECK((argc==5 || argc==7 || package) && a[0] && a[1] && read_rom(a[0],argv[1]));a[1]->rom=a[0]->rom;a[1]->rom_size=a[0]->rom_size;
    wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=CLASS_NAME;CHECK(RegisterClassExW(&wc));
    for(unsigned i=0;i<2;++i){App *p=a[i];
        if(i){wchar_t directory[MAX_PATH],temporary[MAX_PATH];DWORD n=GetTempPathW(MAX_PATH,directory);CHECK(n && n<MAX_PATH);
            CHECK(GetTempFileNameW(directory,L"ssa",0,temporary));
            if(argc==7){wchar_t archive[MAX_PATH];CHECK(_snwprintf(archive,MAX_PATH,L"%ls.gro",temporary)>0);
                CHECK(MoveFileW(temporary,archive));wcscpy_s(temporary,MAX_PATH,archive);}
            CHECK(CopyFileW(argv[3],temporary,FALSE));
            if(argc==7){wchar_t compiled[32768];unsigned kind=0,level=99;
                CHECK(prepare_source_content(temporary,argv[1],argv[5],NULL,argv[6],compiled,&kind,&level) && kind==4 && level==0);
                CHECK(arena_preview_read(p,compiled));
            }else CHECK(test_content_read(p,temporary,package));
            CHECK(DeleteFileW(temporary)); /* No source path survives admission. */
        }else if(argc==7){wchar_t compiled[32768];unsigned kind=0,level=99;
            CHECK(prepare_source_content(argv[2],argv[1],argv[5],NULL,argv[6],compiled,&kind,&level) && kind==4 && level==0);
            CHECK(arena_preview_read(p,compiled));
        }else CHECK(test_content_read(p,argv[2],package));owned[i]=p->arena_preview;memcpy(identities[i],p->arena_content.identity,32);
        p->game=calloc(1,sizeof(*p->game));CHECK(p->game);p->difficulty=1;p->no_music=1;p->startup_test=1;p->settings=(SsaSettings)SSA_SETTINGS_DEFAULT;
        p->settings.renderer=SSA_RENDER_SOFTWARE;p->render_width=320;p->render_height=240;ssa_multiplayer_defaults(&p->multiplayer);
        p->multiplayer.players=p->multiplayer.min_players=2;snprintf(p->multiplayer.name,sizeof p->multiplayer.name,"Custom %u",i);
        CHECK(ssa_native_game_init_campaign(p->game,p->rom,p->rom_size,0,1,NULL)==1);
        p->bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);p->bitmap.bmiHeader.biWidth=240;p->bitmap.bmiHeader.biHeight=-160;p->bitmap.bmiHeader.biPlanes=1;p->bitmap.bmiHeader.biBitCount=32;
        p->window=CreateWindowExW(0,CLASS_NAME,L"Hidden custom arena test",WS_OVERLAPPEDWINDOW,0,0,640,480,NULL,NULL,wc.hInstance,p);CHECK(p->window);
        CHECK(begin_menu(p) && p->menu->net_custom_arena && browser_begin(p) && !p->mod_library);
        row(p,SSA_MENU_HOST,0);unsigned selected=p->menu->multiplayer.map;key(p,VK_RIGHT);CHECK(p->menu->multiplayer.map==selected && render(p));
    }
    CHECK(!memcmp(identities[0],identities[1],32));
    {App *p=calloc(1,sizeof(*p));CHECK(p && arena_preview_read(p,argv[4]));p->menu=calloc(1,sizeof(*p->menu));CHECK(p->menu);
        ssa_multiplayer_defaults(&p->multiplayer);p->multiplayer.players=2;p->menu->multiplayer=p->multiplayer;p->menu->net_action=SSA_MENU_NET_HOST;
        CHECK(multiplayer_action(p) && !p->arena && strstr(p->menu->net_status,"up to 1"));free(p->arena_preview);free(p->menu);free(p);}
    for(unsigned round=0;round<2;++round){
        /* Host cancellation and the next Host/Join must keep the sealed map. */
        strcpy(a[0]->multiplayer.port,"0");a[0]->menu->multiplayer=a[0]->multiplayer;a[0]->menu->net_action=SSA_MENU_NET_HOST;
        CHECK(multiplayer_action(a[0]) && a[0]->arena);
        if(!round){CHECK(multiplayer_leave(a[0],NULL));CHECK(a[0]->arena_preview==owned[0] && a[0]->menu->net_custom_arena);
            a[0]->menu->net_action=SSA_MENU_NET_HOST;CHECK(multiplayer_action(a[0]) && a[0]->arena);}
        snprintf(a[1]->multiplayer.port,sizeof a[1]->multiplayer.port,"%u",ssa_arena_port(a[0]->arena));
        strcpy(a[1]->multiplayer.address,"127.0.0.1");a[1]->menu->multiplayer=a[1]->multiplayer;a[1]->menu->net_action=SSA_MENU_NET_JOIN;
        CHECK(multiplayer_action(a[1]) && a[1]->arena);
        uint64_t deadline=GetTickCount64()+20000;
        while(GetTickCount64()<deadline && (a[0]->menu_active || a[1]->menu_active)){
            for(unsigned i=0;i<2;++i){CHECK(multiplayer_poll(a[i]));if(a[i]->arena_transition==1)CHECK(multiplayer_transition_tick(a[i]));}Sleep(1);}
        for(unsigned i=0;i<2;++i){CHECK(!a[i]->menu_active && a[i]->game->room_preview && a[i]->game->arena_mode && a[i]->level==0);
            SsaArenaInfo info=ssa_arena_info(a[i]->arena);CHECK(info.content_verified && info.map==SSA_MP_CUSTOM_MAP_SLOT);a[i]->arena_test_frames=180;}
        deadline=GetTickCount64()+15000;
        while(GetTickCount64()<deadline && (a[0]->arena_ticks<180 || a[1]->arena_ticks<180)){
            for(unsigned i=0;i<2;++i)CHECK(multiplayer_tick(a[i])>=0);Sleep(1);}
        CHECK(a[0]->arena_ticks==180 && a[1]->arena_ticks==180 && ssa_native_game_arena_checksum(a[0]->game)==ssa_native_game_arena_checksum(a[1]->game));
        for(unsigned i=0;i<2;++i){App *p=a[i];CHECK(render(p) && !IsWindowVisible(p->window));
            p->reload_preview=L"not-a-live-source";live_reload(p,0);CHECK(!p->reload_clock_reset);
            p->arena_test_frames=0;CHECK(multiplayer_leave(p,NULL) && p->menu->net_custom_arena && p->arena_preview==owned[i]);
            CHECK(!memcmp(p->arena_content.identity,identities[i],32) && !p->profile.enabled && !p->mod_library);}
    }
    for(unsigned i=0;i<2;++i){App *p=a[i];release(p);DestroyWindow(p->window);ssa_native_game_free(p->game);free(p->game);ssa_pc_renderer_free(&p->renderer);
        free(p->menu);free(p->netricsa);free(p->arena_preview);ssa_runtime_mod_free(&p->runtime_mod);if(p->back_dc){SelectObject(p->back_dc,p->back_original);DeleteObject(p->back_bitmap);DeleteDC(p->back_dc);}}
    free(a[0]->rom);free(a[0]);free(a[1]);UnregisterClassW(CLASS_NAME,wc.hInstance);
    puts("PASS hidden custom-arena Host/Join/cancel/rejoin; fixed map UI; capacity rejection; two 180-tick matches; immutable map ownership; no browser/profile/live reload");return 0;
}
